#include "dryer.h"
#include "log.h"
#include "ota.h"
#include "sensors.h"
#include "settings.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

SemaphoreHandle_t s_mutex = nullptr;

struct RuntimeState {
  DryerMode mode = DryerMode::Idle;
  uint8_t profile_index = 0;
  float target_temp_c = 45.0f;
  uint16_t duration_min = 240;
  uint32_t remaining_ms = 0;
  uint32_t cooldown_ms = 0;
  bool heater_on = false;
  bool fan_on = false;
  bool sensor_found = false;
  bool sensor_ok = false;
  float temperature_c = 0.0f;
  float humidity_pct = 0.0f;
  uint32_t sensor_last_ok_ms = 0;
  std::string sensor_type;
  std::string error;
  std::string notice;
  uint32_t notice_set_ms = 0;
  DryerMode after_cooldown = DryerMode::Idle;
  uint32_t fan_off_at_ms = 0;
  uint32_t last_heater_switch_ms = 0;
  uint32_t last_tick_ms = 0;
  bool have_tick = false;
};

RuntimeState s_rt;

void lockRuntime() {
  if (s_mutex != nullptr) xSemaphoreTake(s_mutex, portMAX_DELAY);
}

void unlockRuntime() {
  if (s_mutex != nullptr) xSemaphoreGive(s_mutex);
}

void setNoticeLocked(RuntimeState &rt, const char *text) {
  rt.notice = text ? text : "";
  rt.notice_set_ms = millis();
}

void clearNoticeLocked(RuntimeState &rt) {
  rt.notice.clear();
  rt.notice_set_ms = 0;
}

void writeHeaterPin(bool on) {
#if HEATER_ACTIVE_HIGH
  digitalWrite(PIN_HEATER, on ? HIGH : LOW);
#else
  digitalWrite(PIN_HEATER, on ? LOW : HIGH);
#endif
}

void writeFanPin(bool on) {
#if FAN_ACTIVE_HIGH
  digitalWrite(PIN_FAN, on ? HIGH : LOW);
#else
  digitalWrite(PIN_FAN, on ? LOW : HIGH);
#endif
}

void setHeater(RuntimeState &rt, bool on, uint32_t now) {
  if (on && !rt.sensor_ok) on = false;
  if (on != rt.heater_on) {
    rt.heater_on = on;
    rt.last_heater_switch_ms = now;
  }
  writeHeaterPin(rt.heater_on);
}

void setFan(RuntimeState &rt, bool on) {
  rt.fan_on = on;
  writeFanPin(rt.fan_on);
}

void enterError(RuntimeState &rt, const char *message, uint32_t now) {
  const bool changed = rt.mode != DryerMode::Error || rt.error != message;
  rt.mode = DryerMode::Error;
  rt.error = message ? message : "Fehler";
  clearNoticeLocked(rt);
  rt.cooldown_ms = 0;
  rt.fan_off_at_ms = 0;
  setHeater(rt, false, now);
  setFan(rt, true);  // run fan for safety (cool down heater / enclosure)
  if (changed) logPrintf("FEHLER: %s", rt.error.c_str());
}

void enterCooldown(RuntimeState &rt, DryerMode after, uint32_t now) {
  rt.mode = DryerMode::Cooldown;
  rt.after_cooldown = after;
  rt.cooldown_ms = static_cast<uint32_t>(DRY_FAN_COOLDOWN_S) * 1000UL;
  rt.fan_off_at_ms = 0;
  setHeater(rt, false, now);
  setFan(rt, true);
  logPrintf("Kuehlphase gestartet (%us)", static_cast<unsigned>(DRY_FAN_COOLDOWN_S));
}

