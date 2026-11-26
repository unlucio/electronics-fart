#pragma once

#include <string>
#include <vector>

#include "mqtt_device.h"

// One Home Assistant discovery config, sent retained.
struct DiscoveryMessage {
  std::string topic;
  std::string payload;
};

std::vector<DiscoveryMessage> discoveryMessages(const MqttDevice& device, const MqttLayout& layout);
