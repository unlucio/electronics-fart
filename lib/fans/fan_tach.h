#pragma once

#include <cstdint>

// Noctua fans give two tach pulses per turn.
int rpmFromPulses(uint32_t pulses, uint32_t elapsedMs);

// A fan counts as stalled when it is driven at kStallCheckMinPercent or more and turns slower
// than kStallRpm for kStallDelayMs in a row. A missing tach wire also shows up as a stall.
constexpr int kStallCheckMinPercent = 20;
constexpr int kStallRpm = 100;
constexpr uint32_t kStallDelayMs = 10000;

struct StallWatch {
  bool slowSeen;
  uint32_t slowSinceMs;
  bool stalled;
};

StallWatch watchForStall(const StallWatch& watch, int dutyPercent, int rpm, uint32_t nowMs);

// LEDC duty counts for a percent. The full count means "always on" to the Arduino LEDC driver.
uint32_t dutyCounts(int dutyPercent, int resolutionBits);
