#include "settings.h"

#include <Arduino.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cmath>
#include <cstring>

namespace {

SemaphoreHandle_t s_mutex = nullptr;
DrySettings s_settings;
bool s_loaded = false;

const char *const kProfileNames[DRY_PROFILE_COUNT] = {"PLA", "PETG", "ABS", "TPU", "PA", "PC", "ASA", "PVA"};
const float kDefaultTargets[DRY_PROFILE_COUNT] = {45.0f, 55.0f, 65.0f, 45.0f, 70.0f, 70.0f, 65.0f, 45.0f};
const uint16_t kDefaultDurations[DRY_PROFILE_COUNT] = {240, 360, 360, 240, 480, 360, 360, 240};

std::string trimProfileName(const std::string &name) {
  size_t a = 0, b = name.size();
  while (a < b && (name[a] == ' ' || name[a] == '\t' || name[a] == '\r' || name[a] == '\n')) a++;
  while (b > a && (name[b - 1] == ' ' || name[b - 1] == '\t' || name[b - 1] == '\r' || name[b - 1] == '\n')) b--;
  return name.substr(a, b - a);
}

std::string cleanProfileName(const std::string &name, const char *fallback) {
  const std::string trimmed = trimProfileName(name);
  if (!profileNameValid(trimmed)) return std::string(fallback);
  return trimmed;
}

std::string prefToString(Preferences &prefs, const char *key, const char *fallback) {
  if (!prefs.isKey(key)) return std::string(fallback ? fallback : "");
  const String value = prefs.getString(key, fallback ? fallback : "");
  return std::string(value.c_str());
}

std::string cleanDiscoveryPrefix(std::string prefix) {
  size_t a = 0, b = prefix.size();
  while (a < b && (prefix[a] == '/' || prefix[a] == ' ' || prefix[a] == '\t')) a++;
  while (b > a && (prefix[b - 1] == '/' || prefix[b - 1] == ' ' || prefix[b - 1] == '\t')) b--;
  std::string out = prefix.substr(a, b - a);
  if (out.empty()) out = MQTT_DISCOVERY_PREFIX_DEFAULT;
  if (out.size() > 64) out.resize(64);
  return out;
}

}  // namespace

bool profileNameValid(const std::string &name) {
  const std::string trimmed = trimProfileName(name);
  if (trimmed.empty() || trimmed.size() > DRY_PROFILE_NAME_MAX) return false;
  for (char ch : trimmed) {
    const unsigned char c = static_cast<unsigned char>(ch);
    if (c < 0x20 || c == 0x7f) return false;
  }
  return true;
}

std::string profileName(uint8_t index) {
  if (index >= DRY_PROFILE_COUNT) return "?";
  std::string name;
  if (s_mutex != nullptr) xSemaphoreTake(s_mutex, portMAX_DELAY);
  name = s_settings.profiles[index].name;
  if (s_mutex != nullptr) xSemaphoreGive(s_mutex);
  if (name.empty()) name = kProfileNames[index];
  return name;
}

bool profileTargetValid(float target_c) {
  return std::isfinite(target_c) && target_c >= DRY_MIN_TARGET_C && target_c <= DRY_MAX_TARGET_C;
}

bool profileDurationValid(uint16_t duration_min) {
  return duration_min >= DRY_MIN_DURATION_MIN && duration_min <= DRY_MAX_DURATION_MIN;
}

void settingsDefaultProfiles(DryProfile out[DRY_PROFILE_COUNT]) {
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) {
    out[i].name = kProfileNames[i];
    out[i].target_c = kDefaultTargets[i];
    out[i].duration_min = kDefaultDurations[i];
  }
}

