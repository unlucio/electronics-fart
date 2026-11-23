#include "link_policy.h"

namespace {

constexpr LinkActions kNoActions{false, false, false};

LinkStep stepWithoutSsid(const LinkState& state) {
  if (state.accessPointOn) return {state, kNoActions};
  return {{true, state.disconnectedSinceMs, state.lastStationAttemptMs}, {true, false, false}};
}

LinkStep stepConnected(const LinkState& state, const LinkInputs& inputs) {
  const bool stopAccessPoint = state.accessPointOn && inputs.accessPointClients == 0;
  const bool accessPointOn = state.accessPointOn && !stopAccessPoint;
  return {{accessPointOn, inputs.nowMs, state.lastStationAttemptMs}, {false, stopAccessPoint, false}};
}

LinkStep stepWaitingForAccessPoint(const LinkState& state, const LinkInputs& inputs) {
  if (inputs.nowMs - state.disconnectedSinceMs < kAccessPointDelayMs) return {state, kNoActions};
  return {{true, state.disconnectedSinceMs, inputs.nowMs}, {true, false, false}};
}

LinkStep stepDisconnected(const LinkState& state, const LinkInputs& inputs) {
  if (!state.accessPointOn) return stepWaitingForAccessPoint(state, inputs);
  const bool retryDue = inputs.nowMs - state.lastStationAttemptMs >= kStationRetryMs;
  if (inputs.accessPointClients > 0 || !retryDue) return {state, kNoActions};
  return {{true, state.disconnectedSinceMs, inputs.nowMs}, {false, false, true}};
}

}  // namespace

LinkState initialLinkState(uint32_t nowMs) { return {false, nowMs, nowMs}; }

LinkStep stepLink(const LinkState& state, const LinkInputs& inputs) {
  if (!inputs.ssidConfigured) return stepWithoutSsid(state);
  if (inputs.stationConnected) return stepConnected(state, inputs);
  return stepDisconnected(state, inputs);
}
