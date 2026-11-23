#pragma once

#include <string>
#include <vector>

// Moonraker paths for the read-only queries this device makes.

// Asks which heaters, sensors and driver monitors the printer has.
std::string printerCatalogPath();

// Asks for the printer config as Klipper read it, defaults included.
std::string printerConfigPath();

// Asks for each heater's target and each watched sensor's temperature.
std::string printerStatusPath(const std::vector<std::string>& heaterNames,
                              const std::vector<std::string>& sensorNames);

// Where Fluidd, then Mainsail, keep the printer name set on their settings page.
std::vector<std::string> printerNamePaths();

// Percent-encodes a Klipper object name ("temperature_sensor cpu") for a query string.
std::string encodeQueryComponent(const std::string& text);
