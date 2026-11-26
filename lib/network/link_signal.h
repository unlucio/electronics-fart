#pragma once

#include <cstdint>

// What the board LED tells about the connections.
enum class LinkSignal { PoweredOn, RecoveryWaiting, RecoveryJoined, HomeWifi };

LinkSignal linkSignal(bool stationConnected, bool accessPointOn, int accessPointClients);

// A one-colour LED blinks instead: slow while waiting, fast with someone on the recovery network,
// solid on the home WiFi.
bool blueLedLit(LinkSignal signal, uint32_t nowMs);