void controlTask(void *arg) {
  (void) arg;
  for (;;) {
    const uint32_t now = millis();
    sensorsPoll();
    const SensorSnapshot sen = sensorsSnapshot();
    const bool ota_update = otaUpdateInProgress();

    lockRuntime();
    RuntimeState &rt = s_rt;
    rt.sensor_found = sen.found;
    rt.sensor_ok = sen.ok;
    rt.temperature_c = sen.temp_c;
    rt.humidity_pct = sen.humidity_pct;
    rt.sensor_last_ok_ms = sen.last_ok_ms;
    rt.sensor_type = sen.type;

    const DryerMode modeBefore = rt.mode;
    uint32_t dt = 0;
    if (rt.have_tick) {
      dt = now - rt.last_tick_ms;
      if (dt > 5000) dt = 5000;
    }
    rt.have_tick = true;
    rt.last_tick_ms = now;

    const bool sensor_fresh = sen.ok && sen.last_ok_ms != 0 &&
                              (now - sen.last_ok_ms) <= DRY_SENSOR_TIMEOUT_MS;

    // ---- Safety checks first ----
    if ((rt.mode == DryerMode::Running || rt.mode == DryerMode::Paused) && !sensor_fresh) {
      enterError(rt, "Sensorfehler", now);
    }
    if ((rt.mode == DryerMode::Running || rt.mode == DryerMode::Paused ||
         rt.mode == DryerMode::Cooldown) &&
        sen.ok && sen.temp_c > DRY_HARD_MAX_TEMP_C) {
      enterError(rt, "Uebertemperatur", now);
    }
    if (ota_update && (rt.mode == DryerMode::Running || rt.mode == DryerMode::Paused)) {
      enterError(rt, "OTA-Update aktiv", now);
    }

    // ---- Timers ----
    if (rt.mode == DryerMode::Running) {
      if (dt > 0) {
        if (dt >= rt.remaining_ms) {
          rt.remaining_ms = 0;
          enterCooldown(rt, DryerMode::Done, now);
        } else {
          rt.remaining_ms -= dt;
        }
      }
    } else if (rt.mode == DryerMode::Cooldown) {
      if (dt > 0) {
        if (dt >= rt.cooldown_ms) {
          rt.cooldown_ms = 0;
          rt.mode = rt.after_cooldown;
          if (rt.mode == DryerMode::Done) {
            logPrintf("Kuehlphase beendet - Trocknung fertig");
          } else {
            logPrintf("Kuehlphase beendet");
          }
          setHeater(rt, false, now);
          setFan(rt, false);
        } else {
          rt.cooldown_ms -= dt;
        }
      }
    } else if (rt.mode == DryerMode::Paused) {
      if (rt.fan_on && rt.fan_off_at_ms != 0 && static_cast<int32_t>(now - rt.fan_off_at_ms) >= 0) {
        rt.fan_off_at_ms = 0;
        setFan(rt, false);
      }
    }

    // ---- State-specific outputs ----
    if (rt.mode == DryerMode::Running) {
      if (!rt.fan_on) setFan(rt, true);
      if (sensor_fresh) {
        if (rt.heater_on) {
          if (rt.temperature_c >= rt.target_temp_c + DRY_HYSTERESIS_HIGH_C) {
            setHeater(rt, false, now);
          }
        } else if (rt.temperature_c <= rt.target_temp_c - DRY_HYSTERESIS_LOW_C &&
                   now - rt.last_heater_switch_ms >= DRY_RELAY_MIN_SWITCH_MS) {
          setHeater(rt, true, now);
        }
      } else {
        setHeater(rt, false, now);
      }
    } else if (rt.mode == DryerMode::Paused) {
      setHeater(rt, false, now);
    } else if (rt.mode == DryerMode::Cooldown) {
      setHeater(rt, false, now);
      if (!rt.fan_on) setFan(rt, true);
    } else if (rt.mode == DryerMode::Error) {
      setHeater(rt, false, now);
      if (!rt.fan_on) setFan(rt, true);
    } else {
      // Idle / Done
      setHeater(rt, false, now);
      if (rt.fan_on) setFan(rt, false);
    }

    if (modeBefore != rt.mode) {
      logPrintf("Zustand: %s -> %s", dryerModeName(modeBefore), dryerModeName(rt.mode));
    }
    unlockRuntime();

    vTaskDelay(pdMS_TO_TICKS(DRY_CONTROL_TICK_MS));
  }
}

