#include "printer_templates.h"

#include <algorithm>

#include "device_config.h"
#include "device_settings.h"

namespace {

constexpr bool isTemplateValid(const PrinterTemplate& printerTemplate) {
  if (printerTemplate.sensorCount == 0 || printerTemplate.sensorCount > kMaxWatchedSensors) return false;
  for (size_t index = 0; index < printerTemplate.sensorCount; ++index) {
    const TemplateSensor& sensor = printerTemplate.sensors[index];
    if (sensor.startCelsius >= sensor.fullCelsius) return false;
  }
  return true;
}

constexpr bool areTemplatesValid() {
  for (const PrinterTemplate& printerTemplate : kPrinterTemplates) {
    if (!isTemplateValid(printerTemplate)) return false;
  }
  return true;
}

static_assert(areTemplatesValid(),
              "each printer template in device_config.h needs 1 to kMaxWatchedSensors sensors, start below full");

bool hasSensor(const std::vector<std::string>& sensorNames, const TemplateSensor& sensor) {
  return std::find(sensorNames.begin(), sensorNames.end(), sensor.name) != sensorNames.end();
}

bool fits(const PrinterTemplate& printerTemplate, const std::vector<std::string>& sensorNames) {
  for (size_t index = 0; index < printerTemplate.sensorCount; ++index) {
    if (!hasSensor(sensorNames, printerTemplate.sensors[index])) return false;
  }
  return true;
}

MatchedTemplate matchedFrom(const PrinterTemplate& printerTemplate) {
  MatchedTemplate matched{printerTemplate.name, {}};
  for (size_t index = 0; index < printerTemplate.sensorCount; ++index) {
    const TemplateSensor& sensor = printerTemplate.sensors[index];
    matched.sensors.push_back({sensor.name, {sensor.startCelsius, sensor.fullCelsius}});
  }
  return matched;
}

}  // namespace

std::optional<MatchedTemplate> matchPrinterTemplate(const std::vector<std::string>& sensorNames) {
  for (const PrinterTemplate& printerTemplate : kPrinterTemplates) {
    if (fits(printerTemplate, sensorNames)) return matchedFrom(printerTemplate);
  }
  return std::nullopt;
}
