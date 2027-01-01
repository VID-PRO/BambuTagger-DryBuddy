#include "web_server.h"
#include "audio.h"
#include "config.h"
#include "dryer.h"
#include "log.h"
#include "mqtt_bridge.h"
#include "ota.h"
#include "sensors.h"
#include "settings.h"
#include "web_assets.h"
#include "wifi_portal.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_system.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace {

WebServer s_server(80);
uint32_t s_restart_at = 0;

std::string trimText(const std::string &src) {
  size_t a = 0, b = src.size();
  while (a < b && std::isspace(static_cast<unsigned char>(src[a]))) a++;
  while (b > a && std::isspace(static_cast<unsigned char>(src[b - 1]))) b--;
  return src.substr(a, b - a);
}

void sendJsonDoc(int code, const JsonDocument &doc) {
  String out;
  serializeJson(doc, out);
  s_server.send(code, "application/json; charset=utf-8", out);
}

void sendError(int code, const char *message) {
  StaticJsonDocument<256> doc;
  doc["ok"] = false;
  doc["message"] = message;
  sendJsonDoc(code, doc);
}

void sendOk(const char *message) {
  StaticJsonDocument<256> doc;
  doc["ok"] = true;
  doc["message"] = message;
  sendJsonDoc(200, doc);
}

void handleRoot() {
  s_server.sendHeader("Cache-Control", "no-store");
  s_server.send_P(200, "text/html; charset=utf-8", WEB_INDEX_HTML);
}

void handleFaviconSvg() {
  s_server.sendHeader("Cache-Control", "public, max-age=86400");
  s_server.send_P(200, "image/svg+xml", reinterpret_cast<PGM_P>(WEB_FAVICON_SVG),
                  WEB_FAVICON_SVG_LEN);
}

void handleFaviconIco() {
  s_server.sendHeader("Cache-Control", "public, max-age=86400");
  s_server.send_P(200, "image/x-icon", reinterpret_cast<PGM_P>(WEB_FAVICON_ICO),
                  WEB_FAVICON_ICO_LEN);
}

void handleAppleTouchIcon() {
  s_server.sendHeader("Cache-Control", "public, max-age=86400");
  s_server.send_P(200, "image/png", reinterpret_cast<PGM_P>(WEB_APPLE_TOUCH),
                  WEB_APPLE_TOUCH_LEN);
}

void handleStatus() {
  const DryerStatus st = dryerSnapshot();
  const DrySettings cfg = settingsGet();
  const SensorSnapshot sen = sensorsSnapshot();
  const MqttBridgeState mqtt = mqttBridgeSnapshot();

  DynamicJsonDocument doc(4096);
  doc["ok"] = true;
  doc["version"] = DRYBUDDY_VERSION;
  doc["uptime_s"] = static_cast<uint32_t>(millis() / 1000);
  doc["hostname"] = DRYBUDDY_HOSTNAME;
  doc["wifi_connected"] = WiFi.status() == WL_CONNECTED;
  doc["wifi_ssid"] = WiFi.status() == WL_CONNECTED ? WiFi.SSID() : String("");
  doc["ip"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("");
  doc["rssi"] = WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
  const bool ap_active = wifiPortalApActive();
  doc["ap_active"] = ap_active;
  doc["ap_ssid"] = DRYBUDDY_AP_SSID;
  doc["ap_password"] = DRYBUDDY_AP_PASSWORD;
  doc["ap_ip"] = ap_active ? WiFi.softAPIP().toString() : String("");
  doc["heap_free"] = ESP.getFreeHeap();

  doc["mode"] = dryerModeName(st.mode);
  doc["mode_label"] = dryerModeLabel(st.mode);
  doc["profile_index"] = st.profile_index;
  doc["profile_name"] = profileName(st.profile_index);
  doc["target_temp_c"] = st.target_temp_c;
  doc["duration_min"] = st.duration_min;
  doc["remaining_s"] = st.remaining_s;
  doc["elapsed_s"] = st.elapsed_s;
  doc["cooldown_s"] = st.cooldown_s;
  doc["progress_pct"] = st.progress_pct;
  doc["heater_on"] = st.heater_on;
  doc["fan_on"] = st.fan_on;
  doc["error"] = st.error;
  doc["notice"] = st.notice;
  doc["sensor_found"] = sen.found;
  doc["sensor_ok"] = sen.ok;
  doc["sensor_type"] = sen.type;
  doc["temperature_c"] = sen.temp_c;
  doc["humidity_pct"] = sen.humidity_pct;

  doc["mqtt_configured"] = mqtt.configured;
  doc["mqtt_connected"] = mqtt.connected;
  doc["mqtt_status"] = mqtt.status;
  doc["mqtt_device_id"] = mqtt.device_id;

  JsonArray profiles = doc.createNestedArray("profiles");
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) {
    JsonObject p = profiles.createNestedObject();
    p["name"] = cfg.profiles[i].name;
    p["target_c"] = cfg.profiles[i].target_c;
    p["duration_min"] = cfg.profiles[i].duration_min;
  }
  sendJsonDoc(200, doc);
}

