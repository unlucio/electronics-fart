#pragma once

#include <cstdint>

// When to open the recovery WiFi network and when to try the home WiFi again.

// Home WiFi lost this long: the recovery network opens.
constexpr uint32_t kAccessPointDelayMs = 20000;
// While the recovery network is open and nobody uses it, the home WiFi is retried this often.
// Retrying hops channels and would kick out a connected phone, so it waits for an empty network.
constexpr uint32_t kStationRetryMs = 120000;

struct LinkInputs {
  bool ssidConfigured;
  bool stationConnected;
  int accessPointClients;
  uint32_t nowMs;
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

LinkState initialLinkState(uint32_t nowMs);
LinkStep stepLink(const LinkState& state, const LinkInputs& inputs);
