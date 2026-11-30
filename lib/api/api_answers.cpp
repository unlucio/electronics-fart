#include "api_answers.h"

#include <ArduinoJson.h>

#include "cooling_names.h"
#include "device_config.h"

namespace {

std::string serialized(const JsonDocument& document) {
  std::string body;
  serializeJson(document, body);
  return body;
}

}  // namespace

std::string errorBody(const std::string& message) {
  JsonDocument document;
  document["error"] = message;
  return serialized(document);
}

std::string settingsSavedBody(bool restartNeeded) {
  JsonDocument document;
  document["saved"] = true;
  document["restarting"] = restartNeeded;
  return serialized(document);
}

std::string controlAcceptedBody(FanMode mode, int manualPercent) {
  JsonDocument document;
  document["mode"] = fanModeName(mode);
  document["manual_percent"] = manualPercent;
  return serialized(document);
}

std::string printersFoundBody(const std::vector<FoundPrinter>& printers) {
  JsonDocument document;
  JsonArray list = document["printers"].to<JsonArray>();
  for (const FoundPrinter& printer : printers) {
    JsonObject entry = list.add<JsonObject>();
    entry["name"] = printer.name;
    entry["model"] = printer.model;
    entry["host"] = printer.host;
    entry["port"] = printer.moonrakerPort;
  }
  return serialized(document);
}

std::string printerSensorsBody(const std::vector<std::string>& sensorNames, const std::vector<std::string>& heaterNames,
                               const std::vector<WatchedSensor>& suggested,
                               const std::optional<std::string>& templateName) {
  JsonDocument document;
  JsonArray list = document["sensors"].to<JsonArray>();
  for (const std::string& name : sensorNames) list.add(name);
  JsonArray heaters = document["heaters"].to<JsonArray>();
  for (const std::string& name : heaterNames) heaters.add(name);
  JsonArray suggestions = document["suggested"].to<JsonArray>();
  for (const WatchedSensor& sensor : suggested) {
    JsonObject entry = suggestions.add<JsonObject>();
    entry["name"] = sensor.objectName;
    entry["start_celsius"] = sensor.curve.startCelsius;
    entry["full_celsius"] = sensor.curve.fullCelsius;
  }
  if (templateName) document["template"] = *templateName;
  else document["template"] = nullptr;
  return serialized(document);
}

std::string boardBody() {
  JsonDocument document;
  JsonArray pins = document["fan_pins"].to<JsonArray>();
  for (const uint8_t pin : kFanCapablePins) pins.add(static_cast<int>(pin));
  return serialized(document);
}

std::string wifiNetworksBody(const std::vector<WifiNetwork>& networks) {
  JsonDocument document;
  JsonArray list = document["networks"].to<JsonArray>();
  for (const WifiNetwork& network : networks) {
    JsonObject entry = list.add<JsonObject>();
    entry["ssid"] = network.ssid;
    entry["rssi"] = network.rssi;
    entry["open"] = network.open;
  }
  return serialized(document);
}

std::string firmwareAcceptedBody() {
  JsonDocument document;
  document["updated"] = true;
  document["restarting"] = true;
  return serialized(document);
}

std::string restartingBody() {
  JsonDocument document;
  document["restarting"] = true;
  return serialized(document);
}

std::string mqttTestPassedBody() {
  JsonDocument document;
  document["connected"] = true;
  return serialized(document);
}
