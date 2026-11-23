#include "printer_finder.h"

#include <ESPmDNS.h>

#include "network_link.h"

namespace {

std::string ipText(const IPAddress& ip) {
  // IPAddress() (0.0.0.0) means the answer had no IPv4 address.
  if (static_cast<uint32_t>(ip) == 0) return "";
  return ip.toString().c_str();
}

ServiceAnswer answerAt(PrinterService service, int index) {
  return {service,
          MDNS.hostname(index).c_str(),
          ipText(MDNS.IP(index)),
          MDNS.port(index),
          MDNS.txt(index, "machine_type").c_str(),
          MDNS.txt(index, "device_name").c_str(),
          MDNS.txt(index, "ip").c_str()};
}

std::vector<ServiceAnswer> serviceAnswers(PrinterService service, const char* serviceName) {
  std::vector<ServiceAnswer> answers;
  const int count = MDNS.queryService(serviceName, "tcp");
  for (int index = 0; index < count; ++index) answers.push_back(answerAt(service, index));
  return answers;
}

}  // namespace

std::optional<std::vector<FoundPrinter>> findPrinters() {
  // queryService() answers 0 printers when mDNS is down, which would read as "none found".
  if (!isMdnsRunning()) return std::nullopt;
  std::vector<ServiceAnswer> answers = serviceAnswers(PrinterService::Snapmaker, "_snapmaker");
  const std::vector<ServiceAnswer> moonrakerAnswers = serviceAnswers(PrinterService::Moonraker, "_moonraker");
  answers.insert(answers.end(), moonrakerAnswers.begin(), moonrakerAnswers.end());
  return foundPrinters(answers);
}
