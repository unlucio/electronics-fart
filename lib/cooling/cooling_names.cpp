#include "cooling_names.h"

const char* fanModeName(FanMode mode) {
  switch (mode) {
    case FanMode::Off: return "off";
    case FanMode::Manual: return "manual";
    case FanMode::Heater: return "heater";
    case FanMode::Auto: return "auto";
  }
  return "auto";
}

std::optional<FanMode> parseFanMode(const std::string& name) {
  if (name == "off") return FanMode::Off;
  if (name == "manual") return FanMode::Manual;
  if (name == "heater") return FanMode::Heater;
  if (name == "auto") return FanMode::Auto;
  return std::nullopt;
}

const char* coolingReasonName(CoolingReason reason) {
  switch (reason) {
    case CoolingReason::ModeOff: return "mode_off";
    case CoolingReason::ManualSpeed: return "manual_speed";
    case CoolingReason::HeaterOn: return "heater_on";
    case CoolingReason::HeatersOff: return "heaters_off";
    case CoolingReason::TemperatureCurve: return "temperature_curve";
    case CoolingReason::AllCool: return "all_cool";
    case CoolingReason::PrinterLost: return "printer_lost";
    case CoolingReason::NoSensorReading: return "no_sensor_reading";
  }
  return "unknown";
}
