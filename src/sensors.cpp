#include "sensors.h"
#include "config.h"

#include <Arduino.h>
#include <M5Unified.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

SemaphoreHandle_t s_mutex = nullptr;
SensorSnapshot s_state;

enum class SensorKind : uint8_t { None, SHT3x, SHT4x, SHT2x, AHT20, BME280 };

struct Bme280Calib {
  uint16_t dig_T1 = 0;
  int16_t dig_T2 = 0;
  int16_t dig_T3 = 0;
  uint8_t dig_H1 = 0;
  uint16_t dig_H2 = 0;
  uint8_t dig_H3 = 0;
  int16_t dig_H4 = 0;
  int16_t dig_H5 = 0;
  int8_t dig_H6 = 0;
};

struct SensorDriver {
  SensorKind kind = SensorKind::None;
  uint8_t addr = 0;
  SensorDriver() = default;
  SensorDriver(SensorKind k, uint8_t a) : kind(k), addr(a) {}
};

SensorDriver s_driver;
Bme280Calib s_bmeCalib;
int32_t s_bmeTFine = 0;
uint32_t s_next_detect_ms = 0;
uint32_t s_next_read_ms = 0;
uint32_t s_last_missing_log_ms = 0;
uint8_t s_read_failures = 0;
bool s_logged_detected = false;
bool s_logged_failed = false;

void lockState() {
  if (s_mutex != nullptr) xSemaphoreTake(s_mutex, portMAX_DELAY);
}

void unlockState() {
  if (s_mutex != nullptr) xSemaphoreGive(s_mutex);
}

// ---------------------------------------------------------------------------
// I2C helpers on the M5Unified internal/Grove-A bus (GPIO21/22, I2C_NUM_0)
// ---------------------------------------------------------------------------
bool i2cWrite(uint8_t addr, const uint8_t *data, size_t len) {
  if (!M5.In_I2C.start(addr, false, SENSOR_I2C_HZ)) return false;
  const bool ok = M5.In_I2C.write(data, len);
  const bool stopped = M5.In_I2C.stop();
  return ok && stopped;
}

bool i2cWrite2(uint8_t addr, uint8_t a, uint8_t b) {
  const uint8_t data[2] = {a, b};
  return i2cWrite(addr, data, 2);
}

bool i2cRead(uint8_t addr, uint8_t *buf, size_t len) {
  if (!M5.In_I2C.start(addr, true, SENSOR_I2C_HZ)) return false;
  const bool ok = M5.In_I2C.read(buf, len, false);
  const bool stopped = M5.In_I2C.stop();
  return ok && stopped;
}

bool i2cReadReg(uint8_t addr, uint8_t reg, uint8_t *buf, size_t len) {
  return M5.In_I2C.readRegister(addr, reg, buf, len, SENSOR_I2C_HZ);
}

bool i2cPresent(uint8_t addr) {
  return M5.In_I2C.scanID(addr, SENSOR_I2C_HZ);
}

uint8_t sensirionCrc(const uint8_t *data, size_t len) {
  uint8_t crc = 0xFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++) {
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x31)
                         : static_cast<uint8_t>(crc << 1);
    }
  }
  return crc;
}

bool crcOk(const uint8_t *data, size_t len) {
  return sensirionCrc(data, len) == data[len];
}

// ---------------------------------------------------------------------------
// Supported sensors
// ---------------------------------------------------------------------------
bool readSht3x(uint8_t addr, float &temp, float &hum) {
  const uint8_t cmd[2] = {0x24, 0x00};  // single shot, high repeatability, no clock stretching
  if (!i2cWrite(addr, cmd, 2)) return false;
  delay(20);
  uint8_t d[6];
  if (!i2cRead(addr, d, 6) || !crcOk(d, 2) || !crcOk(d + 3, 2)) return false;
  const uint16_t raw_t = static_cast<uint16_t>((d[0] << 8) | d[1]);
  const uint16_t raw_h = static_cast<uint16_t>((d[3] << 8) | d[4]);
  const float t = -45.0f + 175.0f * static_cast<float>(raw_t) / 65535.0f;
  const float h = 100.0f * static_cast<float>(raw_h) / 65535.0f;
  if (!(t > -50.0f && t < 130.0f && h >= 0.0f && h <= 100.0f)) return false;
  temp = t;
  hum = h;
  return true;
}

