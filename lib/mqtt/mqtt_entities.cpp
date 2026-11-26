#include "mqtt_entities.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace {

bool isKeyCharacter(char character) {
  return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
}

char keyCharacter(char character) {
  const char lower = (character >= 'A' && character <= 'Z') ? character - 'A' + 'a' : character;
  return isKeyCharacter(lower) ? lower : '_';
}

std::string temperatureKey(const std::string& name) {
  std::string key = "temp_";
  std::transform(name.begin(), name.end(), std::back_inserter(key), keyCharacter);
  return key;
}

bool isTaken(const std::vector<std::string>& keys, const std::string& key) {
  return std::find(keys.begin(), keys.end(), key) != keys.end();
}

std::string unusedKey(const std::vector<std::string>& keys, const std::string& key) {
  if (!isTaken(keys, key)) return key;
  int repeat = 2;
  while (isTaken(keys, key + "_" + std::to_string(repeat))) ++repeat;
  return key + "_" + std::to_string(repeat);
}

std::vector<MqttEntity> coolingEntities() {
  return {
      {"sensor", kDutyPercentKey, "Fan speed", "%", "", "measurement", std::nullopt},
      {"sensor", kModeKey, "Mode", "", "", "", std::nullopt},
      {"sensor", kReasonKey, "Reason", "", "", "", std::nullopt},
      {"binary_sensor", kPrinterKey, "Printer", "", "connectivity", "", std::nullopt},
  };
}

std::vector<MqttEntity> fanEntities(const std::vector<bool>& fanHasTach) {
  std::vector<MqttEntity> entities;
  for (size_t index = 0; index < fanHasTach.size(); ++index) {
    if (!fanHasTach[index]) continue;
    const size_t fanNumber = index + 1;
    const std::string fanName = "Fan " + std::to_string(fanNumber);
    entities.push_back({"sensor", fanRpmKey(fanNumber), fanName + " rpm", "rpm", "", "measurement", std::nullopt});
    entities.push_back({"binary_sensor", fanStalledKey(fanNumber), fanName + " stalled", "", "problem", "", std::nullopt});
  }
  return entities;
}

std::vector<MqttEntity> temperatureEntities(const std::vector<std::string>& names) {
  const std::vector<std::string> keys = temperatureKeys(names);
  std::vector<MqttEntity> entities;
  for (size_t index = 0; index < names.size(); ++index) {
    entities.push_back({"sensor", keys[index], names[index], "\xc2\xb0" "C", "temperature", "measurement", 1});
  }
  return entities;
}

}  // namespace

std::string fanRpmKey(size_t fanNumber) { return "fan_" + std::to_string(fanNumber) + "_rpm"; }

std::string fanStalledKey(size_t fanNumber) { return "fan_" + std::to_string(fanNumber) + "_stalled"; }

std::vector<std::string> temperatureKeys(const std::vector<std::string>& names) {
  std::vector<std::string> keys;
  for (const std::string& name : names) keys.push_back(unusedKey(keys, temperatureKey(name)));
  return keys;
}

std::vector<MqttEntity> mqttEntities(const MqttLayout& layout) {
  std::vector<MqttEntity> entities = coolingEntities();
  for (MqttEntity& entity : fanEntities(layout.fanHasTach)) entities.push_back(std::move(entity));
  for (MqttEntity& entity : temperatureEntities(layout.temperatureNames)) entities.push_back(std::move(entity));
  return entities;
}
