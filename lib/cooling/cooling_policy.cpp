#include "cooling_policy.h"

#include <algorithm>

namespace {

// Once on, the auto curve and the hot chamber stay on until the temperature is this much below
// its start temperature.
constexpr float kStopHysteresisCelsius = 3.0f;

const SensorReading* findReading(const PrinterReading& reading, const std::string& objectName) {
  for (const SensorReading& sensor : reading.sensors) {
    if (sensor.objectName == objectName) return &sensor;
  }
  return nullptr;
}

bool contains(const std::vector<std::string>& names, const std::string& name) {
  return std::find(names.begin(), names.end(), name) != names.end();
}

bool isHotChamberOn(const HotChamberSettings& hotChamber, const PrinterReading& reading, bool wasOn) {
  if (!hotChamber.enabled) return false;
  // Blind to the printer, the chamber is taken to stay as it was last seen: a short link drop
  // must not cut the fans while the heater is still on.
  if (!reading.linkFresh) return wasOn;
  if (!hotChamber.heaterName.empty() && contains(reading.activeHeaterNames, hotChamber.heaterName)) return true;
  if (hotChamber.thermometerName.empty()) return false;
  const SensorReading* sensor = findReading(reading, hotChamber.thermometerName);
  // A thermometer that stops reporting says nothing about the chamber: same rule as a link drop.
  if (sensor == nullptr || !sensor->celsius) return wasOn;
  const float onLine = wasOn ? hotChamber.startCelsius - kStopHysteresisCelsius : hotChamber.startCelsius;
  return *sensor->celsius >= onLine;
}

struct SensorDemand {
  bool hasReading;
  int curvePercent;
  bool aboveStopLine;
};

SensorDemand sensorDemand(const WatchedSensor& watched, const PrinterReading& reading, int baselinePercent) {
  const SensorReading* sensor = findReading(reading, watched.objectName);
  if (sensor == nullptr || !sensor->celsius) return {false, 0, false};

  const float celsius = *sensor->celsius;
  return {true, curveDutyPercent(watched.curve, celsius, baselinePercent),
          celsius >= watched.curve.startCelsius - kStopHysteresisCelsius};
}

CoolingDecision decideManual(const CoolingSettings& settings, bool hotChamberOn) {
  if (hotChamberOn) return {settings.hotChamber.percent, CoolingReason::HotChamber, {false, true}};
  return {settings.manualPercent, CoolingReason::ManualSpeed, {false, false}};
}

CoolingDecision decideAuto(const CoolingSettings& settings, const PrinterReading& reading, bool autoRunning,
                           bool hotChamberOn) {
  const int baselinePercent = hotChamberOn ? settings.hotChamber.percent : settings.autoStartPercent;
  bool anyReading = false;
  int highestPercent = 0;
  bool anyAboveStopLine = false;
  for (const WatchedSensor& watched : settings.watchedSensors) {
    const SensorDemand demand = sensorDemand(watched, reading, baselinePercent);
    anyReading = anyReading || demand.hasReading;
    highestPercent = std::max(highestPercent, demand.curvePercent);
    anyAboveStopLine = anyAboveStopLine || demand.aboveStopLine;
  }

  // No temperature to follow is as blind as a lost printer.
  if (!anyReading) return {100, CoolingReason::NoSensorReading, {autoRunning, hotChamberOn}};
  if (highestPercent > 0) return {highestPercent, CoolingReason::TemperatureCurve, {true, hotChamberOn}};
  if (autoRunning && anyAboveStopLine)
    return {baselinePercent, CoolingReason::TemperatureCurve, {true, hotChamberOn}};
  if (hotChamberOn) return {settings.hotChamber.percent, CoolingReason::HotChamber, {false, true}};
  return {0, CoolingReason::AllCool, {false, false}};
}

void appendOnce(std::vector<std::string>& names, const std::string& name) {
  if (!contains(names, name)) names.push_back(name);
}

}  // namespace

CoolingDecision decideCooling(const CoolingSettings& settings, const PrinterReading& reading,
                              const CoolingMemory& memory) {
  if (settings.mode == FanMode::Off) return {0, CoolingReason::ModeOff, {false, false}};
  const bool hotChamberOn = isHotChamberOn(settings.hotChamber, reading, memory.hotChamberOn);
  if (settings.mode == FanMode::Manual) return decideManual(settings, hotChamberOn);
  // Blind to the printer, the fans run flat out: noise is better than cooked electronics.
  if (!reading.linkFresh) return {100, CoolingReason::PrinterLost, memory};
  return decideAuto(settings, reading, memory.autoRunning, hotChamberOn);
}

std::vector<std::string> watchedObjectNames(const CoolingSettings& settings) {
  std::vector<std::string> names;
  for (const WatchedSensor& watched : settings.watchedSensors) appendOnce(names, watched.objectName);
  const HotChamberSettings& hotChamber = settings.hotChamber;
  if (hotChamber.enabled && !hotChamber.thermometerName.empty()) appendOnce(names, hotChamber.thermometerName);
  return names;
}
