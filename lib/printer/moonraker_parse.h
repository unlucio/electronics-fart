#pragma once

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <vector>

#include "cooling_policy.h"

// What the printer has: heaters that can turn on and sensors whose temperature can be read.
struct PrinterCatalog {
  std::vector<std::string> heaterNames;
  // Klipper "available_sensors" plus "available_monitors" (TMC drivers that report temperature).
  std::vector<std::string> sensorNames;
};

struct PrinterStatus {
  std::vector<std::string> activeHeaterNames;
  std::vector<SensorReading> sensors;
};

// A sensor section of the printer config, as Klipper read it.
struct ConfigSensor {
  // Lowercase, as Klipper keeps config section names: "temperature_sensor rockchip".
  std::string sectionName;
  std::string sensorType;
  // Empty unless the section names one.
  std::string sensorMcu;
};

// Both return nothing when the body is not a Moonraker query result.
std::optional<PrinterCatalog> parsePrinterCatalog(const std::string& responseBody);
std::optional<PrinterStatus> parsePrinterStatus(const std::string& responseBody,
                                                const std::vector<std::string>& heaterNames,
                                                const std::vector<std::string>& sensorNames);

// The text stored at a Moonraker database item. Nothing when the body is not one, or the value
// is not a text or is empty.
std::optional<std::string> parseDatabaseText(const std::string& responseBody);

// Keeps only each config section's sensor_type and sensor_mcu while the answer streams in: a
// whole printer config can be tens of kilobytes, too much to hold on the device.
JsonDocument configSensorsFilter();
// The sections that have a sensor_type. Nothing when the answer, read through
// configSensorsFilter(), is not a Moonraker configfile query result.
std::optional<std::vector<ConfigSensor>> parseConfigSensors(const JsonDocument& filteredAnswer);