bool trySht3x(uint8_t addr, float &temp, float &hum) {
  // Soft reset first so an earlier periodic-mode configuration cannot interfere.
  i2cWrite2(addr, 0x30, 0xA2);
  delay(3);
  return readSht3x(addr, temp, hum);
}

bool readSht4x(uint8_t addr, float &temp, float &hum) {
  const uint8_t cmd = 0xFD;  // measure high precision
  if (!i2cWrite(addr, &cmd, 1)) return false;
  delay(12);
  uint8_t d[6];
  if (!i2cRead(addr, d, 6) || !crcOk(d, 2) || !crcOk(d + 3, 2)) return false;
  const uint16_t raw_t = static_cast<uint16_t>((d[0] << 8) | d[1]);
  const uint16_t raw_h = static_cast<uint16_t>((d[3] << 8) | d[4]);
  const float t = -45.0f + 175.0f * static_cast<float>(raw_t) / 65535.0f;
  float h = -6.0f + 125.0f * static_cast<float>(raw_h) / 65535.0f;
  if (!(t > -50.0f && t < 130.0f && h >= -6.0f && h <= 120.0f)) return false;
  h = std::max(0.0f, std::min(100.0f, h));
  temp = t;
  hum = h;
  return true;
}

bool readSht2x(uint8_t addr, float &temp, float &hum) {
  uint8_t cmd = 0xF3;  // no-hold master, temperature
  if (!i2cWrite(addr, &cmd, 1)) return false;
  delay(70);
  uint8_t dt[3];
  if (!i2cRead(addr, dt, 3) || !crcOk(dt, 2)) return false;
  cmd = 0xF5;  // no-hold master, humidity
  if (!i2cWrite(addr, &cmd, 1)) return false;
  delay(70);
  uint8_t dh[3];
  if (!i2cRead(addr, dh, 3) || !crcOk(dh, 2)) return false;
  const uint16_t raw_t = static_cast<uint16_t>(((dt[0] << 8) | dt[1]) & 0xFFFC);
  const uint16_t raw_h = static_cast<uint16_t>(((dh[0] << 8) | dh[1]) & 0xFFFC);
  const float t = -46.85f + 175.72f * static_cast<float>(raw_t) / 65536.0f;
  float h = -6.0f + 125.0f * static_cast<float>(raw_h) / 65536.0f;
  if (!(t > -50.0f && t < 130.0f && h >= -10.0f && h <= 110.0f)) return false;
  h = std::max(0.0f, std::min(100.0f, h));
  temp = t;
  hum = h;
  return true;
}

bool readAht20(uint8_t addr, float &temp, float &hum, bool init) {
  if (init) {
    const uint8_t init_cmd[3] = {0xBE, 0x08, 0x00};
    if (!i2cWrite(addr, init_cmd, 3)) return false;
    delay(10);
  }
  const uint8_t meas_cmd[3] = {0xAC, 0x33, 0x00};
  if (!i2cWrite(addr, meas_cmd, 3)) return false;
  delay(85);
  uint8_t d[6];
  if (!i2cRead(addr, d, 6)) return false;
  if (d[0] & 0x80) return false;  // still busy
  const uint32_t raw_h = (static_cast<uint32_t>(d[1]) << 12) |
                         (static_cast<uint32_t>(d[2]) << 4) |
                         (static_cast<uint32_t>(d[3]) >> 4);
  const uint32_t raw_t = ((static_cast<uint32_t>(d[3]) & 0x0F) << 16) |
                         (static_cast<uint32_t>(d[4]) << 8) | d[5];
  const float t = 200.0f * static_cast<float>(raw_t) / 1048576.0f - 50.0f;
  const float h = 100.0f * static_cast<float>(raw_h) / 1048576.0f;
  if (!(t > -45.0f && t < 90.0f && h >= 0.0f && h <= 100.0f)) return false;
  temp = t;
  hum = h;
  return true;
}

