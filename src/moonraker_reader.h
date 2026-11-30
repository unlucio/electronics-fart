#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "moonraker_parse.h"

// Read-only HTTP to Moonraker: it only sends GET.

struct MoonrakerAnswer {
  // Nothing on failure; error then says why.
  std::optional<std::string> body;
  std::string error;
  // The HTTP status, or the core's negative error code when no answer came.
  int statusCode;
};

struct CatalogAnswer {
  std::optional<PrinterCatalog> catalog;
  std::string error;
};

// Blocks for up to about 5 seconds when the printer does not answer, and up to about 35 when its
// name does not resolve: the core's name lookup waits 15 seconds, plus up to 16 for a lookup
// another task has running.
MoonrakerAnswer readMoonraker(const std::string& host, uint16_t port, const std::string& path);
// Which heaters and sensors the printer at this address has. An error while Klipper is not ready.
CatalogAnswer readPrinterCatalog(const std::string& host, uint16_t port);
struct PrinterNameAnswer {
  // False when a read failed, so whether a name is set is not known.
  bool answered;
  // The name set in Fluidd, else the one set in Mainsail. Empty when neither is set.
  std::string name;
};

PrinterNameAnswer readPrinterName(const std::string& host, uint16_t port);

struct ConfigSensorsAnswer {
  std::optional<std::vector<ConfigSensor>> sensors;
  std::string error;
};

// The sensor sections of the printer config, to tell what each sensor measures.
ConfigSensorsAnswer readConfigSensors(const std::string& host, uint16_t port);
