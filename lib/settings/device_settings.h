#pragma once

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "cooling_policy.h"
#include "device_config.h"
#include "static_ip.h"

constexpr size_t kMaxWatchedSensors = 4;
constexpr size_t kMaxSensorNameLength = 64;
// Each fan needs a PWM pin of its own, so the board's free pins are the only limit.
constexpr size_t kMaxFans = std::size(kFanCapablePins);
constexpr size_t kMaxMoonrakerHostLength = 64;
constexpr size_t kMaxMqttLoginLength = 64;

constexpr bool isFanCapablePin(uint8_t pin) {
  for (const uint8_t capablePin : kFanCapablePins) {
    if (pin == capablePin) return true;
  }
  return false;
}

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
  // Open from power-on, also while the home WiFi works.
  bool alwaysOn;
};

bool operator==(const AccessPointSettings& left, const AccessPointSettings& right);
bool operator!=(const AccessPointSettings& left, const AccessPointSettings& right);

struct MoonrakerSettings {
  // Empty until set in the portal: the device never guesses a printer address.
  std::string host;
  uint16_t port;
};

// The MQTT broker Home Assistant reads. Send only: the device listens to no command.
struct MqttSettings {
  // Empty means MQTT off.
  std::string host;
  uint16_t port;
  // Empty means no login. The password is sent only with a user.
  std::string user;
  std::string password;
};

bool operator==(const MqttSettings& left, const MqttSettings& right);
bool operator!=(const MqttSettings& left, const MqttSettings& right);

// One PWM output. Fans on a Y splitter share it and count as one fan.
struct FanPins {
  uint8_t pwmPin;
  // None when the tach wire is not connected: the fan then has no speed reading.
  std::optional<uint8_t> tachPin;
};

bool operator==(const FanPins& left, const FanPins& right);

// Which LED the board has for the connection signal.
enum class BoardLed { Rgb, Blue, None };

struct DeviceSettings {
  WifiSettings wifi;
  std::string hostname;
  AccessPointSettings accessPoint;
  MoonrakerSettings moonraker;
  MqttSettings mqtt;
  // The mode and manual speed here are the ones used at power-on.
  CoolingSettings cooling;
  // All fans always get the same speed.
  std::vector<FanPins> fans;
  BoardLed boardLed;
};

DeviceSettings defaultDeviceSettings();

// A name or IP address of at most kMaxMoonrakerHostLength characters. Empty is allowed: not set yet.
bool isValidMoonrakerHost(const std::string& host);
