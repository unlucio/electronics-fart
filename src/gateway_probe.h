#pragma once

#include <cstdint>

#include "static_ip.h"

// Joining a WiFi does not prove a static address fits that network. The gateway answering an ARP
// request does: every host on a subnet answers one, and none answers from outside it.

void beginGatewayProbe(const Ipv4Address& gateway);
// Call while joined. Asks again at most once a second until the gateway answers.
void probeGateway(uint32_t nowMs);
bool gatewayAnswered();
// Call when the station drops: the next join must prove itself again.
void forgetGatewayAnswer();
