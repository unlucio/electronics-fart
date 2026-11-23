#include "api_answers.h"

#include <ArduinoJson.h>

#include "cooling_names.h"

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

std::string printerSensorsBody(const std::vector<std::string>& sensorNames, const std::vector<WatchedSensor>& suggested) {
  JsonDocument document;
  JsonArray list = document["sensors"].to<JsonArray>();
  for (const std::string& name : sensorNames) list.add(name);
  JsonArray suggestions = document["suggested"].to<JsonArray>();
  for (const WatchedSensor& sensor : suggested) {
    JsonObject entry = suggestions.add<JsonObject>();
    entry["name"] = sensor.objectName;
    entry["start_celsius"] = sensor.curve.startCelsius;
    entry["full_celsius"] = sensor.curve.fullCelsius;
  }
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