void refreshProfileLocked(RuntimeState &rt, uint8_t index) {
  const DrySettings cfg = settingsGet();
  const uint8_t idx = index < DRY_PROFILE_COUNT ? index : 0;
  rt.profile_index = idx;
  rt.target_temp_c = cfg.profiles[idx].target_c;
  rt.duration_min = cfg.profiles[idx].duration_min;
  if (rt.mode == DryerMode::Idle) {
    rt.remaining_ms = static_cast<uint32_t>(rt.duration_min) * 60000UL;
  }
}

}  // namespace

const char *dryerModeName(DryerMode mode) {
  switch (mode) {
    case DryerMode::Idle: return "idle";
    case DryerMode::Running: return "running";
    case DryerMode::Paused: return "paused";
    case DryerMode::Cooldown: return "cooldown";
    case DryerMode::Done: return "done";
    case DryerMode::Error: return "error";
    default: return "unknown";
  }
}

const char *dryerModeLabel(DryerMode mode) {
  switch (mode) {
    case DryerMode::Idle: return "READY";
    case DryerMode::Running: return "DRYING";
    case DryerMode::Paused: return "PAUSED";
    case DryerMode::Cooldown: return "COOLING";
    case DryerMode::Done: return "DONE";
    case DryerMode::Error: return "ERROR";
    default: return "?";
  }
}

void dryerBegin() {
  // Fail-safe: switch outputs off before anything else (active-high default).
  pinMode(PIN_HEATER, OUTPUT);
  pinMode(PIN_FAN, OUTPUT);
  digitalWrite(PIN_HEATER, HEATER_ACTIVE_HIGH ? LOW : HIGH);
  digitalWrite(PIN_FAN, FAN_ACTIVE_HIGH ? LOW : HIGH);

  if (s_mutex == nullptr) s_mutex = xSemaphoreCreateMutex();
  const DrySettings cfg = settingsGet();
  lockRuntime();
  s_rt = RuntimeState();
  s_rt.profile_index = 0;
  s_rt.target_temp_c = cfg.profiles[0].target_c;
  s_rt.duration_min = cfg.profiles[0].duration_min;
  s_rt.remaining_ms = static_cast<uint32_t>(s_rt.duration_min) * 60000UL;
  unlockRuntime();

  const BaseType_t ok = xTaskCreatePinnedToCore(controlTask, "dryctl", 6144, nullptr, 5, nullptr, 0);
  if (ok != pdPASS) {
    Serial.println("[dryer] control task could not be created");
  }
  Serial.printf("[dryer] heater=GPIO%d fan=GPIO%d max=%.0fC relay_min_switch=%ums\n",
                PIN_HEATER, PIN_FAN, DRY_HARD_MAX_TEMP_C,
                static_cast<unsigned>(DRY_RELAY_MIN_SWITCH_MS));
}

DryerStatus dryerSnapshot() {
  DryerStatus st;
  lockRuntime();
  RuntimeState &rt = s_rt;
  const uint32_t now = millis();
  if (!rt.notice.empty() && now - rt.notice_set_ms >= DRY_NOTICE_MS) {
    clearNoticeLocked(rt);
  }
  st.mode = rt.mode;
  st.profile_index = rt.profile_index;
  st.target_temp_c = rt.target_temp_c;
  st.duration_min = rt.duration_min;
  st.remaining_s = (rt.remaining_ms + 999UL) / 1000UL;
  const uint32_t total_ms = static_cast<uint32_t>(rt.duration_min) * 60000UL;
  st.elapsed_s = total_ms > rt.remaining_ms ? (total_ms - rt.remaining_ms) / 1000UL : 0;
  st.cooldown_s = (rt.cooldown_ms + 999UL) / 1000UL;
  if (st.mode == DryerMode::Done) {
    st.progress_pct = 100;
  } else if (total_ms > 0 && st.mode != DryerMode::Idle) {
    uint32_t done_ms = total_ms > rt.remaining_ms ? total_ms - rt.remaining_ms : total_ms;
    st.progress_pct = static_cast<uint32_t>(done_ms * 100ULL / total_ms);
  }
  st.heater_on = rt.heater_on;
  st.fan_on = rt.fan_on;
  st.sensor_found = rt.sensor_found;
  st.sensor_ok = rt.sensor_ok;
  st.temperature_c = rt.temperature_c;
  st.humidity_pct = rt.humidity_pct;
  st.sensor_last_ok_ms = rt.sensor_last_ok_ms;
  st.sensor_type = rt.sensor_type;
  st.error = rt.error;
  if (!rt.notice.empty()) {
    st.notice = rt.notice;
    st.notice_age_ms = now - rt.notice_set_ms;
  }
  unlockRuntime();
  return st;
}