void settingsBegin() {
  if (s_mutex == nullptr) s_mutex = xSemaphoreCreateMutex();

  Preferences prefs;
  prefs.begin("drybuddy", true);
  DrySettings loaded;
  loaded.wifi_ssid = prefToString(prefs, "wifi_ssid", WIFI_SSID);
  loaded.wifi_password = prefToString(prefs, "wifi_pass", WIFI_PASSWORD);
  loaded.mqtt_host = prefToString(prefs, "mqtt_host", "");
  const unsigned mqtt_port = prefs.getUShort("mqtt_port", MQTT_DEFAULT_PORT);
  loaded.mqtt_port = (mqtt_port >= 1 && mqtt_port <= 65535)
                         ? static_cast<uint16_t>(mqtt_port)
                         : static_cast<uint16_t>(MQTT_DEFAULT_PORT);
  loaded.mqtt_username = prefToString(prefs, "mqtt_user", "");
  loaded.mqtt_password = prefToString(prefs, "mqtt_pass", "");
  loaded.mqtt_discovery_prefix =
      cleanDiscoveryPrefix(prefToString(prefs, "mqtt_prefix", MQTT_DISCOVERY_PREFIX_DEFAULT));
  const unsigned volume = prefs.getUShort("volume", DRY_VOLUME_DEFAULT);
  loaded.volume = volume > DRY_VOLUME_MAX ? DRY_VOLUME_DEFAULT : static_cast<uint8_t>(volume);
  const unsigned dim_min = prefs.getUShort("dim_min", DRY_DIM_TIMEOUT_DEFAULT_MIN);
  loaded.dim_timeout_min = dim_min > DRY_SCREEN_TIMEOUT_MAX_MIN
                               ? static_cast<uint16_t>(DRY_DIM_TIMEOUT_DEFAULT_MIN)
                               : static_cast<uint16_t>(dim_min);
  const unsigned sleep_min = prefs.getUShort("sleep_min", DRY_SLEEP_TIMEOUT_DEFAULT_MIN);
  loaded.sleep_timeout_min = sleep_min > DRY_SCREEN_TIMEOUT_MAX_MIN
                                 ? static_cast<uint16_t>(DRY_SLEEP_TIMEOUT_DEFAULT_MIN)
                                 : static_cast<uint16_t>(sleep_min);

  settingsDefaultProfiles(loaded.profiles);
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) {
    char kt[12], km[12], kn[12];
    snprintf(kt, sizeof(kt), "p%u_t", i);
    snprintf(km, sizeof(km), "p%u_m", i);
    snprintf(kn, sizeof(kn), "p%u_n", i);
    if (prefs.isKey(kn)) {
      const std::string stored = prefToString(prefs, kn, "");
      if (profileNameValid(stored)) loaded.profiles[i].name = cleanProfileName(stored, kProfileNames[i]);
    }
    if (prefs.isKey(kt)) {
      const float t = prefs.getFloat(kt, loaded.profiles[i].target_c);
      if (profileTargetValid(t)) loaded.profiles[i].target_c = t;
    }
    if (prefs.isKey(km)) {
      const unsigned m = prefs.getUShort(km, loaded.profiles[i].duration_min);
      if (profileDurationValid(static_cast<uint16_t>(m))) {
        loaded.profiles[i].duration_min = static_cast<uint16_t>(m);
      }
    }
  }
  prefs.end();

  if (s_mutex != nullptr) xSemaphoreTake(s_mutex, portMAX_DELAY);
  s_settings = loaded;
  s_loaded = true;
  if (s_mutex != nullptr) xSemaphoreGive(s_mutex);

  Serial.printf("[settings] WiFi=%s, MQTT=%s:%u, volume=%u, profiles: ",
                loaded.wifi_ssid.empty() ? "(setup AP)" : loaded.wifi_ssid.c_str(),
                loaded.mqtt_host.empty() ? "(disabled)" : loaded.mqtt_host.c_str(),
                static_cast<unsigned>(loaded.mqtt_port), static_cast<unsigned>(loaded.volume));
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) {
    Serial.printf("%s=%.0fC/%umin%s", loaded.profiles[i].name.c_str(), loaded.profiles[i].target_c,
                  static_cast<unsigned>(loaded.profiles[i].duration_min),
                  i + 1 < DRY_PROFILE_COUNT ? ", " : "\n");
  }
}

DrySettings settingsGet() {
  DrySettings out;
  if (s_mutex != nullptr) xSemaphoreTake(s_mutex, portMAX_DELAY);
  out = s_settings;
  if (s_mutex != nullptr) xSemaphoreGive(s_mutex);
  return out;
}

