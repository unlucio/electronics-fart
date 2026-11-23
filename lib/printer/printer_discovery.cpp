#include "printer_discovery.h"

#include <algorithm>
#include <cctype>

#include "device_settings.h"

namespace {

// The Snapmaker service points at the printer's MQTT port, not at Moonraker. The U1 runs
// Moonraker on its usual port, unless the printer also tells its Moonraker port.
constexpr uint16_t kSnapmakerMoonrakerPort = 7125;

bool isSnapmaker(const ServiceAnswer& answer) { return answer.service == PrinterService::Snapmaker; }

// The IP first: it works even where the ESP32 cannot resolve ".local" names.
std::string reachableHost(const ServiceAnswer& answer) {
  if (!answer.ip.empty()) return answer.ip;
  if (!answer.txtIp.empty()) return answer.txtIp;
  if (!answer.hostname.empty()) return answer.hostname + ".local";
  return "";
}

char lowerCharacter(char character) { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); }

std::string lowerCase(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(), lowerCharacter);
  return text;
}

// mDNS names are case-insensitive, and one answer may carry the IP while the other lacks it.
bool isSameMachine(const ServiceAnswer& left, const ServiceAnswer& right) {
  const std::string leftHost = reachableHost(left);
  if (!leftHost.empty() && leftHost == reachableHost(right)) return true;
  return !left.hostname.empty() && lowerCase(left.hostname) == lowerCase(right.hostname);
}

// Two Moonraker instances on one machine are two printers; two Snapmaker answers are one.
bool isRepeat(const ServiceAnswer& earlier, const ServiceAnswer& answer) {
  if (earlier.service != answer.service || !isSameMachine(earlier, answer)) return false;
  return isSnapmaker(answer) || earlier.port == answer.port;
}

bool isRepeatOfEarlier(const std::vector<ServiceAnswer>& answers, size_t index) {
  for (size_t earlier = 0; earlier < index; ++earlier) {
    if (isRepeat(answers[earlier], answers[index])) return true;
  }
  return false;
}

const ServiceAnswer* moonrakerTwin(const std::vector<ServiceAnswer>& answers, const ServiceAnswer& snapmaker) {
  for (const ServiceAnswer& answer : answers) {
    if (!isSnapmaker(answer) && answer.port != 0 && isSameMachine(answer, snapmaker)) return &answer;
  }
  return nullptr;
}

bool hasSnapmakerTwin(const std::vector<ServiceAnswer>& answers, const ServiceAnswer& moonraker) {
  for (const ServiceAnswer& answer : answers) {
    if (isSnapmaker(answer) && isSameMachine(answer, moonraker)) return true;
  }
  return false;
}

uint16_t moonrakerPortOf(const std::vector<ServiceAnswer>& answers, const ServiceAnswer& answer) {
  if (!isSnapmaker(answer)) return answer.port;
  const ServiceAnswer* twin = moonrakerTwin(answers, answer);
  return twin ? twin->port : kSnapmakerMoonrakerPort;
}

std::string printerName(const ServiceAnswer& answer, const std::string& host) {
  if (!answer.deviceName.empty()) return answer.deviceName;
  if (!answer.hostname.empty()) return answer.hostname;
  return host;
}

FoundPrinter printerFrom(const std::vector<ServiceAnswer>& answers, const ServiceAnswer& answer) {
  const std::string host = reachableHost(answer);
  return {printerName(answer, host), answer.machineType, host, moonrakerPortOf(answers, answer)};
}

// The Snapmaker answer carries the model, so it stands for both answers of a printer.
bool isMergedAway(const std::vector<ServiceAnswer>& answers, size_t index) {
  return !isSnapmaker(answers[index]) && hasSnapmakerTwin(answers, answers[index]);
}

// Only addresses the Moonraker setting accepts, so picking a printer never fails to save.
bool isWorthListing(const FoundPrinter& printer) {
  return !printer.host.empty() && isValidMoonrakerHost(printer.host) && printer.moonrakerPort != 0;
}

}  // namespace

std::vector<FoundPrinter> foundPrinters(const std::vector<ServiceAnswer>& answers) {
  std::vector<ServiceAnswer> ordered = answers;
  std::stable_partition(ordered.begin(), ordered.end(), isSnapmaker);
  std::vector<FoundPrinter> printers;
  for (size_t index = 0; index < ordered.size(); ++index) {
    if (isRepeatOfEarlier(ordered, index) || isMergedAway(ordered, index)) continue;
    const FoundPrinter printer = printerFrom(ordered, ordered[index]);
    if (isWorthListing(printer)) printers.push_back(printer);
  }
  return printers;
}
