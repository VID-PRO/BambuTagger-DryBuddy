#include "log.h"
#include "config.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cstdarg>
#include <cstdio>

namespace {

SemaphoreHandle_t s_mutex = nullptr;
std::string s_lines[DRYBUDDY_LOG_LINES];
uint8_t s_head = 0;
uint8_t s_count = 0;

}  // namespace

void logBegin() {
  if (s_mutex == nullptr) s_mutex = xSemaphoreCreateMutex();
}

void logPrintf(const char *fmt, ...) {
  char msg[192];
  va_list args;
  va_start(args, fmt);
  vsnprintf(msg, sizeof(msg), fmt, args);
  va_end(args);

  char line[224];
  snprintf(line, sizeof(line), "[%lu] %s", static_cast<unsigned long>(millis()), msg);
  Serial.println(line);

  if (s_mutex != nullptr) xSemaphoreTake(s_mutex, portMAX_DELAY);
  s_lines[s_head] = line;
  s_head = static_cast<uint8_t>((s_head + 1) % DRYBUDDY_LOG_LINES);
  if (s_count < DRYBUDDY_LOG_LINES) s_count++;
  if (s_mutex != nullptr) xSemaphoreGive(s_mutex);
}

std::vector<std::string> logSnapshot() {
  std::vector<std::string> out;
  if (s_mutex != nullptr) xSemaphoreTake(s_mutex, portMAX_DELAY);
  out.reserve(s_count);
  const uint8_t start = (s_count == DRYBUDDY_LOG_LINES) ? s_head : 0;
  for (uint8_t i = 0; i < s_count; i++) {
    out.push_back(s_lines[(start + i) % DRYBUDDY_LOG_LINES]);
  }
  if (s_mutex != nullptr) xSemaphoreGive(s_mutex);
  return out;
}