bool settingsSave(const DrySettings &settings) {
  if (!s_loaded) settingsBegin();
  DrySettings next = settings;
  next.mqtt_port = (next.mqtt_port >= 1 && next.mqtt_port <= 65535)
                       ? next.mqtt_port
                       : static_cast<uint16_t>(MQTT_DEFAULT_PORT);
  next.mqtt_discovery_prefix = cleanDiscoveryPrefix(next.mqtt_discovery_prefix);
  next.volume = next.volume > DRY_VOLUME_MAX ? DRY_VOLUME_DEFAULT : next.volume;
  if (next.dim_timeout_min > DRY_SCREEN_TIMEOUT_MAX_MIN) {
    next.dim_timeout_min = DRY_DIM_TIMEOUT_DEFAULT_MIN;
  }
  if (next.sleep_timeout_min > DRY_SCREEN_TIMEOUT_MAX_MIN) {
    next.sleep_timeout_min = DRY_SLEEP_TIMEOUT_DEFAULT_MIN;
  }
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) {
    next.profiles[i].name = cleanProfileName(next.profiles[i].name, kProfileNames[i]);
    if (!profileTargetValid(next.profiles[i].target_c)) {
      next.profiles[i].target_c = kDefaultTargets[i];
    }
    if (!profileDurationValid(next.profiles[i].duration_min)) {
      next.profiles[i].duration_min = kDefaultDurations[i];
    }
  }

  Preferences prefs;
  if (!prefs.begin("drybuddy", false)) {
    Serial.println("[settings] could not open NVS namespace");
    return false;
  }
  prefs.putString("wifi_ssid", next.wifi_ssid.c_str());
  prefs.putString("wifi_pass", next.wifi_password.c_str());
  prefs.putString("mqtt_host", next.mqtt_host.c_str());
  prefs.putUShort("mqtt_port", next.mqtt_port);
  prefs.putString("mqtt_user", next.mqtt_username.c_str());
  prefs.putString("mqtt_pass", next.mqtt_password.c_str());
  prefs.putString("mqtt_prefix", next.mqtt_discovery_prefix.c_str());
  prefs.putUShort("volume", next.volume);
  prefs.putUShort("dim_min", next.dim_timeout_min);
  prefs.putUShort("sleep_min", next.sleep_timeout_min);
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) {
    char kt[12], km[12], kn[12];
    snprintf(kt, sizeof(kt), "p%u_t", i);
    snprintf(km, sizeof(km), "p%u_m", i);
    snprintf(kn, sizeof(kn), "p%u_n", i);
    prefs.putString(kn, next.profiles[i].name.c_str());
    prefs.putFloat(kt, next.profiles[i].target_c);
    prefs.putUShort(km, next.profiles[i].duration_min);
  }
  prefs.end();

  if (s_mutex != nullptr) xSemaphoreTake(s_mutex, portMAX_DELAY);
  s_settings = next;
  if (s_mutex != nullptr) xSemaphoreGive(s_mutex);
  Serial.printf("[settings] saved (WiFi=%s, MQTT=%s:%u)\n",
                next.wifi_ssid.empty() ? "(setup AP)" : next.wifi_ssid.c_str(),
                next.mqtt_host.empty() ? "(disabled)" : next.mqtt_host.c_str(),
                static_cast<unsigned>(next.mqtt_port));
  return true;
}

bool settingsSaveProfiles(const DryProfile profiles[DRY_PROFILE_COUNT]) {
  if (!s_loaded) settingsBegin();
  DryProfile validated[DRY_PROFILE_COUNT];
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) {
    validated[i] = profiles[i];
    validated[i].name = cleanProfileName(validated[i].name, kProfileNames[i]);
    if (!profileTargetValid(validated[i].target_c)) validated[i].target_c = kDefaultTargets[i];
    if (!profileDurationValid(validated[i].duration_min)) validated[i].duration_min = kDefaultDurations[i];
  }

  Preferences prefs;
  if (!prefs.begin("drybuddy", false)) {
    Serial.println("[settings] could not open NVS namespace");
    return false;
  }
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) {
    char kt[12], km[12], kn[12];
    snprintf(kt, sizeof(kt), "p%u_t", i);
    snprintf(km, sizeof(km), "p%u_m", i);
    snprintf(kn, sizeof(kn), "p%u_n", i);
    prefs.putString(kn, validated[i].name.c_str());
    prefs.putFloat(kt, validated[i].target_c);
    prefs.putUShort(km, validated[i].duration_min);
  }
  prefs.end();

  if (s_mutex != nullptr) xSemaphoreTake(s_mutex, portMAX_DELAY);
  for (uint8_t i = 0; i < DRY_PROFILE_COUNT; i++) s_settings.profiles[i] = validated[i];
  if (s_mutex != nullptr) xSemaphoreGive(s_mutex);
  Serial.println("[settings] profiles saved");
  return true;
}
