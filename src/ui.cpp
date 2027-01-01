#include "ui.h"
#include "audio.h"
#include "brand_logo.h"
#include "config.h"
#include "dryer.h"
#include "ota.h"
#include "settings.h"

#include <Arduino.h>
#include <M5Unified.h>
#include <WiFi.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 240;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

constexpr uint16_t C_BG = rgb565(10, 14, 13);
constexpr uint16_t C_PANEL = rgb565(22, 26, 25);
constexpr uint16_t C_PANEL_2 = rgb565(31, 38, 36);
constexpr uint16_t C_LINE = rgb565(44, 54, 51);
constexpr uint16_t C_TEXT = rgb565(245, 245, 245);
constexpr uint16_t C_SOFT = rgb565(199, 209, 205);
constexpr uint16_t C_MUTED = rgb565(140, 154, 149);
constexpr uint16_t C_ACCENT = rgb565(43, 209, 167);
constexpr uint16_t C_ACCENT_DARK = rgb565(7, 28, 23);
constexpr uint16_t C_WARN = rgb565(245, 185, 85);
constexpr uint16_t C_DANGER = rgb565(255, 107, 122);
constexpr uint16_t C_COOL = rgb565(99, 179, 237);

struct UiCache {
  bool valid = false;
  DryerMode mode = DryerMode::Idle;
  uint8_t profile = 0;
  std::string profile_name;
  int temp_tenths = 0;
  int hum_tenths = 0;
  int target_tenths = 0;
  uint16_t duration = 0;
  uint32_t pct = 0;
  uint32_t remaining_s = 0;
  uint32_t cooldown_s = 0;
  bool heater = false;
  bool fan = false;
  int wifi_bars = -1;
  bool sensor_found = false;
  bool sensor_ok = false;
  std::string error;
  std::string notice;
  std::string sensor_type;
};

UiCache s_cache;
bool s_message_scrolls = false;
bool s_bHoldConsumed = false;
uint32_t s_last_ui_ms = 0;
DryerMode s_prev_mode = DryerMode::Idle;
bool s_have_prev_mode = false;

// Full-screen OTA progress overlay (GitHub OTA and ArduinoOTA).
bool s_ota_overlay_visible = false;
int s_ota_overlay_pct = -1;
bool s_ota_overlay_arduino = false;
std::string s_ota_overlay_detail;

// Display screensaver: awake 100 %, dim 20 %, sleep backlight off.
enum class ScreenPower : uint8_t { Awake = 0, Dim, Sleep };
ScreenPower s_screen_power = ScreenPower::Awake;
int s_dim_timeout_min = DRY_DIM_TIMEOUT_DEFAULT_MIN;
int s_sleep_timeout_min = DRY_SLEEP_TIMEOUT_DEFAULT_MIN;
uint32_t s_last_activity_ms = 0;
bool s_suppress_buttons = false;

void setFontSmall() { M5.Display.setFont(&fonts::Font2); }
void setFontMedium() { M5.Display.setFont(&fonts::Font4); }
void setFontLarge() { M5.Display.setFont(&fonts::Font6); }

void applyScreenPower(ScreenPower power) {
  if (power == s_screen_power) return;
  s_screen_power = power;
  uint8_t brightness = DRY_BRIGHTNESS_AWAKE;
  if (power == ScreenPower::Dim) {
    brightness = static_cast<uint8_t>((DRY_BRIGHTNESS_AWAKE * DRY_BRIGHTNESS_DIM_PCT) / 100);
  } else if (power == ScreenPower::Sleep) {
    brightness = 0;
  }
  M5.Display.setBrightness(brightness);
}

void noteActivity() {
  s_last_activity_ms = millis();
  applyScreenPower(ScreenPower::Awake);
}

void updateScreensaver() {
  const uint32_t now = millis();
  const uint32_t inactive = now - s_last_activity_ms;
  const uint32_t dim_ms = s_dim_timeout_min > 0
                              ? static_cast<uint32_t>(s_dim_timeout_min) * 60000UL
                              : UINT32_MAX;
  const uint32_t sleep_ms = s_sleep_timeout_min > 0
                                ? static_cast<uint32_t>(s_sleep_timeout_min) * 60000UL
                                : UINT32_MAX;
  ScreenPower want = ScreenPower::Awake;
  if (sleep_ms != UINT32_MAX && inactive >= sleep_ms) {
    want = ScreenPower::Sleep;
  } else if (dim_ms != UINT32_MAX && inactive >= dim_ms) {
    want = ScreenPower::Dim;
  }
  applyScreenPower(want);
}

