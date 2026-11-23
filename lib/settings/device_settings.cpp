#include "device_settings.h"

#include <algorithm>

namespace {

bool isMoonrakerHostCharacter(char character) {
  const bool isLetter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
  const bool isDigit = character >= '0' && character <= '9';
  return isLetter || isDigit || character == '-' || character == '.';
}

}  // namespace

bool operator==(const FanPins& left, const FanPins& right) {
  return left.pwmPin == right.pwmPin && left.tachPin == right.tachPin;
}

bool operator==(const AccessPointSettings& left, const AccessPointSettings& right) {
  return left.ssid == right.ssid && left.password == right.password;
}

bool operator!=(const AccessPointSettings& left, const AccessPointSettings& right) { return !(left == right); }

DeviceSettings defaultDeviceSettings() {
  return {
      {"", "", std::nullopt},
      "electronics-fart",
      // Documented in the README.
      {"", "electronicsfart"},
      {"", 7125},
      // No sensors: each printer names its own, picked in the portal.
      {FanMode::Auto, 50, 60, 20, {}},
      {{5, 4}},
  };
}

bool isValidMoonrakerHost(const std::string& host) {
  if (host.size() > kMaxMoonrakerHostLength) return false;
  return std::all_of(host.begin(), host.end(), isMoonrakerHostCharacter);
}