bool initBme280(uint8_t addr, Bme280Calib &cal) {
  uint8_t id = 0;
  if (!i2cReadReg(addr, 0xD0, &id, 1) || id != 0x60) return false;  // BME280 chip ID

  // Soft reset so a previous configuration (e.g. normal mode) cannot interfere.
  if (!i2cWrite2(addr, 0xE0, 0xB6)) return false;
  delay(10);
  uint8_t status = 0;
  bool calibReady = false;
  for (int i = 0; i < 10; i++) {
    if (!i2cReadReg(addr, 0xF3, &status, 1)) return false;
    if ((status & 0x01) == 0) {
      calibReady = true;
      break;
    }
    delay(10);
  }
  if (!calibReady) return false;

  uint8_t c1[26];
  uint8_t c2[7];
  if (!i2cReadReg(addr, 0x88, c1, sizeof(c1)) ||
      !i2cReadReg(addr, 0xE1, c2, sizeof(c2))) return false;

  auto u16le = [](const uint8_t *p) -> uint16_t {
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
  };
  auto s16le = [&](const uint8_t *p) -> int16_t {
    return static_cast<int16_t>(u16le(p));
  };
  cal.dig_T1 = u16le(c1 + 0);
  cal.dig_T2 = s16le(c1 + 2);
  cal.dig_T3 = s16le(c1 + 4);
  cal.dig_H1 = c1[25];
  cal.dig_H2 = u16le(c2 + 0);
  cal.dig_H3 = c2[2];
  cal.dig_H4 = static_cast<int16_t>(
      (static_cast<int16_t>(static_cast<int8_t>(c2[3])) << 4) | (c2[4] & 0x0F));
  cal.dig_H5 = static_cast<int16_t>(
      (static_cast<int16_t>(static_cast<int8_t>(c2[5])) << 4) | (c2[4] >> 4));
  cal.dig_H6 = static_cast<int8_t>(c2[6]);

  // Humidity oversampling x1 must be set before ctrl_meas (datasheet 5.4.3).
  // The sensor stays asleep; readBme280 starts a forced measurement each poll.
  return i2cWrite2(addr, 0xF2, 0x01) && i2cWrite2(addr, 0xF5, 0x00) &&
         i2cWrite2(addr, 0xF4, 0x00);
}

