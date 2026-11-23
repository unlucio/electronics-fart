#include "gateway_probe.h"

#include <Arduino.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <lwip/etharp.h>
#include <lwip/tcpip.h>

#include <atomic>

namespace {

constexpr uint32_t kProbeIntervalMs = 1000;
// The key of the station interface the core creates with esp_netif_create_default_wifi_sta().
constexpr const char* kStationInterfaceKey = "WIFI_STA_DEF";

ip4_addr_t gatewayAddress;
// Set on the lwIP thread, read on the loop task.
std::atomic<bool> answered{false};
uint32_t lastProbeMs = 0;

// Runs on the lwIP thread: with core locking off, the ARP table must not be touched from another.
void askGatewayOnLwipThread(void* context) {
  struct netif* station = static_cast<struct netif*>(context);
  struct eth_addr* hardwareAddress = nullptr;
  const ip4_addr_t* tableAddress = nullptr;
  if (etharp_find_addr(station, &gatewayAddress, &hardwareAddress, &tableAddress) >= 0) {
    answered = true;
    return;
  }
  etharp_request(station, &gatewayAddress);
}

struct netif* stationNetif() {
  esp_netif_t* station = esp_netif_get_handle_from_ifkey(kStationInterfaceKey);
  if (station == nullptr) return nullptr;
  return static_cast<struct netif*>(esp_netif_get_netif_impl(station));
}

}  // namespace

void beginGatewayProbe(const Ipv4Address& gateway) {
  IP4_ADDR(&gatewayAddress, gateway[0], gateway[1], gateway[2], gateway[3]);
}

void probeGateway(uint32_t nowMs) {
  if (answered || nowMs - lastProbeMs < kProbeIntervalMs) return;
  lastProbeMs = nowMs;
  struct netif* station = stationNetif();
  if (station == nullptr) {
    Serial.println("wifi: no station interface to ask the gateway on");
    return;
  }
  if (tcpip_callback(askGatewayOnLwipThread, station) != ERR_OK) Serial.println("wifi: gateway check not queued");
}

bool gatewayAnswered() { return answered; }

void forgetGatewayAnswer() { answered = false; }
