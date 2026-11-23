#include "fan_tach.h"

#include <algorithm>

namespace {

constexpr uint32_t kPulsesPerTurn = 2;
constexpr uint64_t kMsPerMinute = 60000;

}  // namespace

int rpmFromPulses(uint32_t pulses, uint32_t elapsedMs) {
  if (elapsedMs == 0) return 0;
  return static_cast<int>(pulses * kMsPerMinute / (kPulsesPerTurn * elapsedMs));
}

StallWatch watchForStall(const StallWatch& watch, int dutyPercent, int rpm, uint32_t nowMs) {
  if (dutyPercent < kStallCheckMinPercent || rpm >= kStallRpm) return {false, 0, false};
  if (!watch.slowSeen) return {true, nowMs, false};
  return {true, watch.slowSinceMs, nowMs - watch.slowSinceMs >= kStallDelayMs};
}

uint32_t dutyCounts(int dutyPercent, int resolutionBits) {
  const uint32_t fullCount = (1u << resolutionBits) - 1;
  const int clampedPercent = std::clamp(dutyPercent, 0, 100);
  return (fullCount * static_cast<uint32_t>(clampedPercent) + 50) / 100;
}
