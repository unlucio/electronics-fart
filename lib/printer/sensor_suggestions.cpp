#include "sensor_suggestions.h"

#include <algorithm>
#include <cctype>

#include "device_settings.h"

namespace {

// A Raspberry Pi class CPU slows itself down at 80 C.
constexpr TemperatureCurve kChipCurve{55.0f, 75.0f};
// Stepper drivers are made to run hotter than the chips.
constexpr TemperatureCurve kDriverCurve{60.0f, 90.0f};
// Klipper names a driver object after its chip: "tmc2240 stepper_x".
constexpr const char* kDriverPrefix = "tmc";
// The main board is the MCU Klipper calls "mcu"; others are toolhead or extra boards.
constexpr const char* kMainBoardMcu = "mcu";

enum class SensorRole { HostCpu, MainBoard, Driver, Other };

struct RoleCurve {
  SensorRole role;
  TemperatureCurve curve;
};

constexpr RoleCurve kSuggestionOrder[] = {
    {SensorRole::HostCpu, kChipCurve},
    {SensorRole::MainBoard, kChipCurve},
    {SensorRole::Driver, kDriverCurve},
};

char lowercaseCharacter(unsigned char character) { return static_cast<char>(std::tolower(character)); }

std::string lowercase(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(), lowercaseCharacter);
  return text;
}

const ConfigSensor* findSection(const std::vector<ConfigSensor>& configSensors, const std::string& objectName) {
  const std::string sectionName = lowercase(objectName);
  for (const ConfigSensor& sensor : configSensors) {
    if (sensor.sectionName == sectionName) return &sensor;
  }
  return nullptr;
}

// The settings refuse a longer name, so a suggestion with one could never be saved.
bool fitsSettings(const std::string& objectName) { return objectName.size() <= kMaxSensorNameLength; }

SensorRole roleOf(const std::string& objectName, const std::vector<ConfigSensor>& configSensors) {
  if (objectName.rfind(kDriverPrefix, 0) == 0) return SensorRole::Driver;
  const ConfigSensor* section = findSection(configSensors, objectName);
  if (section == nullptr) return SensorRole::Other;
  if (section->sensorType == "temperature_host") return SensorRole::HostCpu;
  if (section->sensorType == "temperature_mcu" && section->sensorMcu == kMainBoardMcu) return SensorRole::MainBoard;
  return SensorRole::Other;
}

void appendSensorsOfRole(std::vector<WatchedSensor>& suggestions, const std::vector<std::string>& sensorNames,
                         const std::vector<ConfigSensor>& configSensors, const RoleCurve& roleCurve) {
  for (const std::string& name : sensorNames) {
    if (fitsSettings(name) && roleOf(name, configSensors) == roleCurve.role) suggestions.push_back({name, roleCurve.curve});
  }
}

}  // namespace

std::vector<WatchedSensor> suggestSensors(const std::vector<std::string>& sensorNames,
                                          const std::vector<ConfigSensor>& configSensors, size_t maxSensors) {
  std::vector<WatchedSensor> suggestions;
  for (const RoleCurve& roleCurve : kSuggestionOrder) appendSensorsOfRole(suggestions, sensorNames, configSensors, roleCurve);
  if (suggestions.size() > maxSensors) suggestions.resize(maxSensors);
  return suggestions;
}
