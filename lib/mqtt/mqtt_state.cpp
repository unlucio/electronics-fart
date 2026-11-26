#include "mqtt_state.h"

#include <ArduinoJson.h>

#include "cooling_names.h"
#include "mqtt_entities.h"

namespace {

// The words a Home Assistant binary sensor reads by default.
const char* onOff(bool on) { return on ? "ON" : "OFF"; }

void encodeFan(JsonObject state, size_t fanNumber, const MqttFanReading& fan) {
  const std::string rpmKey = fanRpmKey(fanNumber);
  if (fan.rpm) state[rpmKey] = *fan.rpm;
  else state[rpmKey] = nullptr;
  state[fanStalledKey(fanNumber)] = onOff(fan.stalled);
}

// A fan missing from the reading counts as not read yet.
void encodeFans(JsonObject state, const MqttReading& reading, const std::vector<bool>& fanHasTach) {
  for (size_t index = 0; index < fanHasTach.size(); ++index) {
    if (!fanHasTach[index]) continue;
    const MqttFanReading fan = index < reading.fans.size() ? reading.fans[index] : MqttFanReading{std::nullopt, false};
    encodeFan(state, index + 1, fan);
  }
}

std::optional<float> celsiusNamed(const std::vector<SensorReading>& sensors, const std::string& name) {
  for (const SensorReading& sensor : sensors) {
    if (sensor.objectName == name) return sensor.celsius;
  }
  return std::nullopt;
}

void encodeTemperatures(JsonObject state, const MqttReading& reading, const std::vector<std::string>& names) {
  const std::vector<std::string> keys = temperatureKeys(names);
  for (size_t index = 0; index < names.size(); ++index) {
    const std::optional<float> celsius = celsiusNamed(reading.sensors, names[index]);
    if (celsius) state[keys[index]] = *celsius;
    else state[keys[index]] = nullptr;
  }
}

}  // namespace

std::string encodeMqttState(const MqttReading& reading, const MqttLayout& layout) {
  JsonDocument document;
  JsonObject state = document.to<JsonObject>();
  state[kDutyPercentKey] = reading.dutyPercent;
  state[kModeKey] = fanModeName(reading.mode);
  state[kReasonKey] = coolingReasonName(reading.reason);
  state[kPrinterKey] = onOff(reading.printerConnected);
  encodeFans(state, reading, layout.fanHasTach);
  encodeTemperatures(state, reading, layout.temperatureNames);
  std::string payload;
  serializeJson(document, payload);
  return payload;
}
