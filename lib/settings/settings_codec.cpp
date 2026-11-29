#include "settings_codec.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cmath>

#include "cooling_names.h"

namespace {

constexpr size_t kMaxSsidLength = 32;
constexpr size_t kMinPasswordLength = 8;
constexpr size_t kMaxPassphraseLength = 63;
// WPA also takes the raw key: exactly 64 hex digits.
constexpr size_t kRawKeyLength = 64;
constexpr size_t kMaxHostnameLength = 32;
// Longer than any mode or board LED name.
constexpr size_t kMaxChoiceNameLength = 16;

// Every reader below returns an error text when the field is invalid, and an empty text when it
// is fine. The optional readers leave target alone when the field is absent.

// JSON "\u0000" decodes to a NUL inside the text. Read as const char*, the text would end there and
// the rest would be dropped without a word.
std::string readText(JsonVariantConst field, const char* name, size_t maxLength, std::string& target) {
  if (field.isNull()) return "";
  if (!field.is<JsonString>()) return std::string(name) + " must be text";
  const JsonString json = field.as<JsonString>();
  const std::string text(json.c_str(), json.size());
  if (text.find('\0') != std::string::npos) return std::string(name) + " must not hold a NUL character";
  if (text.size() > maxLength) return std::string(name) + " is longer than " + std::to_string(maxLength);
  target = text;
  return "";
}

std::string readWholeNumber(JsonVariantConst field, const char* name, int minimum, int maximum, int& target) {
  if (field.isNull()) return "";
  if (!field.is<int>()) return std::string(name) + " must be a whole number";
  const int number = field.as<int>();
  if (number < minimum || number > maximum)
    return std::string(name) + " must be " + std::to_string(minimum) + " to " + std::to_string(maximum);
  target = number;
  return "";
}

std::string readFlag(JsonVariantConst field, const char* name, bool& target) {
  if (field.isNull()) return "";
  if (!field.is<bool>()) return std::string(name) + " must be true or false";
  target = field.as<bool>();
  return "";
}

// Required: a sensor entry is always sent whole.
std::string readCelsius(JsonVariantConst field, const char* name, float& target) {
  if (!field.is<float>()) return std::string(name) + " must be a number";
  // Too big for a float turns into infinity, which is saved as null and fails the next boot.
  const float celsius = field.as<float>();
  if (!std::isfinite(celsius)) return std::string(name) + " must be a number";
  target = celsius;
  return "";
}

bool isHostnameCharacter(char character) {
  return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '-';
}

std::string checkHostname(const std::string& hostname) {
  const bool shapeOk = !hostname.empty() && hostname.front() != '-' && hostname.back() != '-';
  if (shapeOk && std::all_of(hostname.begin(), hostname.end(), isHostnameCharacter)) return "";
  return "hostname must be lowercase letters, digits and inner hyphens";
}

bool isHexDigit(char character) {
  return (character >= '0' && character <= '9') || (character >= 'a' && character <= 'f') ||
         (character >= 'A' && character <= 'F');
}

std::string checkPassword(const std::string& password) {
  if (password.empty()) return "";
  const bool passphraseOk = password.size() >= kMinPasswordLength && password.size() <= kMaxPassphraseLength;
  if (passphraseOk) return "";
  if (password.size() == kRawKeyLength && std::all_of(password.begin(), password.end(), isHexDigit)) return "";
  return "wifi password must be empty, 8 to 63 characters, or 64 hex digits";
}

bool isControlCharacter(char character) {
  const auto byte = static_cast<unsigned char>(character);
  return byte < 0x20 || byte == 0x7f;
}

bool hasOuterSpace(const std::string& text) { return !text.empty() && (text.front() == ' ' || text.back() == ' '); }

bool isPrintableAscii(char character) { return character >= ' ' && character <= '~'; }

// WPA2 takes 8 to 63 printable ASCII characters. Phones turn other characters into other bytes,
// so they could not join.
std::string checkAccessPointPassword(const std::string& password) {
  const bool lengthOk = password.size() >= kMinPasswordLength && password.size() <= kMaxPassphraseLength;
  if (lengthOk && std::all_of(password.begin(), password.end(), isPrintableAscii)) return "";
  return "access_point password must be 8 to 63 characters: English letters, digits, spaces or symbols, no accents";
}

// Required: a static IP entry is always sent whole.
std::string readAddress(JsonVariantConst field, const char* name, Ipv4Address& target) {
  const std::string error = std::string(name) + " must be an IPv4 address like 192.0.2.10";
  if (!field.is<const char*>()) return error;
  const std::optional<Ipv4Address> address = parseIpv4(field.as<const char*>());
  if (!address) return error;
  target = *address;
  return "";
}

std::string readStaticIp(JsonVariantConst entry, StaticIp& target) {
  if (!entry.is<JsonObjectConst>()) return "wifi static_ip must be an object or null";
  const std::string errors[] = {
      readAddress(entry["ip"], "wifi static_ip ip", target.ip),
      readAddress(entry["gateway"], "wifi static_ip gateway", target.gateway),
      readAddress(entry["subnet"], "wifi static_ip subnet", target.subnet),
      readAddress(entry["dns"], "wifi static_ip dns", target.dns),
  };
  for (const std::string& error : errors) {
    if (!error.empty()) return error;
  }
  return checkStaticIp(target);
}

// Absent keeps the saved choice, null goes back to DHCP. isNull() alone is true for both.
std::string patchStaticIp(JsonVariantConst field, std::optional<StaticIp>& target) {
  if (field.isUnbound()) return "";
  if (field.isNull()) {
    target = std::nullopt;
    return "";
  }
  StaticIp staticIp{};
  const std::string error = readStaticIp(field, staticIp);
  if (error.empty()) target = staticIp;
  return error;
}

std::string patchWifi(JsonVariantConst wifi, WifiSettings& target) {
  if (wifi.isNull()) return "";
  if (!wifi.is<JsonObjectConst>()) return "wifi must be an object";
  const std::string ssidError = readText(wifi["ssid"], "wifi ssid", kMaxSsidLength, target.ssid);
  if (!ssidError.empty()) return ssidError;
  const std::string passwordError = readText(wifi["password"], "wifi password", kRawKeyLength, target.password);
  if (!passwordError.empty()) return passwordError;
  const std::string checkError = checkPassword(target.password);
  if (!checkError.empty()) return checkError;
  return patchStaticIp(wifi["static_ip"], target.staticIp);
}

std::string readAccessPointSsid(JsonVariantConst field, std::string& target) {
  const std::string error = readText(field, "access_point ssid", kMaxSsidLength, target);
  if (!error.empty()) return error;
  if (std::any_of(target.begin(), target.end(), isControlCharacter))
    return "access_point ssid must not hold tabs, line breaks or other control characters";
  // The page trims the name: a saved name with outer spaces would change on the next page save.
  if (hasOuterSpace(target)) return "access_point ssid must not start or end with a space";
  return "";
}

std::string readAccessPointPassword(JsonVariantConst field, std::string& target) {
  const std::string error = readText(field, "access_point password", kMaxPassphraseLength, target);
  if (!error.empty()) return error;
  return checkAccessPointPassword(target);
}

std::string patchAccessPoint(JsonVariantConst accessPoint, AccessPointSettings& target) {
  if (accessPoint.isNull()) return "";
  if (!accessPoint.is<JsonObjectConst>()) return "access_point must be an object";
  const std::string errors[] = {
      readAccessPointSsid(accessPoint["ssid"], target.ssid),
      readAccessPointPassword(accessPoint["password"], target.password),
      readFlag(accessPoint["always_on"], "access_point always_on", target.alwaysOn),
  };
  for (const std::string& error : errors) {
    if (!error.empty()) return error;
  }
  return "";
}

std::string patchHostname(JsonVariantConst hostname, std::string& target) {
  const std::string error = readText(hostname, "hostname", kMaxHostnameLength, target);
  if (!error.empty()) return error;
  return checkHostname(target);
}

std::string patchMoonraker(JsonVariantConst moonraker, MoonrakerSettings& target) {
  if (moonraker.isNull()) return "";
  if (!moonraker.is<JsonObjectConst>()) return "moonraker must be an object";
  const std::string hostError = readText(moonraker["host"], "moonraker host", kMaxMoonrakerHostLength, target.host);
  if (!hostError.empty()) return hostError;
  if (!isValidMoonrakerHost(target.host)) return "moonraker host must be a name or IP address";

  int port = target.port;
  const std::string portError = readWholeNumber(moonraker["port"], "moonraker port", 1, 65535, port);
  target.port = static_cast<uint16_t>(port);
  return portError;
}

std::string patchMqtt(JsonVariantConst mqtt, MqttSettings& target) {
  if (mqtt.isNull()) return "";
  if (!mqtt.is<JsonObjectConst>()) return "mqtt must be an object";
  const std::string hostError = readText(mqtt["host"], "mqtt host", kMaxMoonrakerHostLength, target.host);
  if (!hostError.empty()) return hostError;
  if (!isValidMoonrakerHost(target.host)) return "mqtt host must be a name or IP address";

  int port = target.port;
  const std::string errors[] = {
      readWholeNumber(mqtt["port"], "mqtt port", 1, 65535, port),
      readText(mqtt["user"], "mqtt user", kMaxMqttLoginLength, target.user),
      readText(mqtt["password"], "mqtt password", kMaxMqttLoginLength, target.password),
  };
  target.port = static_cast<uint16_t>(port);
  for (const std::string& error : errors) {
    if (!error.empty()) return error;
  }
  // MQTT sends a password only with a user: a stale one must not come back with the next user.
  if (target.user.empty()) target.password.clear();
  return "";
}

std::string readWatchedSensor(JsonVariantConst entry, WatchedSensor& target) {
  if (!entry.is<JsonObjectConst>()) return "each sensor must be an object";
  std::string name;
  const std::string nameError = readText(entry["name"], "sensor name", kMaxSensorNameLength, name);
  if (!nameError.empty()) return nameError;
  if (name.empty()) return "sensor name is missing";

  TemperatureCurve curve{};
  const std::string startError = readCelsius(entry["start_celsius"], "sensor start_celsius", curve.startCelsius);
  if (!startError.empty()) return startError;
  const std::string fullError = readCelsius(entry["full_celsius"], "sensor full_celsius", curve.fullCelsius);
  if (!fullError.empty()) return fullError;

  target = {name, curve};
  return "";
}

bool hasSensorNamed(const std::vector<WatchedSensor>& sensors, const std::string& name) {
  for (const WatchedSensor& sensor : sensors) {
    if (sensor.objectName == name) return true;
  }
  return false;
}

// Lists saved before the page offered each sensor once may hold one twice: the first one wins.
std::vector<WatchedSensor> withoutRepeatedSensors(const std::vector<WatchedSensor>& sensors) {
  std::vector<WatchedSensor> unique;
  for (const WatchedSensor& sensor : sensors) {
    if (!hasSensorNamed(unique, sensor.objectName)) unique.push_back(sensor);
  }
  return unique;
}

std::string patchWatchedSensors(JsonVariantConst sensors, std::vector<WatchedSensor>& target) {
  if (sensors.isNull()) return "";
  if (!sensors.is<JsonArrayConst>()) return "sensors must be a list";
  JsonArrayConst entries = sensors;

  std::vector<WatchedSensor> watchedSensors(entries.size());
  for (size_t index = 0; index < entries.size(); ++index) {
    const std::string error = readWatchedSensor(entries[index], watchedSensors[index]);
    if (!error.empty()) return error;
  }
  target = withoutRepeatedSensors(watchedSensors);
  return "";
}

std::string fanCapablePinsText() {
  const size_t pinCount = std::size(kFanCapablePins);
  std::string text = "GPIO " + std::to_string(kFanCapablePins[0]);
  for (size_t index = 1; index + 1 < pinCount; ++index) text += ", " + std::to_string(kFanCapablePins[index]);
  return text + " or " + std::to_string(kFanCapablePins[pinCount - 1]);
}

// Required: a fan entry is always sent whole.
std::string readPin(JsonVariantConst field, const char* name, uint8_t& target) {
  if (!field.is<int>()) return std::string(name) + " must be a whole number";
  const int pin = field.as<int>();
  if (pin < 0 || pin > 255 || !isFanCapablePin(static_cast<uint8_t>(pin))) return std::string(name) + " must be " + fanCapablePinsText();
  target = static_cast<uint8_t>(pin);
  return "";
}

std::string readTachPin(JsonVariantConst field, std::optional<uint8_t>& target) {
  if (field.isNull()) {
    target = std::nullopt;
    return "";
  }
  uint8_t pin = 0;
  const std::string error = readPin(field, "fan tach_pin", pin);
  if (error.empty()) target = pin;
  return error;
}

std::string readFanPins(JsonVariantConst entry, FanPins& target) {
  if (!entry.is<JsonObjectConst>()) return "each fan must be an object";
  const std::string pwmError = readPin(entry["pwm_pin"], "fan pwm_pin", target.pwmPin);
  if (!pwmError.empty()) return pwmError;
  return readTachPin(entry["tach_pin"], target.tachPin);
}

bool hasRepeatedPin(const std::vector<FanPins>& fans) {
  std::vector<uint8_t> pins;
  for (const FanPins& fan : fans) {
    pins.push_back(fan.pwmPin);
    if (fan.tachPin) pins.push_back(*fan.tachPin);
  }
  std::sort(pins.begin(), pins.end());
  return std::adjacent_find(pins.begin(), pins.end()) != pins.end();
}

std::string patchFans(JsonVariantConst fans, std::vector<FanPins>& target) {
  if (fans.isNull()) return "";
  if (!fans.is<JsonArrayConst>()) return "fans must be a list";
  JsonArrayConst entries = fans;
  if (entries.size() == 0 || entries.size() > kMaxFans) return "fans must list 1 to " + std::to_string(kMaxFans) + " fans";

  std::vector<FanPins> fanPins(entries.size(), FanPins{0, std::nullopt});
  for (size_t index = 0; index < entries.size(); ++index) {
    const std::string error = readFanPins(entries[index], fanPins[index]);
    if (!error.empty()) return error;
  }
  if (hasRepeatedPin(fanPins)) return "each fan pin can be used only once";
  target = fanPins;
  return "";
}

std::string patchMode(JsonVariantConst mode, FanMode& target) {
  std::string modeName = fanModeName(target);
  const std::string error = readText(mode, "mode", kMaxChoiceNameLength, modeName);
  if (!error.empty()) return error;
  const auto parsedMode = parseFanMode(modeName);
  if (!parsedMode) return "mode must be off, manual or auto";
  target = *parsedMode;
  return "";
}

std::string readChamberStart(JsonVariantConst field, float& target) {
  if (field.isNull()) return "";
  return readCelsius(field, "hot_chamber start_celsius", target);
}

// Firmware before the thermometer and heater split saved one "sensor" that did both jobs: it was
// checked as a heater and its temperature against start_celsius. Dropping it would reject the
// whole saved settings and boot on the defaults.
std::string readOldChamberSensor(JsonVariantConst hotChamber, HotChamberSettings& target) {
  const bool hasNewNames = !hotChamber["thermometer"].isNull() || !hotChamber["heater"].isNull();
  if (hasNewNames || hotChamber["sensor"].isNull()) return "";
  std::string sensorName;
  const std::string error = readText(hotChamber["sensor"], "hot_chamber sensor", kMaxSensorNameLength, sensorName);
  if (!error.empty()) return error;
  target.thermometerName = sensorName;
  target.heaterName = sensorName;
  return "";
}

std::string patchHotChamber(JsonVariantConst hotChamber, HotChamberSettings& target) {
  if (hotChamber.isNull()) return "";
  if (!hotChamber.is<JsonObjectConst>()) return "hot_chamber must be an object";
  const std::string errors[] = {
      readFlag(hotChamber["enabled"], "hot_chamber enabled", target.enabled),
      readText(hotChamber["thermometer"], "hot_chamber thermometer", kMaxSensorNameLength, target.thermometerName),
      readText(hotChamber["heater"], "hot_chamber heater", kMaxSensorNameLength, target.heaterName),
      readOldChamberSensor(hotChamber, target),
      readChamberStart(hotChamber["start_celsius"], target.startCelsius),
      readWholeNumber(hotChamber["percent"], "hot_chamber percent", 1, 100, target.percent),
  };
  for (const std::string& error : errors) {
    if (!error.empty()) return error;
  }
  if (target.enabled && target.thermometerName.empty() && target.heaterName.empty())
    return "hot_chamber needs a thermometer, a heater, or both";
  return "";
}

std::string patchCooling(JsonVariantConst cooling, CoolingSettings& target) {
  if (cooling.isNull()) return "";
  if (!cooling.is<JsonObjectConst>()) return "cooling must be an object";
  const std::string errors[] = {
      patchMode(cooling["mode"], target.mode),
      readWholeNumber(cooling["manual_percent"], "manual_percent", 0, 100, target.manualPercent),
      readWholeNumber(cooling["auto_start_percent"], "auto_start_percent", 1, 100, target.autoStartPercent),
      patchHotChamber(cooling["hot_chamber"], target.hotChamber),
      patchWatchedSensors(cooling["sensors"], target.watchedSensors),
  };
  for (const std::string& error : errors) {
    if (!error.empty()) return error;
  }
  return "";
}

const char* boardLedName(BoardLed led) {
  switch (led) {
    case BoardLed::Rgb: return "rgb";
    case BoardLed::Blue: return "blue";
    case BoardLed::None: return "none";
  }
  return "rgb";
}

std::optional<BoardLed> parseBoardLed(const std::string& name) {
  if (name == "rgb") return BoardLed::Rgb;
  if (name == "blue") return BoardLed::Blue;
  if (name == "none") return BoardLed::None;
  return std::nullopt;
}

std::string patchBoardLed(JsonVariantConst led, BoardLed& target) {
  std::string ledName = boardLedName(target);
  const std::string error = readText(led, "board_led", kMaxChoiceNameLength, ledName);
  if (!error.empty()) return error;
  const auto parsedLed = parseBoardLed(ledName);
  if (!parsedLed) return "board_led must be rgb, blue or none";
  target = *parsedLed;
  return "";
}

bool usesBlueLedPin(const FanPins& fan) { return fan.pwmPin == kBlueLedPin || fan.tachPin == kBlueLedPin; }

std::string checkBlueLedPin(const DeviceSettings& settings) {
  if (settings.boardLed != BoardLed::Blue) return "";
  if (std::none_of(settings.fans.begin(), settings.fans.end(), usesBlueLedPin)) return "";
  const std::string pin = "GPIO" + std::to_string(kBlueLedPin);
  return pin + " drives the blue board LED: pick another fan pin, or another board LED";
}

// Phones that know the home WiFi would try its password on a recovery network of the same name.
std::string checkNetworkNames(const DeviceSettings& settings) {
  if (settings.wifi.ssid.empty() || settings.accessPoint.ssid != settings.wifi.ssid) return "";
  return "access_point ssid must differ from the home wifi ssid";
}

std::string patchDevice(JsonObjectConst patch, DeviceSettings& target) {
  const std::string errors[] = {
      patchWifi(patch["wifi"], target.wifi),
      patchHostname(patch["hostname"], target.hostname),
      patchAccessPoint(patch["access_point"], target.accessPoint),
      patchMoonraker(patch["moonraker"], target.moonraker),
      patchMqtt(patch["mqtt"], target.mqtt),
      patchCooling(patch["cooling"], target.cooling),
      patchFans(patch["fans"], target.fans),
      patchBoardLed(patch["board_led"], target.boardLed),
  };
  for (const std::string& error : errors) {
    if (!error.empty()) return error;
  }
  const std::string crossErrors[] = {checkNetworkNames(target), checkBlueLedPin(target)};
  for (const std::string& error : crossErrors) {
    if (!error.empty()) return error;
  }
  return "";
}

bool restartNeeded(const DeviceSettings& before, const DeviceSettings& after) {
  return before.wifi.ssid != after.wifi.ssid || before.wifi.password != after.wifi.password ||
         before.wifi.staticIp != after.wifi.staticIp || before.hostname != after.hostname ||
         before.accessPoint != after.accessPoint || before.fans != after.fans || before.boardLed != after.boardLed;
}

void encodeStaticIp(JsonObject wifi, const std::optional<StaticIp>& staticIp) {
  if (!staticIp) {
    wifi["static_ip"] = nullptr;
    return;
  }
  JsonObject entry = wifi["static_ip"].to<JsonObject>();
  entry["ip"] = ipv4Text(staticIp->ip);
  entry["gateway"] = ipv4Text(staticIp->gateway);
  entry["subnet"] = ipv4Text(staticIp->subnet);
  entry["dns"] = ipv4Text(staticIp->dns);
}

void encodeWifi(JsonObject wifi, const WifiSettings& settings, SecretHandling secrets) {
  wifi["ssid"] = settings.ssid;
  encodeStaticIp(wifi, settings.staticIp);
  if (secrets == SecretHandling::Include) {
    wifi["password"] = settings.password;
    return;
  }
  wifi["password_set"] = !settings.password.empty();
}

void encodeAccessPoint(JsonObject accessPoint, const AccessPointSettings& settings, SecretHandling secrets) {
  accessPoint["ssid"] = settings.ssid;
  accessPoint["always_on"] = settings.alwaysOn;
  if (secrets == SecretHandling::Include) accessPoint["password"] = settings.password;
}

void encodeMqtt(JsonObject mqtt, const MqttSettings& settings, SecretHandling secrets) {
  mqtt["host"] = settings.host;
  mqtt["port"] = settings.port;
  mqtt["user"] = settings.user;
  if (secrets == SecretHandling::Include) {
    mqtt["password"] = settings.password;
    return;
  }
  mqtt["password_set"] = !settings.password.empty();
}

void encodeHotChamber(JsonObject hotChamber, const HotChamberSettings& settings) {
  hotChamber["enabled"] = settings.enabled;
  hotChamber["thermometer"] = settings.thermometerName;
  hotChamber["heater"] = settings.heaterName;
  hotChamber["start_celsius"] = settings.startCelsius;
  hotChamber["percent"] = settings.percent;
}

void encodeCooling(JsonObject cooling, const CoolingSettings& settings) {
  cooling["mode"] = fanModeName(settings.mode);
  cooling["manual_percent"] = settings.manualPercent;
  cooling["auto_start_percent"] = settings.autoStartPercent;
  encodeHotChamber(cooling["hot_chamber"].to<JsonObject>(), settings.hotChamber);
  JsonArray sensors = cooling["sensors"].to<JsonArray>();
  for (const WatchedSensor& watched : settings.watchedSensors) {
    JsonObject sensor = sensors.add<JsonObject>();
    sensor["name"] = watched.objectName;
    sensor["start_celsius"] = watched.curve.startCelsius;
    sensor["full_celsius"] = watched.curve.fullCelsius;
  }
}

void encodeFans(JsonArray fans, const std::vector<FanPins>& settings) {
  for (const FanPins& pins : settings) {
    JsonObject fan = fans.add<JsonObject>();
    fan["pwm_pin"] = static_cast<int>(pins.pwmPin);
    if (pins.tachPin) fan["tach_pin"] = static_cast<int>(*pins.tachPin);
    else fan["tach_pin"] = nullptr;
  }
}

}  // namespace