void drawModeBadge(DryerMode mode) {
  constexpr int kBadgeX = 178;
  constexpr int kBadgeW = 106;
  uint16_t bg = C_PANEL_2;
  uint16_t fg = C_SOFT;
  switch (mode) {
    case DryerMode::Running:
    case DryerMode::Done:
      bg = C_ACCENT;
      fg = C_ACCENT_DARK;
      break;
    case DryerMode::Paused:
      bg = C_WARN;
      fg = rgb565(28, 19, 4);
      break;
    case DryerMode::Cooldown:
      bg = C_COOL;
      fg = rgb565(6, 18, 28);
      break;
    case DryerMode::Error:
      bg = C_DANGER;
      fg = rgb565(32, 5, 8);
      break;
    default:
      break;
  }
  M5.Display.fillRect(kBadgeX, 5, kBadgeW, 24, C_PANEL);
  M5.Display.fillRoundRect(kBadgeX, 5, kBadgeW, 24, 8, bg);
  M5.Display.setTextDatum(middle_center);
  setFontSmall();
  M5.Display.setTextColor(fg, bg);
  M5.Display.drawString(dryerModeLabel(mode), kBadgeX + kBadgeW / 2, 5 + 12);
  M5.Display.setTextDatum(top_left);
}

int wifiSignalBars() {
  if (WiFi.status() != WL_CONNECTED) return 0;
  const long rssi = WiFi.RSSI();
  if (rssi >= -55) return 3;
  if (rssi >= -70) return 2;
  return 1;
}

void drawWifiIcon(int bars) {
  s_cache.wifi_bars = bars;  // remember exactly what was drawn (avoids stale icon)
  constexpr int cx = 304;
  constexpr int cy = 25;
  M5.Display.fillRect(288, 4, 30, 26, C_PANEL);
  if (bars <= 0) {
    M5.Display.fillCircle(cx, cy, 2, C_MUTED);
    M5.Display.fillArc(cx, cy, 4, 6, 225, 315, C_MUTED);
    M5.Display.fillArc(cx, cy, 8, 10, 225, 315, C_MUTED);
    M5.Display.fillArc(cx, cy, 12, 14, 225, 315, C_MUTED);
    M5.Display.drawLine(cx - 8, cy - 12, cx + 8, cy + 2, C_DANGER);
    return;
  }
  // Strong/normal signal is accent green; weak signal is amber (never grey).
  const uint16_t color = bars >= 2 ? C_ACCENT : C_WARN;
  M5.Display.fillCircle(cx, cy, 2, color);
  M5.Display.fillArc(cx, cy, 4, 6, 225, 315, color);
  M5.Display.fillArc(cx, cy, 8, 10, 225, 315, color);
  M5.Display.fillArc(cx, cy, 12, 14, 225, 315, color);
}

void drawTemperature(const DryerStatus &st) {
  M5.Display.fillRect(16, 69, 136, 40, C_PANEL);
  char buf[24];
  uint16_t color = C_TEXT;
  if (st.sensor_found && st.sensor_ok) {
    snprintf(buf, sizeof(buf), "%.1f C", st.temperature_c);
  } else {
    snprintf(buf, sizeof(buf), "--.- C");
    color = C_MUTED;
  }
  setFontLarge();
  M5.Display.setTextColor(color, C_PANEL);
  M5.Display.drawString(buf, 18, 71);
}

void drawHumidity(const DryerStatus &st) {
  M5.Display.fillRect(16, 120, 136, 24, C_PANEL);
  char buf[24];
  uint16_t color = C_ACCENT;
  if (st.sensor_found && st.sensor_ok) {
    snprintf(buf, sizeof(buf), "HUM %.0f %%", st.humidity_pct);
  } else {
    snprintf(buf, sizeof(buf), "HUM -- %%");
    color = C_MUTED;
  }
  setFontSmall();
  M5.Display.setTextColor(color, C_PANEL);
  M5.Display.drawString(buf, 20, 124);
}

