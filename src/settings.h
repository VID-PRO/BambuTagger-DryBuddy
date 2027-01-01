#pragma once

#include <stdint.h>
#include <string>

#include "config.h"

struct DryProfile {
  std::string name;
  float target_c = 45.0f;
  uint16_t duration_min = 240;
};

struct DrySettings {
  std::string wifi_ssid;
  std::string wifi_password;
  std::string mqtt_host;  // empty = disabled
  uint16_t mqtt_port = MQTT_DEFAULT_PORT;
  std::string mqtt_username;
  std::string mqtt_password;
  std::string mqtt_discovery_prefix = MQTT_DISCOVERY_PREFIX_DEFAULT;
  uint8_t volume = DRY_VOLUME_DEFAULT;
  uint16_t dim_timeout_min = DRY_DIM_TIMEOUT_DEFAULT_MIN;      // 0 = never
  uint16_t sleep_timeout_min = DRY_SLEEP_TIMEOUT_DEFAULT_MIN;  // 0 = never
  DryProfile profiles[DRY_PROFILE_COUNT];
};

// Load settings from NVS (falling back to compile-time defaults).
void settingsBegin();

// Thread-safe snapshot of the current settings.
DrySettings settingsGet();

// Persist all settings (including profiles) to NVS.
bool settingsSave(const DrySettings &settings);

// Persist only the profile table to NVS.
bool settingsSaveProfiles(const DryProfile profiles[DRY_PROFILE_COUNT]);

void settingsDefaultProfiles(DryProfile out[DRY_PROFILE_COUNT]);
bool profileTargetValid(float target_c);
bool profileDurationValid(uint16_t duration_min);
bool profileNameValid(const std::string &name);
std::string profileName(uint8_t index);