std::string encodeSettings(const DeviceSettings& settings, SecretHandling secrets) {
  JsonDocument document;
  encodeWifi(document["wifi"].to<JsonObject>(), settings.wifi, secrets);
  document["hostname"] = settings.hostname;
  encodeAccessPoint(document["access_point"].to<JsonObject>(), settings.accessPoint, secrets);
  JsonObject moonraker = document["moonraker"].to<JsonObject>();
  moonraker["host"] = settings.moonraker.host;
  moonraker["port"] = settings.moonraker.port;
  encodeMqtt(document["mqtt"].to<JsonObject>(), settings.mqtt, secrets);
  encodeCooling(document["cooling"].to<JsonObject>(), settings.cooling);
  encodeFans(document["fans"].to<JsonArray>(), settings.fans);
  document["board_led"] = boardLedName(settings.boardLed);

  std::string encoded;
  serializeJson(document, encoded);
  return encoded;
}

SettingsPatchResult applySettingsPatch(const DeviceSettings& current, const std::string& patchJson) {
  JsonDocument document;
  if (deserializeJson(document, patchJson)) return {false, "body is not JSON", current, false};
  if (!document.is<JsonObjectConst>()) return {false, "body must be a JSON object", current, false};

  DeviceSettings patched = current;
  const std::string error = patchDevice(document.as<JsonObjectConst>(), patched);
  if (!error.empty()) return {false, error, current, false};
  return {true, "", patched, restartNeeded(current, patched)};
}

MqttTestResult readMqttTest(const MqttSettings& saved, const std::string& brokerJson) {
  JsonDocument document;
  if (deserializeJson(document, brokerJson)) return {false, "body is not JSON", saved};
  if (!document.is<JsonObjectConst>()) return {false, "body must be a JSON object", saved};

  MqttSettings broker = saved;
  const std::string error = patchMqtt(document.as<JsonObjectConst>(), broker);
  if (!error.empty()) return {false, error, saved};
  if (broker.host.empty()) return {false, "type the broker address first", saved};
  return {true, "", broker};
}
