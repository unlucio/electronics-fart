#include "status_report.h"

#include <ArduinoJson.h>

#include "cooling_names.h"

namespace {

void encodeFans(JsonArray fans, const std::vector<FanReport>& reports) {
  for (size_t index = 0; index < reports.size(); ++index) {
    JsonObject fan = fans.add<JsonObject>();
    fan["id"] = index + 1;
    if (reports[index].rpm) fan["rpm"] = *reports[index].rpm;
    else fan["rpm"] = nullptr;
    fan["stalled"] = reports[index].stalled;
  }
}

void encodeNames(JsonArray target, const std::vector<std::string>& names) {
  for (const std::string& name : names) target.add(name);
}

void encodeSensors(JsonArray target, const std::vector<SensorReading>& sensors) {
  for (const SensorReading& reading : sensors) {
    JsonObject sensor = target.add<JsonObject>();
    sensor["name"] = reading.objectName;
    if (reading.celsius) sensor["celsius"] = *reading.celsius;
    else sensor["celsius"] = nullptr;
  }
}

void encodePrinter(JsonObject printer, const PrinterReport& report) {
  if (report.name.empty()) printer["name"] = nullptr;
  else printer["name"] = report.name;
  printer["connected"] = report.connected;
  if (report.lastReadAgeSeconds) printer["last_read_age_s"] = *report.lastReadAgeSeconds;
  else printer["last_read_age_s"] = nullptr;
  printer["error"] = report.error;
  printer["heater_active"] = !report.activeHeaterNames.empty();
  encodeNames(printer["active_heaters"].to<JsonArray>(), report.activeHeaterNames);
  encodeSensors(printer["sensors"].to<JsonArray>(), report.sensors);
  encodeNames(printer["available_sensors"].to<JsonArray>(), report.availableSensorNames);
}

void encodeWifi(JsonObject wifi, const WifiReport& report) {
  JsonObject station = wifi["station"].to<JsonObject>();
  station["connected"] = report.stationConnected;
  station["ssid"] = report.stationSsid;
  station["ip"] = report.stationIp;
  if (report.stationRssi) station["rssi"] = *report.stationRssi;
  else station["rssi"] = nullptr;
  station["last_try"] = report.stationLastTry;

  JsonObject accessPoint = wifi["access_point"].to<JsonObject>();
  accessPoint["on"] = report.accessPointOn;
  accessPoint["ssid"] = report.accessPointSsid;
  accessPoint["default_ssid"] = report.accessPointDefaultSsid;
  accessPoint["ip"] = report.accessPointIp;
  accessPoint["clients"] = report.accessPointClients;
}

void encodeMqtt(JsonObject mqtt, const MqttReport& report) {
  mqtt["on"] = report.on;
  mqtt["connected"] = report.connected;
  mqtt["error"] = report.error;
}

}  // namespace

std::string encodeStatusReport(const StatusReport& report) {
  JsonDocument document;
  document["firmware"] = report.firmwareVersion;
  document["uptime_s"] = report.uptimeSeconds;
  document["mode"] = fanModeName(report.mode);
  document["manual_percent"] = report.manualPercent;
  document["duty_percent"] = report.decision.dutyPercent;
  document["reason"] = coolingReasonName(report.decision.reason);
  encodeFans(document["fans"].to<JsonArray>(), report.fans);
  encodePrinter(document["printer"].to<JsonObject>(), report.printer);
  encodeWifi(document["wifi"].to<JsonObject>(), report.wifi);
  encodeMqtt(document["mqtt"].to<JsonObject>(), report.mqtt);

  std::string encoded;
  serializeJson(document, encoded);
  return encoded;
}
