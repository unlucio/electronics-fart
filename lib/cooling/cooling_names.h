#pragma once

#include <optional>
#include <string>

#include "cooling_policy.h"

// The words the API and the saved settings use for modes and reasons.
const char* fanModeName(FanMode mode);
std::optional<FanMode> parseFanMode(const std::string& name);
const char* coolingReasonName(CoolingReason reason);