bool readBme280(uint8_t addr, float &temp, float &hum) {
  // Forced mode: osrs_t x1, osrs_p x1, forced; ctrl_hum is written first.
  if (!i2cWrite2(addr, 0xF2, 0x01)) return false;
  if (!i2cWrite2(addr, 0xF4, 0x25)) return false;
  uint8_t status = 0;
  bool done = false;
  for (int i = 0; i < 20; i++) {
    delay(3);
    if (!i2cReadReg(addr, 0xF3, &status, 1)) return false;
    if ((status & 0x08) == 0) {
      done = true;
      break;
    }
  }
  if (!done) return false;

  uint8_t d[8];
  if (!i2cReadReg(addr, 0xF7, d, sizeof(d))) return false;
  const int32_t adc_T = (static_cast<int32_t>(d[3]) << 12) |
                        (static_cast<int32_t>(d[4]) << 4) | (d[5] >> 4);
  const int32_t adc_H = (static_cast<int32_t>(d[6]) << 8) | d[7];

  // Bosch BME280 compensation, temperature + humidity (datasheet 4.2.3).
  const int32_t T1 = static_cast<int32_t>(s_bmeCalib.dig_T1);
  int32_t var1 = (((adc_T >> 3) - (T1 << 1)) * static_cast<int32_t>(s_bmeCalib.dig_T2)) >> 11;
  int32_t var2 = ((((adc_T >> 4) - T1) * ((adc_T >> 4) - T1)) >> 12) *
                 static_cast<int32_t>(s_bmeCalib.dig_T3) >> 14;
  s_bmeTFine = var1 + var2;
  const int32_t t_fixed = (s_bmeTFine * 5 + 128) >> 8;
  const float t = static_cast<float>(t_fixed) / 100.0f;

  const int32_t H4 = static_cast<int32_t>(s_bmeCalib.dig_H4);
  const int32_t H5 = static_cast<int32_t>(s_bmeCalib.dig_H5);
  var1 = s_bmeTFine - 76800;
  var2 = adc_H * 16384;
  int32_t var3 = H4 * 1048576;
  int32_t var4 = H5 * var1;
  int32_t var5 = (((var2 - var3) - var4) + 16384) / 32768;
  var2 = (var1 * static_cast<int32_t>(s_bmeCalib.dig_H6)) / 1024;
  var3 = (var1 * static_cast<int32_t>(s_bmeCalib.dig_H3)) / 2048;
  var4 = ((var2 * (var3 + 32768)) / 1024) + 2097152;
  var2 = ((var4 * static_cast<int32_t>(s_bmeCalib.dig_H2)) + 8192) / 16384;
  var3 = var5 * var2;
  var4 = ((var3 / 32768) * (var3 / 32768)) / 128;
  var5 = var3 - ((var4 * static_cast<int32_t>(s_bmeCalib.dig_H1)) / 16);
  var5 = std::max(0, std::min(var5, 419430400));
  const float h = static_cast<float>(var5 / 4096) / 1024.0f;

  if (!std::isfinite(t) || !std::isfinite(h) ||
      !(t > -45.0f && t < 90.0f && h >= 0.0f && h <= 100.0f)) return false;
  temp = t;
  hum = h;
  return true;
}

SensorDriver detectSensor() {
  float t = 0.0f, h = 0.0f;
  const uint8_t sht_addrs[] = {0x44, 0x45};
  for (uint8_t addr : sht_addrs) {
    if (!i2cPresent(addr)) continue;
    // SHT3x/SHT35 first, then SHT4x/SHT41/SHT45. Both families use 0x44/0x45.
    if (trySht3x(addr, t, h)) return {SensorKind::SHT3x, addr};
    if (readSht4x(addr, t, h)) return {SensorKind::SHT4x, addr};
  }
  if (i2cPresent(0x40) && readSht2x(0x40, t, h)) return {SensorKind::SHT2x, 0x40};
  if (i2cPresent(0x38) && readAht20(0x38, t, h, true)) return {SensorKind::AHT20, 0x38};
  const uint8_t bme_addrs[] = {0x76, 0x77};
  for (uint8_t addr : bme_addrs) {
    if (!i2cPresent(addr)) continue;
    if (initBme280(addr, s_bmeCalib) && readBme280(addr, t, h)) {
      return {SensorKind::BME280, addr};
    }
  }
  return {};
}

bool readSensor(const SensorDriver &drv, float &temp, float &hum) {
  switch (drv.kind) {
    case SensorKind::SHT3x: return readSht3x(drv.addr, temp, hum);
    case SensorKind::SHT4x: return readSht4x(drv.addr, temp, hum);
    case SensorKind::SHT2x: return readSht2x(drv.addr, temp, hum);
    case SensorKind::AHT20: return readAht20(drv.addr, temp, hum, false);
    case SensorKind::BME280: return readBme280(drv.addr, temp, hum);
    default: return false;
  }
}

