#pragma once

#include <stdint.h>
#include <string>

struct MqttBridgeState {
  bool configured = false;
  bool connected = false;
  std::string status = "disabled";
  std::string device_id;
  std::string base_topic;
};

void mqttBridgeBegin();
MqttBridgeState mqttBridgeSnapshot();
