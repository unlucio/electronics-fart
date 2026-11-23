#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "cooling_policy.h"
#include "printer_link.h"

// Reads the printer through Moonraker in its own task, so a slow or dead printer never blocks
// the fans or the portal. Read-only: it only sends GET /printer/objects/query and GET
// /server/database/item.

struct PrinterTarget {
  std::string host;
  uint16_t port;
  std::vector<std::string> watchedSensorNames;
};

struct PrinterSnapshot {
  PrinterLinkHistory history;
  std::string error;
  std::vector<std::string> activeHeaterNames;
  std::vector<SensorReading> sensors;
  std::vector<std::string> availableSensorNames;
  // The name set in Fluidd or Mainsail. Empty when none is set or it is not read yet.
  std::string name;
};

void beginPrinterPoller(const PrinterTarget& target);
void setPrinterTarget(const PrinterTarget& target);
PrinterSnapshot printerSnapshot();
