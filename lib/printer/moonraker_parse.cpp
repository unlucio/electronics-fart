#include "moonraker_parse.h"

#include <ArduinoJson.h>

namespace {

std::optional<JsonObjectConst> queryStatus(const JsonDocument& document) {
  JsonObjectConst status = document["result"]["status"];
  if (status.isNull()) return std::nullopt;
  return status;
}

void appendNames(std::vector<std::string>& names, JsonArrayConst source) {
  for (JsonVariantConst name : source) {
    if (name.is<const char*>()) names.emplace_back(name.as<const char*>());
  }
}

bool isHeaterActive(JsonObjectConst status, const std::string& heaterName) {
  JsonVariantConst target = status[heaterName]["target"];
  return target.is<float>() && target.as<float>() > 0.0f;
}

SensorReading readSensor(JsonObjectConst status, const std::string& sensorName) {
  JsonVariantConst temperature = status[sensorName]["temperature"];
  if (!temperature.is<float>()) return {sensorName, std::nullopt};
  return {sensorName, temperature.as<float>()};
}

std::string textOrEmpty(JsonVariantConst field) { return field.is<const char*>() ? field.as<const char*>() : ""; }

std::string klipperState(JsonObjectConst status) { return textOrEmpty(status["webhooks"]["state"]); }

}  // namespace

std::optional<PrinterCatalog> parsePrinterCatalog(const std::string& responseBody) {
  JsonDocument document;
  if (deserializeJson(document, responseBody)) return std::nullopt;
  const auto status = queryStatus(document);
  if (!status) return std::nullopt;

  PrinterCatalog catalog;
  catalog.klipperState = klipperState(*status);
  // Klipper in error or startup may not have its heaters object yet.
  if (catalog.klipperState != kKlipperReady) return catalog;

  JsonObjectConst heaters = (*status)["heaters"];
  if (heaters.isNull()) return std::nullopt;

  appendNames(catalog.heaterNames, heaters["available_heaters"]);
  appendNames(catalog.sensorNames, heaters["available_sensors"]);
  appendNames(catalog.sensorNames, heaters["available_monitors"]);
  return catalog;
}

std::optional<PrinterStatus> parsePrinterStatus(const std::string& responseBody,
                                                const std::vector<std::string>& heaterNames,
                                                const std::vector<std::string>& sensorNames) {
  JsonDocument document;
  if (deserializeJson(document, responseBody)) return std::nullopt;
  const auto status = queryStatus(document);
  if (!status) return std::nullopt;

  PrinterStatus printerStatus;
  printerStatus.klipperState = klipperState(*status);
  for (const std::string& heaterName : heaterNames) {
    if (isHeaterActive(*status, heaterName)) printerStatus.activeHeaterNames.push_back(heaterName);
  }
  for (const std::string& sensorName : sensorNames) printerStatus.sensors.push_back(readSensor(*status, sensorName));
  return printerStatus;
}

std::string klipperNotReadyError(const std::string& klipperState) {
  return "klipper not ready: " + (klipperState.empty() ? std::string("unknown") : klipperState);
}

std::optional<std::string> parseDatabaseText(const std::string& responseBody) {
  JsonDocument document;
  if (deserializeJson(document, responseBody)) return std::nullopt;
  JsonVariantConst value = document["result"]["value"];
  if (!value.is<const char*>()) return std::nullopt;
  const std::string text = value.as<const char*>();
  if (text.empty()) return std::nullopt;
  return text;
}

JsonDocument configSensorsFilter() {
  JsonDocument filter;
  JsonObject section = filter["result"]["status"]["configfile"]["settings"]["*"].to<JsonObject>();
  section["sensor_type"] = true;
  section["sensor_mcu"] = true;
  return filter;
}

std::optional<std::vector<ConfigSensor>> parseConfigSensors(const JsonDocument& filteredAnswer) {
  const auto status = queryStatus(filteredAnswer);
  if (!status) return std::nullopt;
  JsonObjectConst sections = (*status)["configfile"]["settings"];
  if (sections.isNull()) return std::nullopt;

  std::vector<ConfigSensor> sensors;
  for (JsonPairConst section : sections) {
    const std::string sensorType = textOrEmpty(section.value()["sensor_type"]);
    if (sensorType.empty()) continue;
    sensors.push_back({section.key().c_str(), sensorType, textOrEmpty(section.value()["sensor_mcu"])});
  }
  return sensors;
}
