#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// PubSubClient drops any message whose topic and payload do not fit its buffer.
constexpr size_t kMqttBufferBytes = 2048;

constexpr const char* kMqttOnline = "online";
constexpr const char* kMqttOffline = "offline";

// The device as Home Assistant shows it.
struct MqttDevice {
  // "electronics_fart_<MAC>": also the client id and the topic root.
  std::string id;
  std::string name;
  std::string firmwareVersion;
};

// What Home Assistant gets entities for. The fans are fixed at power-on, the temperatures follow
// the watched sensors.
struct MqttLayout {
  // One entry per fan, in fan order.
  std::vector<bool> fanHasTach;
  std::vector<std::string> temperatureNames;
};

std::string mqttDeviceId(const std::array<uint8_t, 6>& mac);
std::string mqttStateTopic(const std::string& deviceId);
std::string mqttAvailabilityTopic(const std::string& deviceId);
// Matches every discovery config of this device, so old ones can be found and removed.
std::string mqttDiscoveryFilter(const std::string& deviceId);
// The words for a PubSubClient state() code.
std::string mqttErrorText(int state);
