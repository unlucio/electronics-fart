#pragma once

#include <string>
#include <vector>

// A WiFi network heard by a scan.
struct WifiNetwork {
  std::string ssid;
  // Signal strength in dBm: -50 is strong, -90 is weak.
  int rssi;
  // No password.
  bool open;
};

// One entry per network name, strongest first. A name heard from several access points keeps
// the strongest one. Hidden networks (no name) are left out.
std::vector<WifiNetwork> listedNetworks(const std::vector<WifiNetwork>& heard);
