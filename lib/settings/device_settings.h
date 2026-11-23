#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "cooling_policy.h"
#include "static_ip.h"

// The ESP32-C3 GPIOs left once the strapping (2, 8, 9), flash (11 to 17), USB (18, 19) and
// serial (20, 21) pins are taken out.
constexpr std::array<uint8_t, 8> kFanCapablePins = {0, 1, 3, 4, 5, 6, 7, 10};

constexpr size_t kMaxWatchedSensors = 4;
constexpr size_t kMaxSensorNameLength = 64;
// Each fan needs a PWM pin of its own, so the board's free pins are the only limit.
constexpr size_t kMaxFans = kFanCapablePins.size();
constexpr size_t kMaxMoonrakerHostLength = 64;

struct WifiSettings {
  std::string ssid;
  std::string password;
  // Nothing means the address comes from DHCP.
  std::optional<StaticIp> staticIp;
};

// The device's own network, opened when the home WiFi is missing or lost.
struct AccessPointSettings {
  // Empty means the name made from the MAC, "electronics-fart-XXXX".
  std::string ssid;
  // Never empty: an open recovery network would let anyone nearby change the settings.
  std::string password;
};

bool operator==(const AccessPointSettings& left, const AccessPointSettings& right);
bool operator!=(const AccessPointSettings& left, const AccessPointSettings& right);

struct MoonrakerSettings {
  // Empty until set in the portal: the device never guesses a printer address.
  std::string host;
  uint16_t port;
};

// One PWM output. Fans on a Y splitter share it and count as one fan.
struct FanPins {
  uint8_t pwmPin;
  // None when the tach wire is not connected: the fan then has no speed reading.
  std::optional<uint8_t> tachPin;
};

bool operator==(const FanPins& left, const FanPins& right);

struct DeviceSettings {
  WifiSettings wifi;
  std::string hostname;
  AccessPointSettings accessPoint;
  MoonrakerSettings moonraker;
  // The mode and manual speed here are the ones used at power-on.
  CoolingSettings cooling;
  // All fans always get the same speed.
  std::vector<FanPins> fans;
};

DeviceSettings defaultDeviceSettings();

// A name or IP address of at most kMaxMoonrakerHostLength characters. Empty is allowed: not set yet.
bool isValidMoonrakerHost(const std::string& host);
