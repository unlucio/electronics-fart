#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "cooling_policy.h"

struct FanReport {
  // Nothing when the fan has no tach pin.
  std::optional<int> rpm;
  bool stalled;
};

struct PrinterReport {
  // A good reading arrived at most kPrinterReadingMaxAgeMs ago.
  bool connected;
  // Nothing until the first good reading.
  std::optional<uint32_t> lastReadAgeSeconds;
  std::string error;
  std::vector<std::string> activeHeaterNames;
  std::vector<SensorReading> sensors;
  std::vector<std::string> availableSensorNames;
  // The name set in Fluidd or Mainsail. Empty when none is known.
  std::string name;
};

struct WifiReport {
  bool stationConnected;
  std::string stationSsid;
  std::string stationIp;
  // Live while connected, else what the last try heard. Nothing when the last try heard nothing.
  std::optional<int> stationRssi;
  // How the last home WiFi try ended. Empty before the first one ends.
  std::string stationLastTry;
  bool accessPointOn;
  std::string accessPointSsid;
  // The name made from the MAC, used when no name is saved.
  std::string accessPointDefaultSsid;
  std::string accessPointIp;
  int accessPointClients;
};

struct MqttReport {
  // A broker address is saved.
  bool on;
  bool connected;
  // Empty while connected or off.
  std::string error;
};

struct StatusReport {
  std::string firmwareVersion;
  uint32_t uptimeSeconds;
  FanMode mode;
  int manualPercent;
  CoolingDecision decision;
  std::vector<FanReport> fans;
  PrinterReport printer;
  WifiReport wifi;
  MqttReport mqtt;
};

// The JSON body of GET /api/status.
std::string encodeStatusReport(const StatusReport& report);
