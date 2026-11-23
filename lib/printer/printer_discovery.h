#pragma once

#include <cstdint>
#include <string>
#include <vector>

// The mDNS services a printer can be found by.
enum class PrinterService {
  // Advertised by Snapmaker printers such as the U1.
  Snapmaker,
  // Advertised by Moonraker on any Klipper printer that enables its zeroconf component.
  Moonraker,
};

// One answer to an mDNS service query. Text fields are empty when the answer lacks them.
struct ServiceAnswer {
  PrinterService service;
  // Without ".local".
  std::string hostname;
  std::string ip;
  uint16_t port;
  // TXT records. Snapmaker sends them; Moonraker does not.
  std::string machineType;
  std::string deviceName;
  std::string txtIp;
};

struct FoundPrinter {
  std::string name;
  // Empty when the printer does not tell, "Snapmaker U1" for a U1.
  std::string model;
  // What goes in the Moonraker address setting.
  std::string host;
  uint16_t moonrakerPort;
};

// One entry per printer, Snapmaker answers first. A printer that answers both queries is listed
// once, with its Snapmaker name and model and its Moonraker port. Answers with no address the
// Moonraker setting accepts are left out.
std::vector<FoundPrinter> foundPrinters(const std::vector<ServiceAnswer>& answers);
