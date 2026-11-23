#include "settings_store.h"

#include <Arduino.h>
#include <Preferences.h>

#include "settings_codec.h"

namespace {

constexpr const char* kNamespace = "fart";
constexpr const char* kSettingsKey = "settings";

}  // namespace

DeviceSettings loadSettings() {
  const DeviceSettings defaults = defaultDeviceSettings();
  Preferences preferences;
  // Opened for writing: a read-only open of a namespace never saved before fails and logs an error.
  if (!preferences.begin(kNamespace, false)) {
    Serial.println("settings: storage did not open, using defaults");
    return defaults;
  }
  const bool stored = preferences.isKey(kSettingsKey);
  const String storedJson = stored ? preferences.getString(kSettingsKey) : String();
  preferences.end();
  if (!stored) return defaults;

  const SettingsPatchResult loaded = applySettingsPatch(defaults, storedJson.c_str());
  if (loaded.accepted) return loaded.settings;
  Serial.printf("settings: stored settings rejected (%s), using defaults\n", loaded.error.c_str());
  return defaults;
}

bool saveSettings(const DeviceSettings& settings) {
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return false;
  const std::string encoded = encodeSettings(settings, SecretHandling::Include);
  const size_t written = preferences.putString(kSettingsKey, encoded.c_str());
  preferences.end();
  return written == encoded.size();
}
