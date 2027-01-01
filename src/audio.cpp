#include "audio.h"
#include "config.h"
#include "settings.h"

#include <Arduino.h>
#include <M5Unified.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace {

enum SoundRequest : uint8_t {
  SND_NONE = 0,
  SND_KEY,
  SND_DONE,
  SND_ERROR,
  SND_TEST,
};

TaskHandle_t s_task = nullptr;
volatile uint8_t s_request = SND_NONE;
uint8_t s_volume = DRY_VOLUME_DEFAULT;

void delayMs(uint32_t ms) {
  vTaskDelay(pdMS_TO_TICKS(ms));
}

void note(float freq, uint32_t ms, uint32_t gap_ms) {
  M5.Speaker.tone(freq, ms);
  delayMs(ms + gap_ms);
}

void playSequence(uint8_t req) {
  const uint8_t vol = s_volume > DRY_VOLUME_MAX ? DRY_VOLUME_MAX : s_volume;
  if (vol == 0) return;
  M5.Speaker.setVolume(static_cast<uint8_t>((static_cast<uint16_t>(vol) * 255U) / 100U));

  switch (req) {
    case SND_KEY:
      note(880.0f, 35, 0);
      break;
    case SND_DONE:
      note(880.0f, 120, 40);
      note(1174.7f, 120, 40);
      note(1568.0f, 220, 0);
      break;
    case SND_ERROR:
      note(440.0f, 180, 80);
      note(440.0f, 180, 80);
      note(330.0f, 320, 0);
      break;
    case SND_TEST:
      note(660.0f, 100, 60);
      note(990.0f, 140, 0);
      break;
    default:
      break;
  }
}

void audioTask(void *arg) {
  (void) arg;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    const uint8_t req = s_request;
    s_request = SND_NONE;
    if (req != SND_NONE) playSequence(req);
  }
}

void requestSound(uint8_t req) {
  s_request = req;
  if (s_task != nullptr) xTaskNotifyGive(s_task);
}

}  // namespace

void audioBegin() {
  const DrySettings cfg = settingsGet();
  s_volume = cfg.volume;
  M5.Speaker.setVolume(static_cast<uint8_t>((static_cast<uint16_t>(s_volume) * 255U) / 100U));
  const BaseType_t ok = xTaskCreatePinnedToCore(audioTask, "audio", 3072, nullptr, 2, &s_task, 0);
  if (ok != pdPASS) {
    s_task = nullptr;
    Serial.println("[audio] could not create audio task");
  }
}

void audioSetVolume(uint8_t volume) {
  s_volume = volume > DRY_VOLUME_MAX ? DRY_VOLUME_MAX : volume;
}

void audioPlayKey() { requestSound(SND_KEY); }
void audioPlayDone() { requestSound(SND_DONE); }
void audioPlayError() { requestSound(SND_ERROR); }
void audioPlayTest() { requestSound(SND_TEST); }
