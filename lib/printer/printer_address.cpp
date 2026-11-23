#include "printer_address.h"

#include <algorithm>
#include <cctype>

#include "device_settings.h"

namespace {

constexpr size_t kMaxPortDigits = 5;
constexpr unsigned long kMaxPort = 65535;

bool isDigit(char character) { return std::isdigit(static_cast<unsigned char>(character)) != 0; }

std::optional<uint16_t> parsePort(const std::string& portText) {
  if (portText.empty() || portText.size() > kMaxPortDigits) return std::nullopt;
  if (!std::all_of(portText.begin(), portText.end(), isDigit)) return std::nullopt;
  const unsigned long port = std::stoul(portText);
  if (port == 0 || port > kMaxPort) return std::nullopt;
  return static_cast<uint16_t>(port);
}

}  // namespace

PrinterAddressResult parsePrinterAddress(const std::string& host, const std::string& portText) {
  if (host.empty()) return {std::nullopt, "moonraker host is empty"};
  if (host.size() > kMaxMoonrakerHostLength) {
    return {std::nullopt, "moonraker host is longer than " + std::to_string(kMaxMoonrakerHostLength)};
  }
  if (!isValidMoonrakerHost(host)) return {std::nullopt, "moonraker host must be a name or IP address"};
  const std::optional<uint16_t> port = parsePort(portText);
  if (!port) return {std::nullopt, "moonraker port must be a whole number 1 to 65535"};
  return {PrinterAddress{host, *port}, ""};
}
