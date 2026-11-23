#pragma once

#include <optional>
#include <vector>

#include "device_settings.h"
#include "status_report.h"
#include "wifi_networks.h"

// Home WiFi, the recovery network with its captive DNS, and mDNS (<hostname>.local).
void beginNetwork(const DeviceSettings& settings);
// Call on every loop pass.
void serviceNetwork();
WifiReport wifiReport();
// False when mDNS did not start: no <hostname>.local and no printer search.
bool isMdnsRunning();
// Holds the caller for about 4 seconds. Nothing when the scan fails, which happens while the
// device is joining a network.
std::optional<std::vector<WifiNetwork>> scanWifiNetworks();
