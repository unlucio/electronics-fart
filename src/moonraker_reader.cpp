#include "moonraker_reader.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>

#include "moonraker_query.h"

namespace {

constexpr uint16_t kConnectTimeoutMs = 2000;
constexpr uint16_t kAnswerTimeoutMs = 3000;
// Moonraker's answer for a database key that was never written.
constexpr int kHttpNotFound = 404;

struct GetResult {
  // Empty when the answer is HTTP 200 and ready to read from the client.
  std::string error;
  int statusCode;
};

// The caller ends the client, whatever the result.
GetResult startGet(HTTPClient& http, const std::string& host, uint16_t port, const std::string& path) {
  if (!WiFi.isConnected()) return {"wifi not connected", HTTPC_ERROR_NOT_CONNECTED};
  http.setConnectTimeout(kConnectTimeoutMs);
  http.setTimeout(kAnswerTimeoutMs);
  if (!http.begin(host.c_str(), port, path.c_str())) return {"bad moonraker address", HTTPC_ERROR_CONNECTION_REFUSED};

  const int statusCode = http.GET();
  if (statusCode == HTTP_CODE_OK) return {"", statusCode};
  const String reason = statusCode < 0 ? HTTPClient::errorToString(statusCode) : String("HTTP ") + statusCode;
  return {reason.c_str(), statusCode};
}

}  // namespace

MoonrakerAnswer readMoonraker(const std::string& host, uint16_t port, const std::string& path) {
  HTTPClient http;
  const GetResult result = startGet(http, host, port, path);
  if (!result.error.empty()) {
    http.end();
    return {std::nullopt, result.error, result.statusCode};
  }
  const std::string body = http.getString().c_str();
  http.end();
  return {body, "", result.statusCode};
}

CatalogAnswer readPrinterCatalog(const std::string& host, uint16_t port) {
  const MoonrakerAnswer answer = readMoonraker(host, port, printerCatalogPath());
  if (!answer.body) return {std::nullopt, answer.error};
  const std::optional<PrinterCatalog> catalog = parsePrinterCatalog(*answer.body);
  if (!catalog) return {std::nullopt, "unexpected moonraker answer"};
  if (catalog->klipperState != kKlipperReady) return {std::nullopt, klipperNotReadyError(catalog->klipperState)};
  return {catalog, ""};
}

PrinterNameAnswer readPrinterName(const std::string& host, uint16_t port) {
  for (const std::string& path : printerNamePaths()) {
    const MoonrakerAnswer answer = readMoonraker(host, port, path);
    if (!answer.body && answer.statusCode != kHttpNotFound) return {false, ""};
    const std::optional<std::string> name = answer.body ? parseDatabaseText(*answer.body) : std::nullopt;
    if (name) return {true, *name};
  }
  return {true, ""};
}

ConfigSensorsAnswer readConfigSensors(const std::string& host, uint16_t port) {
  HTTPClient http;
  // HTTP 1.0 keeps the answer unchunked, so the JSON parser can read the raw stream.
  http.useHTTP10(true);
  const GetResult result = startGet(http, host, port, printerConfigPath());
  if (!result.error.empty()) {
    http.end();
    return {std::nullopt, result.error};
  }
  JsonDocument answer;
  const DeserializationError parseError =
      deserializeJson(answer, http.getStream(), DeserializationOption::Filter(configSensorsFilter()));
  http.end();
  if (parseError) return {std::nullopt, std::string("moonraker config answer: ") + parseError.c_str()};
  const std::optional<std::vector<ConfigSensor>> sensors = parseConfigSensors(answer);
  if (!sensors) return {std::nullopt, "unexpected moonraker config answer"};
  return {sensors, ""};
}