void handleControl() {
  if (!s_server.hasArg("plain")) {
    sendError(400, "JSON body missing");
    return;
  }
  StaticJsonDocument<512> in;
  const DeserializationError err = deserializeJson(in, s_server.arg("plain"));
  if (err || !in.is<JsonObject>()) {
    sendError(400, "Invalid JSON");
    return;
  }
  const char *action = in["action"] | "";
  if (strcmp(action, "start") == 0) {
    const int profile = in["profile_index"] | -1;
    if (!dryerRequestStart(profile)) {
      sendError(409, "Start nicht moeglich: Sensor fehlt oder Trocknung laeuft bereits");
      return;
    }
    sendOk("Trocknung gestartet");
  } else if (strcmp(action, "pause") == 0) {
    if (!dryerRequestPause()) {
      sendError(409, "Trocknung laeuft nicht");
      return;
    }
    sendOk("Trocknung pausiert");
  } else if (strcmp(action, "resume") == 0) {
    if (!dryerRequestResume()) {
      sendError(409, "Trocknung ist nicht pausiert");
      return;
    }
    sendOk("Trocknung fortgesetzt");
  } else if (strcmp(action, "stop") == 0) {
    if (!dryerRequestStop()) {
      sendError(409, "Trocknung laeuft nicht");
      return;
    }
    sendOk("Trocknung gestoppt - Kuehlphase laeuft");
  } else if (strcmp(action, "ack") == 0) {
    if (!dryerRequestAck()) {
      sendError(409, "Nichts zu quittieren");
      return;
    }
    sendOk("Quittiert");
  } else if (strcmp(action, "select") == 0) {
    const int idx = in["profile_index"] | -1;
    if (idx < 0 || idx >= DRY_PROFILE_COUNT || !dryerRequestSelectProfile(static_cast<uint8_t>(idx))) {
      sendError(409, "Profil kann jetzt nicht gewechselt werden");
      return;
    }
    sendOk("Profil gewaehlt");
  } else if (strcmp(action, "adjust_target") == 0) {
    const float delta = in["delta_c"] | 0.0f;
    if (!dryerRequestAdjustTarget(delta)) {
      sendError(409, "Zieltemperatur kann jetzt nicht geaendert werden");
      return;
    }
    sendOk("Zieltemperatur angepasst");
  } else if (strcmp(action, "set_target") == 0) {
    const float target = in["target_c"] | NAN;
    if (!dryerRequestSetTarget(target)) {
      sendError(409, "Zieltemperatur kann jetzt nicht geaendert werden");
      return;
    }
    sendOk("Zieltemperatur gesetzt");
  } else {
    sendError(400, "Unbekannte Aktion");
  }
}

void handleProfilesGet() {
  const DrySettings cfg = settingsGet();
  DynamicJsonDocument doc(2048);
  doc["ok"] = true;
  doc["min_target_c"] = DRY_MIN_TARGET_C;
  doc["max_target_c"] = DRY_MAX_TARGET_C;
  doc["min_duration_min"] = DRY_MIN_DURATION_MIN;
  doc["max_duration_min"] = DRY_MAX_DURATION_MIN;
  JsonArray profiles = doc.createNestedArray("profiles");
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) {
    JsonObject p = profiles.createNestedObject();
    p["name"] = cfg.profiles[i].name;
    p["target_c"] = cfg.profiles[i].target_c;
    p["duration_min"] = cfg.profiles[i].duration_min;
  }
  sendJsonDoc(200, doc);
}

