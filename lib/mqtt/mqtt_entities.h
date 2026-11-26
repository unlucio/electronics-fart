#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "mqtt_device.h"

constexpr const char* kDutyPercentKey = "duty_percent";
constexpr const char* kModeKey = "mode";
constexpr const char* kReasonKey = "reason";
constexpr const char* kPrinterKey = "printer";

// One Home Assistant entity. Its value is the key of the same name in the state message.
struct MqttEntity {
  // "sensor" or "binary_sensor".
  std::string component;
  std::string key;
  std::string name;
  // Empty means not set.
  std::string unit;
  std::string deviceClass;
  std::string stateClass;
  std::optional<int> displayPrecision;
};

std::vector<MqttEntity> mqttEntities(const MqttLayout& layout);
// The fan number counts all fans from 1, like the status page.
std::string fanRpmKey(size_t fanNumber);
std::string fanStalledKey(size_t fanNumber);
// One key per name, in the same order: "temp_" and the name in [a-z0-9_]. A repeat gets "_2".
std::vector<std::string> temperatureKeys(const std::vector<std::string>& names);
