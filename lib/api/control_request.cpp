#include "control_request.h"

#include <ArduinoJson.h>

#include "cooling_names.h"

namespace {

ControlRequestResult rejected(const char* error, FanMode mode, int manualPercent) {
  return {false, error, mode, manualPercent};
}

}  // namespace

ControlRequestResult applyControlRequest(FanMode currentMode, int currentManualPercent, const std::string& bodyJson) {
  JsonDocument document;
  if (deserializeJson(document, bodyJson)) return rejected("body is not JSON", currentMode, currentManualPercent);
  if (!document.is<JsonObjectConst>()) return rejected("body must be a JSON object", currentMode, currentManualPercent);

  JsonVariantConst modeField = document["mode"];
  JsonVariantConst percentField = document["manual_percent"];
  const auto parsedMode = modeField.is<const char*>() ? parseFanMode(modeField.as<const char*>()) : std::nullopt;
  if (!modeField.isNull() && !parsedMode)
    return rejected("mode must be off, manual, heater or auto", currentMode, currentManualPercent);

  const bool percentValid = percentField.is<int>() && percentField.as<int>() >= 0 && percentField.as<int>() <= 100;
  if (!percentField.isNull() && !percentValid)
    return rejected("manual_percent must be a whole number 0 to 100", currentMode, currentManualPercent);

  const FanMode mode = parsedMode.value_or(currentMode);
  const int manualPercent = percentField.isNull() ? currentManualPercent : percentField.as<int>();
  return {true, "", mode, manualPercent};
}