bool dryerRequestStart(int profile_index) {
  const SensorSnapshot sen = sensorsSnapshot();
  const uint32_t now = millis();
  const bool sensor_fresh = sen.ok && sen.last_ok_ms != 0 &&
                            (now - sen.last_ok_ms) <= DRY_SENSOR_TIMEOUT_MS;
  constexpr const char *kStartRejected =
      "Start nicht moeglich: Sensor fehlt oder Trocknung laeuft bereits";
  if (!sensor_fresh) {
    Serial.println("[dryer] start rejected: no valid sensor");
    lockRuntime();
    setNoticeLocked(s_rt, kStartRejected);
    unlockRuntime();
    return false;
  }
  if (otaUpdateInProgress()) {
    lockRuntime();
    setNoticeLocked(s_rt, kStartRejected);
    unlockRuntime();
    return false;
  }

  const DrySettings cfg = settingsGet();
  lockRuntime();
  RuntimeState &rt = s_rt;
  if (rt.mode != DryerMode::Idle && rt.mode != DryerMode::Done) {
    setNoticeLocked(rt, kStartRejected);
    unlockRuntime();
    return false;
  }
  clearNoticeLocked(rt);
  int idx = profile_index >= 0 ? profile_index : static_cast<int>(rt.profile_index);
  if (idx < 0 || idx >= DRY_PROFILE_COUNT) idx = 0;
  rt.profile_index = static_cast<uint8_t>(idx);
  rt.target_temp_c = cfg.profiles[idx].target_c;
  rt.duration_min = cfg.profiles[idx].duration_min;
  rt.remaining_ms = static_cast<uint32_t>(rt.duration_min) * 60000UL;
  rt.cooldown_ms = 0;
  rt.fan_off_at_ms = 0;
  rt.error.clear();
  rt.mode = DryerMode::Running;
  rt.heater_on = false;
  rt.fan_on = true;
  rt.last_heater_switch_ms = now - DRY_RELAY_MIN_SWITCH_MS;
  writeHeaterPin(false);
  writeFanPin(true);
  const uint8_t started_idx = rt.profile_index;
  const float started_target = rt.target_temp_c;
  const uint16_t started_duration = rt.duration_min;
  unlockRuntime();
  const std::string started_name = profileName(started_idx);
  logPrintf("Trocknung gestartet: %s, %.0fC, %umin", started_name.c_str(),
            started_target, static_cast<unsigned>(started_duration));
  return true;
}

bool dryerRequestPause() {
  const uint32_t now = millis();
  lockRuntime();
  RuntimeState &rt = s_rt;
  if (rt.mode != DryerMode::Running) {
    setNoticeLocked(rt, "Pause nicht moeglich: Trocknung laeuft nicht");
    unlockRuntime();
    return false;
  }
  clearNoticeLocked(rt);
  rt.mode = DryerMode::Paused;
  rt.fan_off_at_ms = now + static_cast<uint32_t>(DRY_FAN_COOLDOWN_S) * 1000UL;
  setHeater(rt, false, now);
  unlockRuntime();
  logPrintf("Trocknung pausiert");
  return true;
}

