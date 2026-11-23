#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "device_settings.h"

// PWM output and tach input for the fans. All fans always get the same speed.
// Must be called once, with at most kMaxFans fans.
void beginFans(const std::vector<FanPins>& fans);
void setFansDutyPercent(int dutyPercent);
// Tach pulses counted since the last call. Nothing when the fan has no tach pin.
std::optional<uint32_t> takeTachPulses(uint8_t fanIndex);