void drawProfile(const DryerStatus &st) {
  M5.Display.fillRect(172, 68, 132, 38, C_PANEL);
  const std::string name = profileName(st.profile_index);
  if (name.size() <= 7) {
    setFontMedium();
    M5.Display.setTextColor(C_ACCENT, C_PANEL);
    M5.Display.drawString(name.c_str(), 174, 72);
  } else {
    setFontSmall();
    M5.Display.setTextColor(C_ACCENT, C_PANEL);
    M5.Display.drawString(name.c_str(), 174, 78);
  }

  M5.Display.fillRect(172, 106, 132, 44, C_PANEL);
  char buf[32];
  snprintf(buf, sizeof(buf), "TARGET %.0f C", st.target_temp_c);
  setFontSmall();
  M5.Display.setTextColor(C_SOFT, C_PANEL);
  M5.Display.drawString(buf, 176, 108);
  snprintf(buf, sizeof(buf), "TIME %u:%02u h", st.duration_min / 60, st.duration_min % 60);
  M5.Display.setTextColor(C_MUTED, C_PANEL);
  M5.Display.drawString(buf, 176, 127);
}

void drawProgress(const DryerStatus &st) {
  M5.Display.fillRoundRect(10, 170, 300, 12, 6, C_PANEL_2);
  if (st.progress_pct > 0) {
    uint16_t color = C_ACCENT;
    if (st.mode == DryerMode::Paused) color = C_WARN;
    else if (st.mode == DryerMode::Cooldown) color = C_COOL;
    else if (st.mode == DryerMode::Error) color = C_DANGER;
    int w = static_cast<int>((300UL * (st.progress_pct > 100 ? 100 : st.progress_pct)) / 100UL);
    if (w < 12) w = 12;
    if (w > 300) w = 300;
    M5.Display.fillRoundRect(10, 170, w, 12, 6, color);
  }
}

void drawInfoLine(const DryerStatus &st) {
  M5.Display.fillRect(12, 186, 170, 20, C_BG);
  char buf[40];
  switch (st.mode) {
    case DryerMode::Running:
    case DryerMode::Paused: {
      const uint32_t s = st.remaining_s;
      snprintf(buf, sizeof(buf), "REMAIN %02lu:%02lu:%02lu",
               static_cast<unsigned long>(s / 3600UL),
               static_cast<unsigned long>((s / 60UL) % 60UL),
               static_cast<unsigned long>(s % 60UL));
      break;
    }
    case DryerMode::Cooldown:
      snprintf(buf, sizeof(buf), "COOL %02lu:%02lu",
               static_cast<unsigned long>(st.cooldown_s / 60UL),
               static_cast<unsigned long>(st.cooldown_s % 60UL));
      break;
    case DryerMode::Done:
      snprintf(buf, sizeof(buf), "COMPLETE");
      break;
    case DryerMode::Error:
      snprintf(buf, sizeof(buf), "ERROR");
      break;
    default:
      snprintf(buf, sizeof(buf), "DURATION %u:%02u h", st.duration_min / 60, st.duration_min % 60);
      break;
  }
  setFontSmall();
  M5.Display.setTextColor(C_TEXT, C_BG);
  M5.Display.drawString(buf, 12, 188);

  M5.Display.fillRect(194, 186, 116, 20, C_BG);
  setFontSmall();
  M5.Display.setTextColor(st.heater_on ? C_WARN : C_MUTED, C_BG);
  M5.Display.drawString(st.heater_on ? "H:ON" : "H:OFF", 196, 188);
  M5.Display.setTextColor(st.fan_on ? C_ACCENT : C_MUTED, C_BG);
  M5.Display.drawString(st.fan_on ? "F:ON" : "F:OFF", 248, 188);
}

