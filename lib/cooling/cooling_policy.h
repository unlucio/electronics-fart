#pragma once

#include <optional>
#include <string>
#include <vector>

#include "temperature_curve.h"

enum class FanMode { Off, Manual, Heater, Auto };

// Why the fans run at the speed they run at, shown in the API.
enum class CoolingReason {
  ModeOff,
  ManualSpeed,
  HeaterOn,
  HeatersOff,
  TemperatureCurve,
  AllCool,
  PrinterLost,
  NoSensorReading,
};

struct WatchedSensor {
  std::string objectName;
  TemperatureCurve curve;
};

struct CoolingSettings {
  FanMode mode;
  int manualPercent;
  int heaterPercent;
  int minimumRunningPercent;
  std::vector<WatchedSensor> watchedSensors;
};

struct SensorReading {
  std::string objectName;
  std::optional<float> celsius;
};

struct PrinterReading {
  bool linkFresh;
  bool anyHeaterActive;
  std::vector<SensorReading> sensors;
};

// Remembers whether the auto curve is running, so the fans do not flap at the start temperature.
struct CoolingMemory {
  bool autoRunning;
};

struct CoolingDecision {
  int dutyPercent;
  CoolingReason reason;
  CoolingMemory memory;
};

CoolingDecision decideCooling(const CoolingSettings& settings, const PrinterReading& reading,
                              const CoolingMemory& memory);
