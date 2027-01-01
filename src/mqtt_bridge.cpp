#include "mqtt_bridge.h"
#include "config.h"
#include "dryer.h"
#include "log.h"
#include "sensors.h"
#include "settings.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

SemaphoreHandle_t s_mutex = nullptr;
MqttBridgeState s_state;

void lockState() {
  if (s_mutex != nullptr) xSemaphoreTake(s_mutex, portMAX_DELAY);
}

void unlockState() {
  if (s_mutex != nullptr) xSemaphoreGive(s_mutex);
}

void setStatus(bool connected, const char *status) {
  lockState();
  s_state.connected = connected;
  s_state.status = status ? status : "";
  unlockState();
}

std::string macSuffix() {
  const uint32_t low = static_cast<uint32_t>(ESP.getEfuseMac() & 0xFFFFFFULL);
  char buf[16];
  snprintf(buf, sizeof(buf), "%06lx", static_cast<unsigned long>(low));
  return std::string(buf);
}

std::string trimCopy(const char *s) {
  std::string out = s ? s : "";
  size_t a = 0, b = out.size();
  while (a < b && std::isspace(static_cast<unsigned char>(out[a]))) a++;
  while (b > a && std::isspace(static_cast<unsigned char>(out[b - 1]))) b--;
  out = out.substr(a, b - a);
  for (char &c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

void fillDevice(JsonObject dev, const std::string &device_id, const std::string &short_id) {
  JsonArray ids = dev.createNestedArray("identifiers");
  ids.add(device_id);
  dev["name"] = "DryBuddy " + short_id;
  dev["manufacturer"] = "BambuTagger";
  dev["model"] = "M5Stack Basic";
  dev["sw_version"] = DRYBUDDY_VERSION;
}

bool publishSensorConfig(PubSubClient &mqtt, const std::string &discovery_prefix,
                         const std::string &device_id, const std::string &short_id,
                         const std::string &key, const char *label, const char *device_class,
                         const char *unit, const std::string &state_topic,
                         const std::string &availability_topic) {
  StaticJsonDocument<900> doc;
  doc["name"] = label;
  doc["unique_id"] = device_id + "_" + key;
  doc["default_entity_id"] = "sensor." + device_id + "_" + key;
  doc["state_topic"] = state_topic;
  if (unit && unit[0]) doc["unit_of_measurement"] = unit;
  if (device_class && device_class[0]) doc["device_class"] = device_class;
  if (device_class && device_class[0]) doc["state_class"] = "measurement";
  doc["availability_topic"] = availability_topic;
  doc["payload_available"] = "online";
  doc["payload_not_available"] = "offline";
  fillDevice(doc.createNestedObject("device"), device_id, short_id);

  char payload[900];
  const size_t n = serializeJson(doc, payload, sizeof(payload));
  if (n == 0 || n >= sizeof(payload)) return false;
  const std::string topic = discovery_prefix + "/sensor/" + device_id + "/" + key + "/config";
  return mqtt.publish(topic.c_str(), payload, true);
}

bool publishBinaryConfig(PubSubClient &mqtt, const std::string &discovery_prefix,
                         const std::string &device_id, const std::string &short_id,
                         const std::string &key, const char *label, const char *device_class,
                         const std::string &state_topic, const std::string &availability_topic) {
  StaticJsonDocument<900> doc;
  doc["name"] = label;
  doc["unique_id"] = device_id + "_" + key;
  doc["default_entity_id"] = "binary_sensor." + device_id + "_" + key;
  doc["state_topic"] = state_topic;
  if (device_class && device_class[0]) doc["device_class"] = device_class;
  doc["payload_on"] = "ON";
  doc["payload_off"] = "OFF";
  doc["availability_topic"] = availability_topic;
  doc["payload_available"] = "online";
  doc["payload_not_available"] = "offline";
  fillDevice(doc.createNestedObject("device"), device_id, short_id);

  char payload[900];
  const size_t n = serializeJson(doc, payload, sizeof(payload));
  if (n == 0 || n >= sizeof(payload)) return false;
  const std::string topic =
      discovery_prefix + "/binary_sensor/" + device_id + "/" + key + "/config";
  return mqtt.publish(topic.c_str(), payload, true);
}

void handleCommand(const std::string &payload) {
  const std::string cmd = trimCopy(payload.c_str());
  if (cmd.empty()) return;
  logPrintf("[mqtt] command: %s", cmd.c_str());
  if (cmd == "pause") {
    dryerRequestPause();
  } else if (cmd == "resume") {
    dryerRequestResume();
  } else if (cmd == "stop") {
    dryerRequestStop();
  } else if (cmd == "ack") {
    dryerRequestAck();
  } else if (cmd == "start") {
    dryerRequestStart();
  } else if (cmd.rfind("start ", 0) == 0) {
    const int idx = atoi(cmd.c_str() + 6);
    dryerRequestStart(idx);
  } else if (cmd.rfind("profile ", 0) == 0) {
    const int idx = atoi(cmd.c_str() + 8);
    if (idx >= 0 && idx < DRY_PROFILE_COUNT) dryerRequestSelectProfile(static_cast<uint8_t>(idx));
  } else if (cmd.rfind("temp ", 0) == 0) {
    const float target = static_cast<float>(atof(cmd.c_str() + 5));
    dryerRequestSetTarget(target);
  }
}

void mqttCallback(char *topic, uint8_t *payload, unsigned int length) {
  (void) topic;
  std::string msg;
  msg.assign(reinterpret_cast<const char *>(payload), length);
  handleCommand(msg);
}

void mqttTask(void *arg) {
  (void) arg;
  const DrySettings cfg = settingsGet();
  const std::string short_id = macSuffix();
  const std::string device_id = "drybuddy_" + short_id;
  const std::string base = "drybuddy/" + short_id;
  const std::string avail_topic = base + "/availability";
  const std::string cmd_topic = base + "/command";
  const bool configured = !cfg.mqtt_host.empty();

  lockState();
  s_state.configured = configured;
  s_state.device_id = device_id;
  s_state.base_topic = base;
  s_state.connected = false;
  s_state.status = configured ? "waiting for WiFi" : "disabled";
  unlockState();

  if (!configured) {
    Serial.println("[mqtt] disabled (no broker configured)");
    vTaskDelete(nullptr);
    return;
  }

  WiFiClient net;
  PubSubClient mqtt(net);
  mqtt.setServer(cfg.mqtt_host.c_str(), cfg.mqtt_port);
  mqtt.setBufferSize(1536);
  mqtt.setKeepAlive(30);
  mqtt.setCallback(mqttCallback);
  const std::string client_id = device_id + "-" + short_id;

  const std::string temp_topic = base + "/temperature";
  const std::string hum_topic = base + "/humidity";
  const std::string target_topic = base + "/target_temperature";
  const std::string remaining_topic = base + "/remaining_s";
  const std::string mode_topic = base + "/mode";
  const std::string profile_topic = base + "/profile";
  const std::string heater_topic = base + "/heater";
  const std::string fan_topic = base + "/fan";
  const std::string error_topic = base + "/error";

  uint32_t last_connect_try = 0;
  uint32_t last_publish = 0;
  bool discovery_published = false;
  bool logged_waiting = false;

  Serial.printf("[mqtt] broker %s:%u, device_id=%s, prefix=%s\n", cfg.mqtt_host.c_str(),
                static_cast<unsigned>(cfg.mqtt_port), device_id.c_str(),
                cfg.mqtt_discovery_prefix.c_str());

  for (;;) {
    const uint32_t now = millis();

    if (WiFi.status() != WL_CONNECTED) {
      if (!logged_waiting) {
        logged_waiting = true;
        setStatus(false, "waiting for WiFi");
      }
      vTaskDelay(pdMS_TO_TICKS(250));
      continue;
    }
    logged_waiting = false;

    if (!mqtt.connected()) {
      discovery_published = false;
      if (last_connect_try != 0 && now - last_connect_try < 5000) {
        vTaskDelay(pdMS_TO_TICKS(100));
        continue;
      }
      last_connect_try = now;
      setStatus(false, "connecting...");
      const char *user = cfg.mqtt_username.empty() ? nullptr : cfg.mqtt_username.c_str();
      const char *pass = cfg.mqtt_password.empty() ? nullptr : cfg.mqtt_password.c_str();
      const bool ok = mqtt.connect(client_id.c_str(), user, pass, avail_topic.c_str(), 0, true,
                                   "offline");
      if (ok) {
        mqtt.publish(avail_topic.c_str(), "online", true);
        mqtt.subscribe(cmd_topic.c_str());
        setStatus(true, "connected");
        Serial.printf("[mqtt] connected to %s:%u\n", cfg.mqtt_host.c_str(),
                      static_cast<unsigned>(cfg.mqtt_port));
      } else {
        char buf[64];
        snprintf(buf, sizeof(buf), "connect failed (rc=%d)", mqtt.state());
        setStatus(false, buf);
        vTaskDelay(pdMS_TO_TICKS(200));
        continue;
      }
    }

    mqtt.loop();

    if (!discovery_published) {
      const bool a = publishSensorConfig(mqtt, cfg.mqtt_discovery_prefix, device_id, short_id,
                                         "temperature", "Temperature", "temperature", "°C",
                                         temp_topic, avail_topic);
      const bool b = publishSensorConfig(mqtt, cfg.mqtt_discovery_prefix, device_id, short_id,
                                         "humidity", "Humidity", "humidity", "%", hum_topic,
                                         avail_topic);
      const bool c = publishSensorConfig(mqtt, cfg.mqtt_discovery_prefix, device_id, short_id,
                                         "target_temperature", "Target temperature", "temperature",
                                         "°C", target_topic, avail_topic);
      const bool d = publishSensorConfig(mqtt, cfg.mqtt_discovery_prefix, device_id, short_id,
                                         "remaining_s", "Remaining drying time", "duration", "s",
                                         remaining_topic, avail_topic);
      const bool e = publishSensorConfig(mqtt, cfg.mqtt_discovery_prefix, device_id, short_id,
                                         "mode", "Mode", nullptr, nullptr, mode_topic, avail_topic);
      const bool f = publishSensorConfig(mqtt, cfg.mqtt_discovery_prefix, device_id, short_id,
                                         "profile", "Profile", nullptr, nullptr, profile_topic,
                                         avail_topic);
      const bool g = publishSensorConfig(mqtt, cfg.mqtt_discovery_prefix, device_id, short_id,
                                         "error", "Error", nullptr, nullptr, error_topic,
                                         avail_topic);
      const bool h = publishBinaryConfig(mqtt, cfg.mqtt_discovery_prefix, device_id, short_id,
                                         "heater", "Heater", "heat", heater_topic, avail_topic);
      const bool i = publishBinaryConfig(mqtt, cfg.mqtt_discovery_prefix, device_id, short_id,
                                         "fan", "Fan", "running", fan_topic, avail_topic);
      if (a && b && c && d && e && f && g && h && i) {
        discovery_published = true;
        last_publish = 0;
        Serial.printf("[mqtt] HA discovery published: %s/{sensor,binary_sensor}/%s/*/config\n",
                      cfg.mqtt_discovery_prefix.c_str(), device_id.c_str());
      } else {
        static uint32_t last_warn = 0;
        if (now - last_warn > 30000) {
          last_warn = now;
          Serial.println("[mqtt] HA discovery publish failed (buffer/MQTT)");
        }
      }
    }

    if (discovery_published && (last_publish == 0 || now - last_publish >= 2000)) {
      last_publish = now;
      const DryerStatus st = dryerSnapshot();
      const SensorSnapshot sen = sensorsSnapshot();
      char buf[96];
      const char *mode = dryerModeName(st.mode);
      const std::string profile = profileName(st.profile_index);
      mqtt.publish(mode_topic.c_str(), mode, true);
      mqtt.publish(profile_topic.c_str(), profile.c_str(), true);
      mqtt.publish(heater_topic.c_str(), st.heater_on ? "ON" : "OFF", true);
      mqtt.publish(fan_topic.c_str(), st.fan_on ? "ON" : "OFF", true);
      mqtt.publish(error_topic.c_str(), st.error.c_str(), true);
      snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(st.remaining_s));
      mqtt.publish(remaining_topic.c_str(), buf, true);
      snprintf(buf, sizeof(buf), "%.1f", st.target_temp_c);
      mqtt.publish(target_topic.c_str(), buf, true);
      if (sen.found) {
        snprintf(buf, sizeof(buf), "%.1f", sen.temp_c);
        mqtt.publish(temp_topic.c_str(), buf, true);
        snprintf(buf, sizeof(buf), "%.1f", sen.humidity_pct);
        mqtt.publish(hum_topic.c_str(), buf, true);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

}  // namespace

void mqttBridgeBegin() {
  if (s_mutex == nullptr) s_mutex = xSemaphoreCreateMutex();
  const DrySettings cfg = settingsGet();
  const std::string short_id = macSuffix();
  lockState();
  s_state = MqttBridgeState();
  s_state.configured = !cfg.mqtt_host.empty();
  s_state.status = s_state.configured ? "waiting for WiFi" : "disabled";
  s_state.device_id = "drybuddy_" + short_id;
  s_state.base_topic = "drybuddy/" + short_id;
  unlockState();
  xTaskCreatePinnedToCore(mqttTask, "mqtt", 8192, nullptr, 1, nullptr, 0);
}

MqttBridgeState mqttBridgeSnapshot() {
  MqttBridgeState out;
  lockState();
  out = s_state;
  unlockState();
  return out;
}