bool dryerRequestResume() {
  lockRuntime();
  RuntimeState &rt = s_rt;
  if (rt.mode != DryerMode::Paused) {
    setNoticeLocked(rt, "Fortsetzen nicht moeglich: Trocknung ist nicht pausiert");
    unlockRuntime();
    return false;
  }
  clearNoticeLocked(rt);
  rt.mode = DryerMode::Running;
  rt.fan_off_at_ms = 0;
  if (!rt.fan_on) setFan(rt, true);
  unlockRuntime();
  logPrintf("Trocknung fortgesetzt");
  return true;
}

bool dryerRequestStop() {
  lockRuntime();
  RuntimeState &rt = s_rt;
  if (rt.mode != DryerMode::Running && rt.mode != DryerMode::Paused) {
    setNoticeLocked(rt, "Stopp nicht moeglich: Trocknung laeuft nicht");
    unlockRuntime();
    return false;
  }
  clearNoticeLocked(rt);
  logPrintf("Trocknung manuell gestoppt");
  enterCooldown(rt, DryerMode::Idle, millis());
  unlockRuntime();
  return true;
}

bool dryerRequestAck() {
  lockRuntime();
  RuntimeState &rt = s_rt;
  if (rt.mode != DryerMode::Done && rt.mode != DryerMode::Error) {
    setNoticeLocked(rt, "Nichts zu quittieren");
    unlockRuntime();
    return false;
  }
  clearNoticeLocked(rt);
  const DryerMode old = rt.mode;
  rt.mode = DryerMode::Idle;
  rt.error.clear();
  rt.cooldown_ms = 0;
  rt.fan_off_at_ms = 0;
  setHeater(rt, false, millis());
  setFan(rt, false);
  refreshProfileLocked(rt, rt.profile_index);
  unlockRuntime();
  logPrintf("%s quittiert", old == DryerMode::Error ? "Fehler" : "Fertig-Meldung");
  return true;
}

bool dryerRequestSelectProfile(uint8_t profile_index) {
  if (profile_index >= DRY_PROFILE_COUNT) {
    lockRuntime();
    setNoticeLocked(s_rt, "Profil kann jetzt nicht gewechselt werden");
    unlockRuntime();
    return false;
  }
  lockRuntime();
  RuntimeState &rt = s_rt;
  if (rt.mode != DryerMode::Idle && rt.mode != DryerMode::Done) {
    setNoticeLocked(rt, "Profil kann jetzt nicht gewechselt werden");
    unlockRuntime();
    return false;
  }
  clearNoticeLocked(rt);
  refreshProfileLocked(rt, profile_index);
  unlockRuntime();
  return true;
}

bool dryerRequestAdjustTarget(float delta_c) {
  lockRuntime();
  RuntimeState &rt = s_rt;
  if (rt.mode != DryerMode::Running && rt.mode != DryerMode::Paused) {
    setNoticeLocked(rt, "Zieltemperatur kann jetzt nicht geaendert werden");
    unlockRuntime();
    return false;
  }
  clearNoticeLocked(rt);
  float next = rt.target_temp_c + delta_c;
  next = std::max(DRY_MIN_TARGET_C, std::min(DRY_MAX_TARGET_C, next));
  const bool changed = next != rt.target_temp_c;
  rt.target_temp_c = next;
  unlockRuntime();
  if (changed) logPrintf("Zieltemperatur: %.0fC", next);
  return true;
}

bool dryerRequestSetTarget(float target_c) {
  if (!std::isfinite(target_c)) {
    lockRuntime();
    setNoticeLocked(s_rt, "Zieltemperatur kann jetzt nicht geaendert werden");
    unlockRuntime();
    return false;
  }
  lockRuntime();
  RuntimeState &rt = s_rt;
  if (rt.mode != DryerMode::Running && rt.mode != DryerMode::Paused) {
    setNoticeLocked(rt, "Zieltemperatur kann jetzt nicht geaendert werden");
    unlockRuntime();
    return false;
  }
  clearNoticeLocked(rt);
  const float next = std::max(DRY_MIN_TARGET_C, std::min(DRY_MAX_TARGET_C, target_c));
  const bool changed = next != rt.target_temp_c;
  rt.target_temp_c = next;
  unlockRuntime();
  if (changed) logPrintf("Zieltemperatur: %.0fC", next);
  return true;
}