const char *sensorTypeName(const SensorDriver &drv) {
  switch (drv.kind) {
    case SensorKind::SHT3x: return "SHT31/SHT35";
    case SensorKind::SHT4x: return "SHT40/SHT41/SHT45";
    case SensorKind::SHT2x: return "SHT21/Si7021";
    case SensorKind::AHT20: return "AHT20/AHT21";
    case SensorKind::BME280: return "BME280";
    default: return "kein Sensor";
  }
}

}  // namespace

void sensorsBegin() {
  if (s_mutex == nullptr) s_mutex = xSemaphoreCreateMutex();
  lockState();
  s_state = SensorSnapshot();
  unlockState();
  s_driver = {};
  s_next_detect_ms = 0;
  s_next_read_ms = 0;
  s_last_missing_log_ms = 0;
  s_read_failures = 0;
  s_logged_detected = false;
  s_logged_failed = false;
  Serial.printf("[sensors] I2C SDA=GPIO%d SCL=GPIO%d at %d Hz\n",
                PIN_SENSOR_SDA, PIN_SENSOR_SCL, SENSOR_I2C_HZ);
}

void sensorsPoll() {
  const uint32_t now = millis();

  if (s_driver.kind == SensorKind::None) {
    if (now >= s_next_detect_ms) {
      s_next_detect_ms = now + DRY_SENSOR_POLL_MS * 5;
      float t = 0.0f, h = 0.0f;
      SensorDriver found = detectSensor();
      if (found.kind != SensorKind::None) {
        s_driver = found;
        const bool sample_ok = readSensor(s_driver, t, h);
        lockState();
        s_state.found = true;
        s_state.ok = sample_ok;
        s_state.type = sensorTypeName(s_driver);
        if (sample_ok) {
          s_state.temp_c = t;
          s_state.humidity_pct = h;
          s_state.last_ok_ms = now;
          s_state.last_read_ms = now;
        }
        unlockState();
        s_next_read_ms = now + DRY_SENSOR_POLL_MS;
        s_read_failures = 0;
        s_logged_detected = true;
        s_logged_failed = false;
        Serial.printf("[sensors] detected %s @ 0x%02X\n", sensorTypeName(s_driver), s_driver.addr);
      } else {
        lockState();
        s_state.found = false;
        s_state.ok = false;
        s_state.type.clear();
        unlockState();
        if (s_last_missing_log_ms == 0 || now - s_last_missing_log_ms >= 30000) {
          s_last_missing_log_ms = now;
          Serial.println("[sensors] no supported I2C sensor found (SHT3x/4x, SHT21/Si7021, AHT20/21, BME280)");
        }
      }
    }
    return;
  }

  if (now < s_next_read_ms) return;
  s_next_read_ms = now + DRY_SENSOR_POLL_MS;

  float t = 0.0f, h = 0.0f;
  const bool ok = readSensor(s_driver, t, h);
  if (ok) {
    lockState();
    s_state.found = true;
    s_state.ok = true;
    s_state.type = sensorTypeName(s_driver);
    s_state.temp_c = t;
    s_state.humidity_pct = h;
    s_state.last_ok_ms = now;
    s_state.last_read_ms = now;
    unlockState();
    if (s_logged_failed) {
      s_logged_failed = false;
      Serial.println("[sensors] reading recovered");
    }
    s_read_failures = 0;
  } else {
    lockState();
    s_state.found = true;
    s_state.ok = false;
    s_state.last_read_ms = now;
    unlockState();
    if (!s_logged_failed || (s_read_failures % 12) == 0) {
      Serial.printf("[sensors] read failed (%s @ 0x%02X)\n", sensorTypeName(s_driver), s_driver.addr);
    }
    s_logged_failed = true;
    s_read_failures++;
    if (s_read_failures >= 3) {
      // Re-detect on the next poll in case the sensor was replaced / reconnected.
      s_driver = {};
      s_next_detect_ms = now + DRY_SENSOR_POLL_MS;
    }
  }
}

SensorSnapshot sensorsSnapshot() {
  SensorSnapshot out;
  lockState();
  out = s_state;
  unlockState();
  return out;
}
