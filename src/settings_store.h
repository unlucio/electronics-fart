#pragma once

#include "device_settings.h"

// Settings in flash (NVS), stored as the same JSON the API uses, with the WiFi password.
DeviceSettings loadSettings();
bool saveSettings(const DeviceSettings& settings);
