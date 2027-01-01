#pragma once

#include <stdint.h>
#include <string>

#include "config.h"

enum class DryerMode : uint8_t {
  Idle = 0,
  Running = 1,
  Paused = 2,
  Cooldown = 3,
  Done = 4,
  Error = 5,
};

struct DryerStatus {
  DryerMode mode = DryerMode::Idle;
  uint8_t profile_index = 0;
  float target_temp_c = 45.0f;
  uint16_t duration_min = 240;
  uint32_t remaining_s = 0;
  uint32_t elapsed_s = 0;
  uint32_t cooldown_s = 0;
  uint32_t progress_pct = 0;
  bool heater_on = false;
  bool fan_on = false;
  bool sensor_found = false;
  bool sensor_ok = false;
  float temperature_c = 0.0f;
  float humidity_pct = 0.0f;
  uint32_t sensor_last_ok_ms = 0;
  std::string sensor_type;
  std::string error;
  std::string notice;       // transient action/error message for the display
  uint32_t notice_age_ms = 0;
};

const char *dryerModeName(DryerMode mode);
const char *dryerModeLabel(DryerMode mode);

void dryerBegin();
DryerStatus dryerSnapshot();

// Commands are safe to call from web / MQTT / UI; the control task drives the
// physical heater and fan outputs. Return false when the state does not allow
// the command (e.g. start without a valid sensor or while already running).
bool dryerRequestStart(int profile_index = -1);
bool dryerRequestPause();
bool dryerRequestResume();
bool dryerRequestStop();
bool dryerRequestAck();
bool dryerRequestSelectProfile(uint8_t profile_index);
bool dryerRequestAdjustTarget(float delta_c);
bool dryerRequestSetTarget(float target_c);
