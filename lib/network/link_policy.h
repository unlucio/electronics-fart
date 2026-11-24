#pragma once

#include <cstdint>

// When to open the recovery WiFi network and when to try the home WiFi again.

// Home WiFi lost this long: the recovery network opens.
constexpr uint32_t kAccessPointDelayMs = 20000;
// While the recovery network is open and nobody has used it for this long, the home WiFi is retried.
// Retrying hops channels and would kick out a connected phone, so it waits for an empty network.
constexpr uint32_t kStationRetryMs = 30000;

struct LinkInputs {
  bool ssidConfigured;
  bool stationConnected;
  int accessPointClients;
  uint32_t nowMs;
  // The recovery network opens at once and never closes.
  bool accessPointAlwaysOn;
};

struct LinkState {
  bool accessPointOn;
  uint32_t disconnectedSinceMs;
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
