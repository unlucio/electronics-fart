#include "firmware_trial.h"

namespace {

constexpr uint32_t kTrialRunMs = 60000;
constexpr uint32_t kTrialDeadlineMs = 300000;
// Above the slowest loop handler (a printer sensor read, about 10 s) and a firmware upload.
constexpr uint32_t kLoopStuckMs = 60000;

}  // namespace

TrialVerdict judgeTrial(const TrialProgress& progress) {
  if (progress.uptimeMs < kTrialRunMs) return TrialVerdict::Waiting;
  if (progress.printerReached) return TrialVerdict::Passed;
  if (progress.uptimeMs < kTrialDeadlineMs) return TrialVerdict::Waiting;
  return TrialVerdict::Failed;
}

bool isLoopStuck(uint32_t loopIdleMs) { return loopIdleMs >= kLoopStuckMs; }