void drawMessageLine(const DryerStatus &st) {
  M5.Display.fillRect(12, 204, 296, 18, C_BG);
  setFontSmall();
  std::string text;
  uint16_t color = C_MUTED;
  if (st.mode == DryerMode::Error) {
    text = st.error.empty() ? "Fehler" : st.error;
    color = C_DANGER;
  } else if (!st.notice.empty()) {
    text = st.notice;
    color = C_DANGER;
  } else if (st.mode == DryerMode::Running || st.mode == DryerMode::Paused) {
    text = "Hold B = Stop";
    color = C_MUTED;
  } else if (!st.sensor_found || !st.sensor_ok) {
    text = "No sensor found";
    color = C_WARN;
  } else {
    text = "Sensor: " + (st.sensor_type.empty() ? std::string("?") : st.sensor_type);
    color = C_MUTED;
  }

  constexpr int kLineX = 12;
  constexpr int kLineY = 204;
  constexpr int kLineW = 296;
  constexpr int kTextY = 206;
  const int32_t text_w = M5.Display.textWidth(text.c_str());
  s_message_scrolls = text_w > kLineW;
  M5.Display.setTextColor(color, C_BG);
  if (!s_message_scrolls) {
    M5.Display.drawString(text.c_str(), kLineX, kTextY);
    return;
  }

  // Long messages (e.g. rejected start reasons) scroll horizontally as a marquee.
  constexpr uint32_t kSpeedPxPerSec = 55;
  const int32_t gap = 36;
  const int32_t period = text_w + gap;
  const uint32_t age_ms = st.notice.empty() ? millis() : st.notice_age_ms;
  const int32_t offset = static_cast<int32_t>(
      (static_cast<uint64_t>(age_ms) * kSpeedPxPerSec / 1000ULL) % static_cast<uint32_t>(period));
  M5.Display.setClipRect(kLineX, kLineY, kLineW, 18);
  M5.Display.drawString(text.c_str(), kLineX - offset, kTextY);
  M5.Display.drawString(text.c_str(), kLineX - offset + period, kTextY);
  M5.Display.clearClipRect();
}

const char *buttonHint(const DryerStatus &st) {
  switch (st.mode) {
    case DryerMode::Running: return "A -1C   B Pause   C +1C";
    case DryerMode::Paused: return "A -1C   B Resume  C +1C";
    case DryerMode::Cooldown: return "Cooling - please wait";
    case DryerMode::Done: return "B OK";
    case DryerMode::Error: return "B Acknowledge";
    default: return "A Prev   B Start   C Next";
  }
}

void drawHints(const DryerStatus &st) {
  M5.Display.fillRect(8, 222, 304, 18, C_BG);
  setFontSmall();
  M5.Display.setTextDatum(top_center);
  const uint16_t color = st.mode == DryerMode::Error ? C_DANGER : C_ACCENT;
  M5.Display.setTextColor(color, C_BG);
  M5.Display.drawString(buttonHint(st), kWidth / 2, 224);
  M5.Display.setTextDatum(top_left);
}

void drawStatic() {
  M5.Display.fillScreen(C_BG);
  M5.Display.fillRect(0, 0, kWidth, 34, C_PANEL);
  M5.Display.fillRect(0, 34, kWidth, 1, C_LINE);
  M5.Display.fillRoundRect(10, 44, 148, 116, 12, C_PANEL);
  M5.Display.fillRoundRect(166, 44, 144, 116, 12, C_PANEL);

  M5.Display.pushImage(8, 8, kBrandLogoW, kBrandLogoH, kBrandLogo);
  setFontSmall();
  M5.Display.setTextColor(C_TEXT, C_PANEL);
  M5.Display.drawString("DryBuddy", 102, 11);

  setFontSmall();
  M5.Display.setTextColor(C_MUTED, C_PANEL);
  M5.Display.drawString("TEMPERATURE", 20, 52);
  M5.Display.drawString("PROFILE", 176, 52);
}

