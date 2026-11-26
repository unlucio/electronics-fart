#include "link_signal.h"

namespace {

constexpr uint32_t kSlowBlinkMs = 1000;
constexpr uint32_t kFastBlinkMs = 200;

bool blinkLit(uint32_t nowMs, uint32_t periodMs) { return nowMs % periodMs < periodMs / 2; }

}  // namespace

// Someone on the recovery network comes first: it stays open for them even once the home WiFi is back.
LinkSignal linkSignal(bool stationConnected, bool accessPointOn, int accessPointClients) {
  if (accessPointOn && accessPointClients > 0) return LinkSignal::RecoveryJoined;
  if (stationConnected) return LinkSignal::HomeWifi;
  if (accessPointOn) return LinkSignal::RecoveryWaiting;
  return LinkSignal::PoweredOn;
}

bool blueLedLit(LinkSignal signal, uint32_t nowMs) {
  switch (signal) {
    case LinkSignal::HomeWifi: return true;
    case LinkSignal::RecoveryJoined: return blinkLit(nowMs, kFastBlinkMs);
    case LinkSignal::PoweredOn:
    case LinkSignal::RecoveryWaiting: return blinkLit(nowMs, kSlowBlinkMs);
  }
  return true;
}
