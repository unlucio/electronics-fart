#pragma once

#include <cstdint>

// When to open the recovery WiFi network and when to try the home WiFi again.

// Home WiFi lost this long: the recovery network opens.
constexpr uint32_t kAccessPointDelayMs = 20000;
// While the recovery network is open, the home WiFi is tried again this long after the last try ended.
constexpr uint32_t kStationRetryMs = 2500;

struct LinkInputs {
  bool ssidConfigured;
  bool stationConnected;
  // A home WiFi try was started and has not ended yet.
  bool stationAttemptRunning;
  int accessPointClients;
  uint32_t nowMs;
  // The recovery network opens at once and never closes.
  bool accessPointAlwaysOn;
};

struct LinkState {
  bool accessPointOn;
  uint32_t disconnectedSinceMs;
  // When the last home WiFi try was last seen running.
  uint32_t lastStationAttemptMs;
};

struct LinkActions {
  bool startAccessPoint;
  bool stopAccessPoint;
  bool retryStation;
};

struct LinkStep {
  LinkState state;
  LinkActions actions;
};

LinkState initialLinkState(uint32_t nowMs, bool accessPointOn);
LinkStep stepLink(const LinkState& state, const LinkInputs& inputs);
