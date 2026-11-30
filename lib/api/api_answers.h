#pragma once

#include <optional>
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
std::string restartingBody();
std::string mqttTestPassedBody();
std::string printersFoundBody(const std::vector<FoundPrinter>& printers);
// heaterNames: the printer's heaters, offered as the Hot Chamber heater. suggested: sensors to
// propose, in the same shape as the settings' cooling sensors. templateName: the printer template
// they come from, nothing when they are guessed.
std::string printerSensorsBody(const std::vector<std::string>& sensorNames, const std::vector<std::string>& heaterNames,
                               const std::vector<WatchedSensor>& suggested,
                               const std::optional<std::string>& templateName);
// The pins offered for fans, from device_config.h.
std::string boardBody();
std::string wifiNetworksBody(const std::vector<WifiNetwork>& networks);
