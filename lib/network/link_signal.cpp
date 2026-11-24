#include "link_signal.h"

// Someone on the recovery network comes first: it stays open for them even once the home WiFi is back.
LinkSignal linkSignal(bool stationConnected, bool accessPointOn, int accessPointClients) {
  if (accessPointOn && accessPointClients > 0) return LinkSignal::RecoveryJoined;
  if (stationConnected) return LinkSignal::HomeWifi;
  if (accessPointOn) return LinkSignal::RecoveryWaiting;
  return LinkSignal::PoweredOn;
}