void handleProfilesPost() {
  if (!s_server.hasArg("plain")) {
    sendError(400, "JSON body missing");
    return;
  }
  DynamicJsonDocument in(2048);
  const DeserializationError err = deserializeJson(in, s_server.arg("plain"));
  if (err || !in.is<JsonObject>()) {
    sendError(400, "Invalid JSON");
    return;
  }
  JsonArray arr = in["profiles"].as<JsonArray>();
  if (arr.isNull() || arr.size() != DRY_PROFILE_COUNT) {
    char msg[64];
    snprintf(msg, sizeof(msg), "Genau %u Profile erwartet", static_cast<unsigned>(DRY_PROFILE_COUNT));
    sendError(400, msg);
    return;
  }
  DryProfile next[DRY_PROFILE_COUNT];
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) {
    JsonObject p = arr[i].as<JsonObject>();
    if (p.isNull()) {
      sendError(400, "Ungueltiges Profil");
      return;
    }
    if (!p["name"].is<const char *>()) {
      sendError(400, "Profilname fehlt");
      return;
    }
    const char *name = p["name"].as<const char *>();
    if (name == nullptr || !profileNameValid(name)) {
      char msg[96];
      snprintf(msg, sizeof(msg), "Profilname muss 1 bis %u Zeichen haben (ohne Steuerzeichen)",
               static_cast<unsigned>(DRY_PROFILE_NAME_MAX));
      sendError(400, msg);
      return;
    }
    const float target = p["target_c"] | NAN;
    const int duration = p["duration_min"] | -1;
    if (!profileTargetValid(target)) {
      sendError(400, "Zieltemperatur muss zwischen 30 und 70 C liegen");
      return;
    }
    if (duration < DRY_MIN_DURATION_MIN || duration > DRY_MAX_DURATION_MIN) {
      sendError(400, "Dauer muss zwischen 15 und 1440 Minuten liegen");
      return;
    }
    std::string cleanName(name);
    while (!cleanName.empty() && (cleanName.front() == ' ' || cleanName.front() == '\t')) cleanName.erase(cleanName.begin());
    while (!cleanName.empty() && (cleanName.back() == ' ' || cleanName.back() == '\t')) cleanName.pop_back();
    next[i].name = cleanName;
    next[i].target_c = roundf(target);
    next[i].duration_min = static_cast<uint16_t>(duration);
  }
  if (!settingsSaveProfiles(next)) {
    sendError(500, "Profile konnten nicht gespeichert werden");
    return;
  }
  sendOk("Profile gespeichert");
}

void handleSettingsGet() {
  const DrySettings cfg = settingsGet();
  DynamicJsonDocument doc(2048);
  doc["ok"] = true;
  doc["wifi_ssid"] = cfg.wifi_ssid;
  doc["wifi_password_set"] = !cfg.wifi_password.empty();
  doc["mqtt_host"] = cfg.mqtt_host;
  doc["mqtt_port"] = cfg.mqtt_port;
  doc["mqtt_username"] = cfg.mqtt_username;
  doc["mqtt_password_set"] = !cfg.mqtt_password.empty();
  doc["mqtt_discovery_prefix"] = cfg.mqtt_discovery_prefix;
  doc["volume"] = cfg.volume;
  doc["dim_timeout_min"] = cfg.dim_timeout_min;
  doc["sleep_timeout_min"] = cfg.sleep_timeout_min;
  sendJsonDoc(200, doc);
}

