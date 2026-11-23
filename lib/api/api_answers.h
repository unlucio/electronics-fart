#pragma once

#include <string>
#include <vector>

#include "cooling_policy.h"
#include "printer_discovery.h"
#include "wifi_networks.h"

// Small JSON bodies the API answers with.
std::string errorBody(const std::string& message);
std::string settingsSavedBody(bool restartNeeded);
std::string controlAcceptedBody(FanMode mode, int manualPercent);
std::string firmwareAcceptedBody();
std::string printersFoundBody(const std::vector<FoundPrinter>& printers);
// suggested: sensors to propose, in the same shape as the settings' cooling sensors.
std::string printerSensorsBody(const std::vector<std::string>& sensorNames, const std::vector<WatchedSensor>& suggested);
std::string wifiNetworksBody(const std::vector<WifiNetwork>& networks);
