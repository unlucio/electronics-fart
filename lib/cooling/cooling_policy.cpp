#include "cooling_policy.h"

#include <algorithm>

namespace {

// Once running, the auto curve keeps the fans at minimum speed until every sensor is this much
// below its start temperature.
constexpr float kStopHysteresisCelsius = 3.0f;

const SensorReading* findReading(const PrinterReading& reading, const std::string& objectName) {
  for (const SensorReading& sensor : reading.sensors) {
    if (sensor.objectName == objectName) return &sensor;
  }
  return nullptr;
}

struct SensorDemand {
  bool hasReading;
  int curvePercent;
  bool aboveStopLine;
};

SensorDemand sensorDemand(const WatchedSensor& watched, const PrinterReading& reading, int minimumRunningPercent) {
  const SensorReading* sensor = findReading(reading, watched.objectName);
  if (sensor == nullptr || !sensor->celsius) return {false, 0, false};

  const float celsius = *sensor->celsius;
  return {true, curveDutyPercent(watched.curve, celsius, minimumRunningPercent),
          celsius >= watched.curve.startCelsius - kStopHysteresisCelsius};
}

CoolingDecision decideAuto(const CoolingSettings& settings, const PrinterReading& reading,
                           const CoolingMemory& memory) {
  bool anyReading = false;
  int highestPercent = 0;
  bool anyAboveStopLine = false;
  for (const WatchedSensor& watched : settings.watchedSensors) {
    const SensorDemand demand = sensorDemand(watched, reading, settings.minimumRunningPercent);
    anyReading = anyReading || demand.hasReading;
    highestPercent = std::max(highestPercent, demand.curvePercent);
    anyAboveStopLine = anyAboveStopLine || demand.aboveStopLine;
  }

  // No temperature to follow is as blind as a lost printer.
  if (!anyReading) return {100, CoolingReason::NoSensorReading, memory};
  if (highestPercent > 0) return {highestPercent, CoolingReason::TemperatureCurve, {true}};
  if (memory.autoRunning && anyAboveStopLine)
    return {settings.minimumRunningPercent, CoolingReason::TemperatureCurve, {true}};
  return {0, CoolingReason::AllCool, {false}};
}

CoolingDecision decideHeater(const CoolingSettings& settings, const PrinterReading& reading) {
  if (reading.anyHeaterActive) return {settings.heaterPercent, CoolingReason::HeaterOn, {false}};
  return {0, CoolingReason::HeatersOff, {false}};
}

}  // namespace

CoolingDecision decideCooling(const CoolingSettings& settings, const PrinterReading& reading,
                              const CoolingMemory& memory) {
  if (settings.mode == FanMode::Off) return {0, CoolingReason::ModeOff, {false}};
  if (settings.mode == FanMode::Manual) return {settings.manualPercent, CoolingReason::ManualSpeed, {false}};
  // Blind to the printer, the fans run flat out: noise is better than cooked electronics.
  if (!reading.linkFresh) return {100, CoolingReason::PrinterLost, memory};
  if (settings.mode == FanMode::Heater) return decideHeater(settings, reading);
  return decideAuto(settings, reading, memory);
}