void drawOtaOverlay(bool arduino, const std::string &detail, int percent) {
  const int pct = percent < 0 ? 0 : (percent > 100 ? 100 : percent);
  M5.Display.fillScreen(C_BG);
  M5.Display.fillRect(0, 0, kWidth, 34, C_PANEL);
  M5.Display.fillRect(0, 34, kWidth, 1, C_LINE);
  M5.Display.pushImage(8, 8, kBrandLogoW, kBrandLogoH, kBrandLogo);
  setFontSmall();
  M5.Display.setTextColor(C_TEXT, C_PANEL);
  M5.Display.drawString(arduino ? "ArduinoOTA" : "Firmware-Update", 102, 11);

  M5.Display.fillRoundRect(10, 42, 300, 116, 12, C_PANEL);
  setFontSmall();
  M5.Display.setTextColor(C_MUTED, C_PANEL);
  M5.Display.drawString(arduino ? "ARDUINO-OTA" : "GITHUB-OTA", 22, 52);
  setFontMedium();
  M5.Display.setTextColor(C_TEXT, C_PANEL);
  M5.Display.drawString(arduino ? "Update wird empfangen..." : "Firmware wird geladen...", 22, 66);
  setFontSmall();
  M5.Display.setTextColor(C_SOFT, C_PANEL);
  M5.Display.drawString(detail.c_str(), 22, 92);

  M5.Display.fillRoundRect(22, 114, 276, 18, 9, C_PANEL_2);
  if (pct > 0) {
    int w = (276 * pct) / 100;
    if (w < 18) w = 18;
    if (w > 276) w = 276;
    M5.Display.fillRoundRect(22, 114, w, 18, 9, C_ACCENT);
  }

  char pctBuf[16];
  snprintf(pctBuf, sizeof(pctBuf), "%d %%", pct);
  setFontMedium();
  M5.Display.setTextColor(C_ACCENT, C_PANEL);
  M5.Display.setTextDatum(top_center);
  M5.Display.drawString(pctBuf, kWidth / 2, 138);
  M5.Display.setTextDatum(top_left);

  setFontSmall();
  M5.Display.setTextColor(pct >= 99 ? C_ACCENT : C_WARN, C_BG);
  M5.Display.setTextDatum(top_center);
  M5.Display.drawString(pct >= 99 ? "Abschluss - Neustart..." : "Bitte nicht ausschalten",
                        kWidth / 2, 180);
  M5.Display.setTextColor(C_MUTED, C_BG);
  M5.Display.drawString(arduino ? "Empfang ueber ArduinoOTA" : "Download von GitHub", kWidth / 2, 204);
  M5.Display.setTextDatum(top_left);
}

void drawDynamicAll(const DryerStatus &st) {
  drawModeBadge(st.mode);
  drawWifiIcon(wifiSignalBars());
  drawTemperature(st);
  drawHumidity(st);
  drawProfile(st);
  drawProgress(st);
  drawInfoLine(st);
  drawMessageLine(st);
  drawHints(st);
}

void handleButtons() {
  const uint32_t now = millis();
  (void) now;
  if (!M5.BtnB.isPressed()) s_bHoldConsumed = false;

  const DryerStatus st = dryerSnapshot();

  if (M5.BtnA.wasClicked()) {
    if (st.mode == DryerMode::Idle || st.mode == DryerMode::Done) {
      const int next = (static_cast<int>(st.profile_index) + DRY_PROFILE_COUNT - 1) % DRY_PROFILE_COUNT;
      if (st.mode == DryerMode::Done) dryerRequestAck();
      dryerRequestSelectProfile(static_cast<uint8_t>(next));
      audioPlayKey();
    } else if (st.mode == DryerMode::Running || st.mode == DryerMode::Paused) {
      dryerRequestAdjustTarget(-1.0f);
      audioPlayKey();
    }
  }

  if (M5.BtnC.wasClicked()) {
    if (st.mode == DryerMode::Idle || st.mode == DryerMode::Done) {
      const int next = (static_cast<int>(st.profile_index) + 1) % DRY_PROFILE_COUNT;
      if (st.mode == DryerMode::Done) dryerRequestAck();
      dryerRequestSelectProfile(static_cast<uint8_t>(next));
      audioPlayKey();
    } else if (st.mode == DryerMode::Running || st.mode == DryerMode::Paused) {
      dryerRequestAdjustTarget(1.0f);
      audioPlayKey();
    }
  }

  if (M5.BtnB.wasHold()) {
    if (!s_bHoldConsumed && (st.mode == DryerMode::Running || st.mode == DryerMode::Paused)) {
      s_bHoldConsumed = true;
      dryerRequestStop();
      audioPlayKey();
    }
  }

  if (M5.BtnB.wasClicked()) {
    switch (st.mode) {
      case DryerMode::Idle:
        if (dryerRequestStart()) audioPlayKey();
        else audioPlayError();
        break;
      case DryerMode::Done:
      case DryerMode::Error:
        if (dryerRequestAck()) audioPlayKey();
        break;
      case DryerMode::Running:
        if (dryerRequestPause()) audioPlayKey();
        break;
      case DryerMode::Paused:
        if (dryerRequestResume()) audioPlayKey();
        break;
      default:
        break;
    }
  }
}

}  // namespace

