#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <M5Unified.h>
#include <WiFi.h>

#include "audio.h"
#include "config.h"
#include "dryer.h"
#include "log.h"
#include "mqtt_bridge.h"
#include "ota.h"
#include "sensors.h"
#include "settings.h"
#include "ui.h"
#include "web_server.h"
#include "wifi_portal.h"

namespace {
bool s_ota_started = false;

void heaterPinOff() {
#if HEATER_ACTIVE_HIGH
  digitalWrite(PIN_HEATER, LOW);
#else
  digitalWrite(PIN_HEATER, HIGH);
#endif
}

void fanPinOff() {
#if FAN_ACTIVE_HIGH
  digitalWrite(PIN_FAN, LOW);
#else
  digitalWrite(PIN_FAN, HIGH);
#endif
}
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(100);
  logBegin();

  // Fail-safe: force heater relay/SSR and fan off before any other init.
  pinMode(PIN_HEATER, OUTPUT);
  pinMode(PIN_FAN, OUTPUT);
  heaterPinOff();
  fanPinOff();

  settingsBegin();
  logPrintf("=== BambuTagger DryBuddy %s ===", DRYBUDDY_VERSION);

  auto cfg = M5.config();
  cfg.internal_imu = false;
  cfg.internal_rtc = false;
  cfg.internal_mic = false;
  cfg.output_power = true;
  cfg.clear_display = true;
  M5.begin(cfg);
  M5.Display.setRotation(0);
  M5.Display.setBrightness(120);

  sensorsBegin();
  dryerBegin();
  audioBegin();
  mqttBridgeBegin();
  wifiPortalBegin();
  webBegin();
  otaBegin();
  uiBegin();

  const DrySettings s = settingsGet();
  logPrintf("WiFi: %s, MQTT: %s:%u, volume: %u",
            s.wifi_ssid.empty() ? "(setup AP)" : s.wifi_ssid.c_str(),
            s.mqtt_host.empty() ? "(disabled)" : s.mqtt_host.c_str(),
            static_cast<unsigned>(s.mqtt_port), static_cast<unsigned>(s.volume));
  logPrintf("Bereit. Heap: %u Bytes", static_cast<unsigned>(ESP.getFreeHeap()));
}

void loop() {
  M5.update();
  uiLoop();
  wifiPortalLoop();
  webLoop();

  if (!s_ota_started && WiFi.status() == WL_CONNECTED) {
    if (MDNS.begin(DRYBUDDY_HOSTNAME)) {
      MDNS.addService("http", "tcp", 80);
      Serial.printf("[mdns] %s.local ready\n", DRYBUDDY_HOSTNAME);
    }
    ArduinoOTA.setHostname(DRYBUDDY_HOSTNAME);
    ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.onStart([]() {
      Serial.println("[ota] ArduinoOTA update starting");
      logPrintf("ArduinoOTA Update gestartet");
      otaArduinoBegin();
    });
    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
      otaArduinoProgress(progress, total);
    });
    ArduinoOTA.onEnd([]() {
      Serial.println("[ota] ArduinoOTA update finished");
      logPrintf("ArduinoOTA Update beendet");
      otaArduinoEnd();
    });
    ArduinoOTA.onError([](ota_error_t error) {
      Serial.printf("[ota] ArduinoOTA error %u\n", static_cast<unsigned>(error));
      otaArduinoEnd();
    });
    ArduinoOTA.begin();
    s_ota_started = true;
    Serial.printf("[wifi] connected, IP=%s, OTA ready\n", WiFi.localIP().toString().c_str());
    logPrintf("WLAN verbunden: %s", WiFi.localIP().toString().c_str());
  }

  if (s_ota_started) ArduinoOTA.handle();
  delay(5);
}
