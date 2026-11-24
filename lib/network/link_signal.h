#pragma once

// What the board's RGB LED tells about the connections.
enum class LinkSignal { PoweredOn, RecoveryWaiting, RecoveryJoined, HomeWifi };

LinkSignal linkSignal(bool stationConnected, bool accessPointOn, int accessPointClients);
