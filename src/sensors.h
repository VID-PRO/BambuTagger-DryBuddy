#pragma once

#include <stdint.h>
#include <string>

struct SensorSnapshot {
  bool found = false;
  bool ok = false;
  std::string type;
  float temp_c = 0.0f;
  float humidity_pct = 0.0f;
  uint32_t last_ok_ms = 0;
  uint32_t last_read_ms = 0;
};

// Initialise the shared I2C bus state (Grove Port A).
void sensorsBegin();

// Poll sensor detection / measurement; call from the control task regularly.
void sensorsPoll();

// Thread-safe snapshot for display, web UI and MQTT.
SensorSnapshot sensorsSnapshot();
