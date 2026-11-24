#pragma once

#include <optional>
#include <string>
#include <vector>

#include "temperature_curve.h"

enum class FanMode { Off, Manual, Auto };

// Why the fans run at the speed they run at, shown in the API.
enum class CoolingReason {
  ModeOff,
  ManualSpeed,
  HotChamber,
  TemperatureCurve,
  AllCool,
  PrinterLost,
  NoSensorReading,
};

struct WatchedSensor {
  std::string objectName;
  TemperatureCurve curve;
};

// A hot chamber (a heater on, or a warm chamber thermometer) sets the manual speed and the auto
// lowest speed.
// Either one, or both: empty means not used.
struct HotChamberSettings {
  bool enabled;
  // A Klipper temperature object, "temperature_sensor chamber".
  std::string thermometerName;
  // A Klipper heater, "heater_generic panda_breath".
  std::string heaterName;
  float startCelsius;
  int percent;
};

struct CoolingSettings {
  FanMode mode;
  int manualPercent;
  // The auto speed once a sensor reaches its start temperature.
  int autoStartPercent;
  HotChamberSettings hotChamber;
  std::vector<WatchedSensor> watchedSensors;
};

struct SensorReading {
  std::string objectName;
  std::optional<float> celsius;
};

struct PrinterReading {
  bool linkFresh;
  std::vector<std::string> activeHeaterNames;
  std::vector<SensorReading> sensors;
};

// Remembers what is running, so the fans do not flap at a start temperature.
struct CoolingMemory {
  bool autoRunning;
  bool hotChamberOn;
};

struct CoolingDecision {
  int dutyPercent;
  CoolingReason reason;
  CoolingMemory memory;
};

CoolingDecision decideCooling(const CoolingSettings& settings, const PrinterReading& reading,
                              const CoolingMemory& memory);

// The printer objects to read: the watched sensors, then the chamber thermometer. No repeats.
std::vector<std::string> watchedObjectNames(const CoolingSettings& settings);
