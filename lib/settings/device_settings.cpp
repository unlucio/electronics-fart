#include "device_settings.h"

#include <algorithm>

namespace {

static_assert(isFanCapablePin(kDefaultFanPwmPin) && isFanCapablePin(kDefaultFanTachPin) &&
                  kDefaultFanPwmPin != kDefaultFanTachPin,
              "the default fan pins in device_config.h must be two different pins of kFanCapablePins");
static_assert(!isFanCapablePin(kRgbLedPin), "kRgbLedPin in device_config.h must not be in kFanCapablePins");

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
  return left.ssid == right.ssid && left.password == right.password && left.alwaysOn == right.alwaysOn;
}

bool operator!=(const AccessPointSettings& left, const AccessPointSettings& right) { return !(left == right); }

bool operator==(const MqttSettings& left, const MqttSettings& right) {
  return left.host == right.host && left.port == right.port && left.user == right.user &&
         left.password == right.password;
}

bool operator!=(const MqttSettings& left, const MqttSettings& right) { return !(left == right); }

DeviceSettings defaultDeviceSettings() {
  return {
      {"", "", std::nullopt},
      "electronics-fart",
      // Documented in the README.
      {"", "electronicsfart", false},
      {"", 7125},
      // 1883 is the standard MQTT port without TLS.
      {"", 1883, "", ""},
      // No sensors: each printer names its own, picked in the portal.
      {FanMode::Auto, 50, 20, {false, "", "", 45.0f, 60}, {}},
      {{kDefaultFanPwmPin, kDefaultFanTachPin}},
      // The board the firmware was first written for, the ESP32-C3-Zero.
      BoardLed::Rgb,
  };
}

bool isValidMoonrakerHost(const std::string& host) {
  if (host.size() > kMaxMoonrakerHostLength) return false;
  return std::all_of(host.begin(), host.end(), isMoonrakerHostCharacter);
}
