#pragma once

#include <cstdint>
#include <optional>
#include <string>

// A Moonraker address typed on the page, before the device reads that printer.

struct PrinterAddress {
  std::string host;
  uint16_t port;
};

struct PrinterAddressResult {
  // Nothing when the address is refused; error then says why.
  std::optional<PrinterAddress> address;
  std::string error;
};

// Same rules as the Moonraker setting, and the host must not be empty.
PrinterAddressResult parsePrinterAddress(const std::string& host, const std::string& portText);
