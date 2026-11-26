#pragma once

#include <optional>
#include <string>
#include <vector>

#include "cooling_policy.h"
#include "mqtt_device.h"

struct MqttFanReading {
  // Nothing until the first tach reading.
  std::optional<int> rpm;
  bool stalled;
};

// What the state message carries, read from the device at one moment.
struct MqttReading {
  int dutyPercent;
  FanMode mode;
  CoolingReason reason;
  bool printerConnected;
  // One entry per fan, in fan order.
  std::vector<MqttFanReading> fans;
  std::vector<SensorReading> sensors;
};

// One flat JSON object with every key the layout has. A missing reading is null, which Home
// Assistant shows as unknown.
std::string encodeMqttState(const MqttReading& reading, const MqttLayout& layout);
