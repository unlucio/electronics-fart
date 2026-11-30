#pragma once

#include <string>

#include "firmware_trial.h"

// The two app slots: the running firmware and the previous one. Use from the loop task only, so
// these never race the upload's own writes to the boot choice.

// Call once in setup(). Learns whether this firmware is on its first run after an update.
void beginFirmwareTrial();
bool isFirmwareOnTrial();
// Keeps this firmware once it passes; boots the previous one once it fails.
void serviceFirmwareTrial(const TrialProgress& progress);
// Sets the previous firmware to boot at the next restart. Outside a trial it then runs its own
// trial. Answers why not, or "" once it is set.
std::string bootPreviousFirmware();
