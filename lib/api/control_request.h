#pragma once

#include <string>

#include "cooling_policy.h"

// Body of POST /api/control: {"mode": "manual", "manual_percent": 70}. Both fields optional.
// It changes the running mode only; the power-on mode stays in the settings.
struct ControlRequestResult {
  bool accepted;
  std::string error;
  FanMode mode;
  int manualPercent;
};

ControlRequestResult applyControlRequest(FanMode currentMode, int currentManualPercent, const std::string& bodyJson);
