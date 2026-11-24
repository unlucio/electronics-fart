#pragma once

#include <optional>
#include <string>
#include <vector>

#include "cooling_policy.h"

// A printer model from kPrinterTemplates in device_config.h, with its sensors and curves.
struct MatchedTemplate {
  std::string name;
  std::vector<WatchedSensor> sensors;
};

// The first template whose sensors the printer all has. Nothing when none fits.
std::optional<MatchedTemplate> matchPrinterTemplate(const std::vector<std::string>& sensorNames);