void uiBegin() {
  M5.Display.setRotation(0);
  const DrySettings cfg = settingsGet();
  s_dim_timeout_min = cfg.dim_timeout_min;
  s_sleep_timeout_min = cfg.sleep_timeout_min;
  if (s_dim_timeout_min < 0 || s_dim_timeout_min > DRY_SCREEN_TIMEOUT_MAX_MIN) {
    s_dim_timeout_min = DRY_DIM_TIMEOUT_DEFAULT_MIN;
  }
  if (s_sleep_timeout_min < 0 || s_sleep_timeout_min > DRY_SCREEN_TIMEOUT_MAX_MIN) {
    s_sleep_timeout_min = DRY_SLEEP_TIMEOUT_DEFAULT_MIN;
  }
  s_screen_power = ScreenPower::Awake;
  s_last_activity_ms = millis();
  s_suppress_buttons = false;
  M5.Display.setBrightness(DRY_BRIGHTNESS_AWAKE);
  M5.Display.setTextWrap(false);
  M5.Display.setTextDatum(top_left);
  M5.BtnA.setHoldThresh(1500);
  M5.BtnB.setHoldThresh(1500);
  M5.BtnC.setHoldThresh(1500);
  drawStatic();
  s_cache = UiCache();
  s_prev_mode = DryerMode::Idle;
  s_have_prev_mode = false;
  s_last_ui_ms = 0;
  const DryerStatus st = dryerSnapshot();
  drawDynamicAll(st);
  s_cache.valid = true;
  s_cache.mode = st.mode;
  s_cache.profile = st.profile_index;
  s_cache.profile_name = profileName(st.profile_index);
  s_cache.temp_tenths = static_cast<int>(lroundf(st.temperature_c * 10.0f));
  s_cache.hum_tenths = static_cast<int>(lroundf(st.humidity_pct * 10.0f));
  s_cache.target_tenths = static_cast<int>(lroundf(st.target_temp_c * 10.0f));
  s_cache.duration = st.duration_min;
  s_cache.pct = st.progress_pct;
  s_cache.remaining_s = st.remaining_s;
  s_cache.cooldown_s = st.cooldown_s;
  s_cache.heater = st.heater_on;
  s_cache.fan = st.fan_on;
  s_cache.sensor_found = st.sensor_found;
  s_cache.sensor_ok = st.sensor_ok;
  s_cache.error = st.error;
  s_cache.notice = st.notice;
  s_cache.sensor_type = st.sensor_type;
}