void handleSettingsPost() {
  if (!s_server.hasArg("plain")) {
    sendError(400, "JSON body missing");
    return;
  }
  DynamicJsonDocument in(2048);
  const DeserializationError err = deserializeJson(in, s_server.arg("plain"));
  if (err || !in.is<JsonObject>()) {
    sendError(400, "Invalid JSON");
    return;
  }
  DrySettings next = settingsGet();

  if (in["wifi_ssid"].is<const char *>()) next.wifi_ssid = trimText(in["wifi_ssid"].as<const char *>());
  if (in["wifi_password"].is<const char *>()) {
    const std::string pass = in["wifi_password"].as<const char *>();
    if (!pass.empty()) next.wifi_password = pass;
  }
  if (in["mqtt_host"].is<const char *>()) next.mqtt_host = trimText(in["mqtt_host"].as<const char *>());
  if (in["mqtt_port"].is<int>()) {
    const int port = in["mqtt_port"].as<int>();
    if (port < 1 || port > 65535) {
      sendError(400, "MQTT-Port muss zwischen 1 und 65535 liegen");
      return;
    }
    next.mqtt_port = static_cast<uint16_t>(port);
  }
  if (in["mqtt_username"].is<const char *>()) {
    next.mqtt_username = trimText(in["mqtt_username"].as<const char *>());
  }
  if (in["mqtt_password"].is<const char *>()) {
    const std::string pass = in["mqtt_password"].as<const char *>();
    if (!pass.empty()) next.mqtt_password = pass;
  }
  if (in["mqtt_discovery_prefix"].is<const char *>()) {
    std::string prefix = trimText(in["mqtt_discovery_prefix"].as<const char *>());
    while (!prefix.empty() && (prefix.front() == '/' || prefix.front() == ' ')) prefix.erase(prefix.begin());
    while (!prefix.empty() && (prefix.back() == '/' || prefix.back() == ' ')) prefix.pop_back();
    if (prefix.empty()) prefix = MQTT_DISCOVERY_PREFIX_DEFAULT;
    if (prefix.size() > 64) {
      sendError(400, "Discovery-Praefix ist zu lang");
      return;
    }
    for (char &c : prefix) {
      if (std::isspace(static_cast<unsigned char>(c))) {
        sendError(400, "Discovery-Praefix darf keine Leerzeichen enthalten");
        return;
      }
    }
    next.mqtt_discovery_prefix = prefix;
  }
  if (in["volume"].is<int>()) {
    const int vol = in["volume"].as<int>();
    if (vol < 0 || vol > DRY_VOLUME_MAX) {
      sendError(400, "Lautstaerke muss zwischen 0 und 100 liegen");
      return;
    }
    next.volume = static_cast<uint8_t>(vol);
  }
  if (in["dim_timeout_min"].is<int>()) {
    const int dim_min = in["dim_timeout_min"].as<int>();
    if (dim_min < 0 || dim_min > DRY_SCREEN_TIMEOUT_MAX_MIN) {
      sendError(400, "Dimmen-Zeit muss zwischen 0 und 1440 Minuten liegen");
      return;
    }
    next.dim_timeout_min = static_cast<uint16_t>(dim_min);
  }
  if (in["sleep_timeout_min"].is<int>()) {
    const int sleep_min = in["sleep_timeout_min"].as<int>();
    if (sleep_min < 0 || sleep_min > DRY_SCREEN_TIMEOUT_MAX_MIN) {
      sendError(400, "Schlaf-Zeit muss zwischen 0 und 1440 Minuten liegen");
      return;
    }
    next.sleep_timeout_min = static_cast<uint16_t>(sleep_min);
  }

  if (next.wifi_ssid.empty()) {
    sendError(400, "WLAN-SSID darf nicht leer sein");
    return;
  }
  if (!settingsSave(next)) {
    sendError(500, "Einstellungen konnten nicht gespeichert werden");
    return;
  }
  sendOk("Gespeichert - Neustart...");
  s_restart_at = millis() + 1500;
}

