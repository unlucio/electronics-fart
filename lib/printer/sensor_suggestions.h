#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "cooling_policy.h"
#include "moonraker_parse.h"

// A handful to start from; the user adds more by hand.
constexpr size_t kMaxSuggestedSensors = 4;

// The printer sensors most likely to show how hot its electronics run, each with a starting
// curve: the host CPU, then the main board MCU, then the stepper drivers. At most maxSensors.
std::vector<WatchedSensor> suggestSensors(const std::vector<std::string>& sensorNames,
                                          const std::vector<ConfigSensor>& configSensors, size_t maxSensors);