void uiLoop() {
  if (otaUpdateInProgress()) {
    noteActivity();
    const bool arduino = otaArduinoActive();
    const OtaState os = otaSnapshot();
    int pct = arduino ? otaArduinoPercent() : os.percent;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    std::string detail;
    if (arduino) {
      detail = "Firmware wird per ArduinoOTA empfangen";
    } else {
      detail = os.latest_version.empty() ? "Update wird vorbereitet..."
                                         : ("Ziel: v" + os.latest_version);
    }
    if (!s_ota_overlay_visible || s_ota_overlay_arduino != arduino ||
        s_ota_overlay_pct != pct || s_ota_overlay_detail != detail) {
      drawOtaOverlay(arduino, detail, pct);
      s_ota_overlay_visible = true;
      s_ota_overlay_arduino = arduino;
      s_ota_overlay_pct = pct;
      s_ota_overlay_detail = detail;
    }
    return;
  }
  if (s_ota_overlay_visible) {
    s_ota_overlay_visible = false;
    s_ota_overlay_pct = -1;
    s_cache = UiCache();
    drawStatic();
    drawDynamicAll(dryerSnapshot());
    return;
  }

  const bool anyPressed = M5.BtnA.isPressed() || M5.BtnB.isPressed() || M5.BtnC.isPressed();
  const bool anyWasPressed = M5.BtnA.wasPressed() || M5.BtnB.wasPressed() || M5.BtnC.wasPressed();
  if (s_screen_power != ScreenPower::Awake && anyWasPressed) {
    noteActivity();
    s_suppress_buttons = true;  // swallow the wake-up press
  }
  if (s_suppress_buttons) {
    if (!anyPressed) s_suppress_buttons = false;  // release consumed as well
  } else {
    if (anyWasPressed) s_last_activity_ms = millis();
    handleButtons();
  }
  updateScreensaver();

  const uint32_t now = millis();
  if (now - s_last_ui_ms < 100) return;
  s_last_ui_ms = now;

  const DryerStatus st = dryerSnapshot();

  if (!s_have_prev_mode) {
    s_prev_mode = st.mode;
    s_have_prev_mode = true;
  } else if (st.mode != s_prev_mode) {
    if (st.mode == DryerMode::Error) {
      audioPlayError();
    } else if (st.mode == DryerMode::Cooldown && s_prev_mode == DryerMode::Running &&
               st.remaining_s == 0) {
      audioPlayDone();
    }
    s_prev_mode = st.mode;
  }

  const int wifi_bars = wifiSignalBars();
  if (wifi_bars != s_cache.wifi_bars) drawWifiIcon(wifi_bars);

  const std::string current_profile_name = profileName(st.profile_index);
  if (!s_cache.valid) {
    drawDynamicAll(st);
    s_cache.valid = true;
  } else {
    const bool mode_changed = st.mode != s_cache.mode;
    if (mode_changed) drawModeBadge(st.mode);

    const int temp_tenths = static_cast<int>(lroundf(st.temperature_c * 10.0f));
    const int hum_tenths = static_cast<int>(lroundf(st.humidity_pct * 10.0f));
    if (temp_tenths != s_cache.temp_tenths || hum_tenths != s_cache.hum_tenths ||
        st.sensor_found != s_cache.sensor_found || st.sensor_ok != s_cache.sensor_ok) {
      drawTemperature(st);
      drawHumidity(st);
    }

    const int target_tenths = static_cast<int>(lroundf(st.target_temp_c * 10.0f));
    if (st.profile_index != s_cache.profile || current_profile_name != s_cache.profile_name ||
        target_tenths != s_cache.target_tenths || st.duration_min != s_cache.duration) {
      drawProfile(st);
    }

    if (st.progress_pct != s_cache.pct || mode_changed) drawProgress(st);

    if (st.remaining_s != s_cache.remaining_s || st.cooldown_s != s_cache.cooldown_s ||
        mode_changed || st.heater_on != s_cache.heater || st.fan_on != s_cache.fan) {
      drawInfoLine(st);
    }

    if (st.error != s_cache.error || st.notice != s_cache.notice ||
        st.sensor_type != s_cache.sensor_type ||
        st.sensor_found != s_cache.sensor_found || st.sensor_ok != s_cache.sensor_ok ||
        mode_changed) {
      drawMessageLine(st);
    } else if (!st.notice.empty() && s_message_scrolls) {
      drawMessageLine(st);
    }

    if (mode_changed) drawHints(st);
  }

  s_cache.mode = st.mode;
  s_cache.profile = st.profile_index;
  s_cache.profile_name = current_profile_name;
  s_cache.temp_tenths = static_cast<int>(lroundf(st.temperature_c * 10.0f));
  s_cache.hum_tenths = static_cast<int>(lroundf(st.humidity_pct * 10.0f));
  s_cache.target_tenths = static_cast<int>(lroundf(st.target_temp_c * 10.0f));
  s_cache.duration = st.duration_min;
  s_cache.pct = st.progress_pct;
  s_cache.remaining_s = st.remaining_s;
  s_cache.cooldown_s = st.cooldown_s;
  s_cache.heater = st.heater_on;
  s_cache.fan = st.fan_on;
  s_cache.sensor_found = st.sensor_found;
  s_cache.sensor_ok = st.sensor_ok;
  s_cache.error = st.error;
  s_cache.notice = st.notice;
  s_cache.sensor_type = st.sensor_type;
}