void handleWifiScan() {
  using ScanEntry = std::pair<std::string, std::pair<int, bool>>;
  std::vector<ScanEntry> found;
  const int n = WiFi.scanNetworks();
  if (n > 0) {
    for (int i = 0; i < n; i++) {
      String ssid = WiFi.SSID(i);
      if (ssid.length() == 0) continue;
      bool duplicate = false;
      for (const auto &e : found) {
        if (e.first == ssid.c_str()) {
          duplicate = true;
          break;
        }
      }
      if (!duplicate) {
        found.push_back({std::string(ssid.c_str()),
                         {WiFi.RSSI(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN}});
      }
    }
  }
  WiFi.scanDelete();
  std::sort(found.begin(), found.end(),
            [](const ScanEntry &a, const ScanEntry &b) { return a.second.first > b.second.first; });

  DynamicJsonDocument doc(4096);
  doc["ok"] = true;
  JsonArray arr = doc.createNestedArray("networks");
  for (const auto &e : found) {
    JsonObject o = arr.createNestedObject();
    o["ssid"] = e.first;
    o["rssi"] = e.second.first;
    o["secure"] = e.second.second;
  }
  sendJsonDoc(200, doc);
}

void handleReboot() {
  sendOk("Neustart...");
  s_restart_at = millis() + 1200;
}

void handleAudioTest() {
  const DrySettings cfg = settingsGet();
  audioSetVolume(cfg.volume);
  audioPlayTest();
  sendOk("Testton abgespielt");
}

void handleOtaStatus() {
  const OtaState s = otaSnapshot();
  StaticJsonDocument<1024> doc;
  doc["ok"] = true;
  doc["busy"] = s.busy;
  doc["checked"] = s.checked;
  doc["update_available"] = s.update_available;
  doc["percent"] = s.percent;
  doc["current"] = s.current_version;
  doc["latest"] = s.latest_version;
  doc["status"] = s.status;
  doc["release_url"] = s.release_url;
  sendJsonDoc(200, doc);
}

void handleOtaCheck() {
  const OtaState s = otaSnapshot();
  if (s.busy) {
    sendError(409, "Es laeuft bereits ein Update-Vorgang");
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    sendError(409, "WLAN nicht verbunden");
    return;
  }
  if (!otaStartCheck()) {
    sendError(500, "OTA-Pruefung konnte nicht gestartet werden");
    return;
  }
  sendOk("Suche nach dem neuesten GitHub-Release...");
}

void handleOtaUpdate() {
  const OtaState s = otaSnapshot();
  if (s.busy) {
    sendError(409, "Es laeuft bereits ein Update-Vorgang");
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    sendError(409, "WLAN nicht verbunden");
    return;
  }
  const DryerStatus st = dryerSnapshot();
  if (st.mode == DryerMode::Running || st.mode == DryerMode::Paused ||
      st.mode == DryerMode::Cooldown) {
    sendError(409, "Bitte zuerst die Trocknung stoppen und abkuehlen lassen");
    return;
  }
  if (!otaStartUpdate()) {
    sendError(500, "OTA-Update konnte nicht gestartet werden");
    return;
  }
  sendOk("Update wird gestartet...");
}

void handleLog() {
  const std::vector<std::string> lines = logSnapshot();
  DynamicJsonDocument doc(8192);
  doc["ok"] = true;
  JsonArray arr = doc.createNestedArray("lines");
  for (const auto &line : lines) arr.add(line);
  sendJsonDoc(200, doc);
}

void handleNotFound() {
  if (s_server.uri().startsWith("/api/")) {
    sendError(404, "Not found");
  } else {
    s_server.send(404, "text/plain; charset=utf-8", "Not found");
  }
}

}  // namespace

void webBegin() {
  s_server.on("/", HTTP_GET, handleRoot);
  s_server.on("/favicon.svg", HTTP_GET, handleFaviconSvg);
  s_server.on("/favicon.ico", HTTP_GET, handleFaviconIco);
  s_server.on("/apple-touch-icon.png", HTTP_GET, handleAppleTouchIcon);
  s_server.on("/api/status", HTTP_GET, handleStatus);
  s_server.on("/api/control", HTTP_POST, handleControl);
  s_server.on("/api/profiles", HTTP_GET, handleProfilesGet);
  s_server.on("/api/profiles", HTTP_POST, handleProfilesPost);
  s_server.on("/api/settings", HTTP_GET, handleSettingsGet);
  s_server.on("/api/settings", HTTP_POST, handleSettingsPost);
  s_server.on("/api/wifi/scan", HTTP_POST, handleWifiScan);
  s_server.on("/api/reboot", HTTP_POST, handleReboot);
  s_server.on("/api/audio/test", HTTP_POST, handleAudioTest);
  s_server.on("/api/ota/status", HTTP_GET, handleOtaStatus);
  s_server.on("/api/ota/check", HTTP_POST, handleOtaCheck);
  s_server.on("/api/ota/update", HTTP_POST, handleOtaUpdate);
  s_server.on("/api/log", HTTP_GET, handleLog);
  s_server.onNotFound(handleNotFound);
  s_server.begin();
  Serial.println("[web] UI on port 80");
}

void webLoop() {
  s_server.handleClient();
  if (s_restart_at != 0 && static_cast<int32_t>(millis() - s_restart_at) >= 0) {
    s_restart_at = 0;
    Serial.println("[web] restarting after settings save");
    esp_restart();
  }
}
