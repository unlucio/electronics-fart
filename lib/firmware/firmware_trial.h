#pragma once

#include <cstdint>

// A new firmware runs on trial: until it passes, any restart boots the previous firmware.

enum class TrialVerdict { Waiting, Passed, Failed };

struct TrialProgress {
  uint32_t uptimeMs;
  // A good read from the printer, or no printer set.
  bool printerReached;
};

TrialVerdict judgeTrial(const TrialProgress& progress);
// The loop task serves the page and the upload: once stuck, it never comes back on its own.
bool isLoopStuck(uint32_t loopIdleMs);
