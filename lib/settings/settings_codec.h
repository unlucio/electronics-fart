#pragma once

#include <string>

#include "device_settings.h"

enum class SecretHandling { Hide, Include };

// Hide gives the API view: "password_set" instead of the WiFi password, and no recovery network
// password. Include is for flash storage and for the backup download, GET /api/backup.
std::string encodeSettings(const DeviceSettings& settings, SecretHandling secrets);

struct SettingsPatchResult {
  bool accepted;
  std::string error;
  DeviceSettings settings;
  // WiFi (name, password, static IP), hostname, recovery network or fans changed: they only take
  // effect after a restart.
  bool restartNeeded;
};

// Applies the fields present in patchJson on top of current. Absent fields keep their value,
// "sensors" and "fans" replace the whole list, and "wifi.static_ip" null means DHCP. Any invalid field rejects the whole patch.
SettingsPatchResult applySettingsPatch(const DeviceSettings& current, const std::string& patchJson);
