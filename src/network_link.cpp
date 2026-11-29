#include "network_link.h"

#include <Arduino.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <esp_mac.h>
#include <esp_wifi.h>

#include <atomic>
#include <optional>
#include <string>

#include "device_config.h"
#include "gateway_probe.h"
#include "home_wifi_try.h"
#include "link_policy.h"
#include "link_signal.h"
#include "status_led.h"

namespace {

constexpr uint16_t kDnsPort = 53;
constexpr uint32_t kHomeScanMsPerChannel = 300;
// ESP-IDF reports the end of every try it starts, but a begin() that fails at once starts none.
constexpr uint32_t kStationAttemptMaxMs = 20000;
constexpr uint8_t kDefaultRecoveryChannel = 1;
// A search of every channel takes the radio off the recovery channel for about a second, which a
// phone that is still joining can miss. So it waits this long between searches.
constexpr uint32_t kFullSearchGapMs = 10000;

struct HeardHomeWifi {
  uint8_t channel;
  int rssi;
};

struct HomeWifiHearing {
  // False when the scan could not run, for example while a try is still joining.
  bool listened;
  std::optional<HeardHomeWifi> heard;
};

DNSServer captiveDns;
WifiSettings homeWifi;
std::string accessPointSsid;
std::string accessPointPassword;
bool accessPointAlwaysOn = false;
LinkState linkState;
// Joined, and for a static address the gateway answered too.
bool stationUsable = false;
bool mdnsRunning = false;
// Written by the WiFi event task, read by the loop.
std::atomic<bool> stationAttemptEnded{false};
std::atomic<uint8_t> lastDisconnectReason{0};
bool stationAttemptRunning = false;
uint32_t stationAttemptStartedMs = 0;
uint32_t lastFullSearchMs = 0;
std::string lastTryText;
std::optional<int> heardRssi;
// The home WiFi's channel, 0 until it is heard or joined.
uint8_t homeChannel = 0;

// "electronics-fart-cc88": the last two MAC bytes tell devices apart.
std::string makeAccessPointSsid() {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char ssid[32];
  snprintf(ssid, sizeof(ssid), "electronics-fart-%02x%02x", mac[4], mac[5]);
  return ssid;
}

bool hasHomeWifi() { return !homeWifi.ssid.empty(); }

IPAddress asIpAddress(const Ipv4Address& address) { return IPAddress(address[0], address[1], address[2], address[3]); }

// WiFi.config() must come before begin(): begin() keeps DHCP off only when a static address is set.
void applyStaticIp(const StaticIp& staticIp) {
  const bool applied = WiFi.config(asIpAddress(staticIp.ip), asIpAddress(staticIp.gateway),
                                   asIpAddress(staticIp.subnet), asIpAddress(staticIp.dns));
  if (!applied) Serial.println("wifi: static ip did not apply, using DHCP");
}

// The channel is only where the search starts. Channel 0 searches every channel.
void startStationAttempt(uint8_t channel) {
  Serial.printf("wifi: connecting to %s\n", homeWifi.ssid.c_str());
  if (homeWifi.staticIp) applyStaticIp(*homeWifi.staticIp);
  stationAttemptEnded.store(false);
  stationAttemptRunning = true;
  stationAttemptStartedMs = millis();
  WiFi.begin(homeWifi.ssid.c_str(), homeWifi.password.c_str(), channel);
}

// Channel 0 listens on every channel. Holds the caller for up to kHomeScanMsPerChannel per channel.
HomeWifiHearing hearHomeWifi(uint8_t channel) {
  const int16_t count = WiFi.scanNetworks(false, false, false, kHomeScanMsPerChannel, channel, homeWifi.ssid.c_str());
  if (count < 0) return {false, std::nullopt};
  const std::optional<HeardHomeWifi> heard =
      count > 0 ? std::optional<HeardHomeWifi>({static_cast<uint8_t>(WiFi.channel(0)), static_cast<int>(WiFi.RSSI(0))})
                : std::nullopt;
  WiFi.scanDelete();
  return {true, heard};
}

void rememberHearing(const HomeWifiHearing& hearing) {
  if (!hearing.listened) return;
  heardRssi = hearing.heard ? std::optional<int>(hearing.heard->rssi) : std::nullopt;
  if (hearing.heard) homeChannel = hearing.heard->channel;
}

// A try that searches other channels takes the radio away from a phone on the recovery network.
// So the device first listens on the recovery network's own channel, which is the home WiFi's
// when it was known. It searches further only with nobody joined, and not often.
void retryHomeWifi() {
  // Joined, only the gateway is silent: a new try would only drop the link.
  if (WiFi.isConnected()) return;
  const uint8_t channel = static_cast<uint8_t>(WiFi.channel());
  const HomeWifiHearing hearing = hearHomeWifi(channel);
  rememberHearing(hearing);
  if (!hearing.listened) return;
  if (hearing.heard) {
    startStationAttempt(channel);
    return;
  }
  const uint32_t nowMs = millis();
  if (WiFi.softAPgetStationNum() > 0 || nowMs - lastFullSearchMs < kFullSearchGapMs) {
    lastTryText = "not heard on channel " + std::to_string(channel);
    return;
  }
  lastFullSearchMs = nowMs;
  startStationAttempt(0);
}

// Runs in the WiFi event task, so it only hands the reason to the loop.
void onStationDisconnected(arduino_event_id_t, arduino_event_info_t info) {
  const uint8_t reason = info.wifi_sta_disconnected.reason;
  // Our own disconnect(), before a try or for the recovery network: no try failed.
  if (reason == WIFI_REASON_ASSOC_LEAVE) return;
  lastDisconnectReason.store(reason);
  stationAttemptEnded.store(true);
}

void trackStationAttempt(uint32_t nowMs) {
  if (stationAttemptEnded.exchange(false)) {
    stationAttemptRunning = false;
    lastTryText = disconnectReasonText(lastDisconnectReason.load());
  }
  if (WiFi.isConnected()) {
    stationAttemptRunning = false;
    lastTryText = "joined";
    heardRssi = WiFi.RSSI();
    homeChannel = static_cast<uint8_t>(WiFi.channel());
  }
  if (stationAttemptRunning && nowMs - stationAttemptStartedMs >= kStationAttemptMaxMs) stationAttemptRunning = false;
}

// The ESP32-C3-Zero antenna fails at full transmit power: the home WiFi refuses to join and phones
// do not see the recovery network (HomeSpan issue 780, arduino-esp32 issue 6767). The ESP-IDF
// call is used because WiFi.setTxPower() refuses until a start event, which may not have arrived.
// It is applied again after every mode change, also the ones the core makes on its own.
void lowerTransmitPower() {
  if (esp_wifi_set_max_tx_power(WIFI_POWER_8_5dBm) != ESP_OK) Serial.println("wifi: transmit power not lowered");
}

void setWifiMode(wifi_mode_t mode) {
  if (!WiFi.mode(mode)) {
    Serial.println("wifi: mode did not change");
    return;
  }
  lowerTransmitPower();
}

wifi_mode_t bootWifiMode() {
  if (!hasHomeWifi()) return WIFI_AP;
  return accessPointAlwaysOn ? WIFI_AP_STA : WIFI_STA;
}

// On the home WiFi's channel, joining the home WiFi needs no channel change, which would drop a
// phone on the recovery network. Nobody is on it yet, so listening on every channel is fine.
uint8_t recoveryChannel() {
  if (!hasHomeWifi()) return kDefaultRecoveryChannel;
  if (homeChannel == 0) rememberHearing(hearHomeWifi(0));
  return homeChannel == 0 ? kDefaultRecoveryChannel : homeChannel;
}

// The core keeps scanning for a missing home network forever, and every scan hops channels and
// breaks the recovery network. So reconnecting is switched off while the recovery network is up,
// and retryHomeWifi() tries instead. Always on, it starts at power-on before the first home WiFi
// attempt, so there is nothing to cut.
void startAccessPoint() {
  WiFi.setAutoReconnect(false);
  setWifiMode(hasHomeWifi() ? WIFI_AP_STA : WIFI_AP);
  if (hasHomeWifi() && !accessPointAlwaysOn) WiFi.disconnect();
  if (!WiFi.softAP(accessPointSsid.c_str(), accessPointPassword.c_str(), recoveryChannel()))
    Serial.println("wifi: recovery network did not start");
  if (!WiFi.softAPConfig(asIpAddress(kRecoveryIp), asIpAddress(kRecoveryIp), asIpAddress(kRecoverySubnet)))
    Serial.println("wifi: recovery address not set, check kRecoveryIp and kRecoverySubnet (mask /24 to /28)");
  if (!captiveDns.start(kDnsPort, "*", WiFi.softAPIP())) Serial.println("dns: captive portal did not start");
  Serial.printf("wifi: recovery network %s open at %s\n", accessPointSsid.c_str(),
                WiFi.softAPIP().toString().c_str());
}

void stopAccessPoint() {
  captiveDns.stop();
  WiFi.softAPdisconnect(true);
  lowerTransmitPower();
  WiFi.setAutoReconnect(true);
  Serial.println("wifi: recovery network closed");
}

WifiNetwork heardNetwork(int index) {
  return {WiFi.SSID(index).c_str(), static_cast<int>(WiFi.RSSI(index)), WiFi.encryptionType(index) == WIFI_AUTH_OPEN};
}

// A static address that does not fit the network leaves the device joined but unreachable. It
// counts as not connected, so the recovery network still opens.
bool checkStationUsable(uint32_t nowMs) {
  if (!WiFi.isConnected()) {
    forgetGatewayAnswer();
    return false;
  }
  if (!homeWifi.staticIp) return true;
  probeGateway(nowMs);
  return gatewayAnswered();
}

void applyLinkActions(const LinkActions& actions) {
  if (actions.startAccessPoint) startAccessPoint();
  if (actions.stopAccessPoint) stopAccessPoint();
  if (actions.retryStation) retryHomeWifi();
}

// A scan cannot run while a try is joining. The next try comes kStationRetryMs later.
void stopStationAttempt() {
  if (!stationAttemptRunning || WiFi.isConnected()) return;
  WiFi.disconnect();
  stationAttemptRunning = false;
}

// Joined with a static address the gateway does not answer: the device cannot be reached.
std::string reportedLastTry() {
  if (WiFi.isConnected() && !stationUsable) return "joined, but the gateway does not answer";
  return lastTryText;
}

}  // namespace

void beginNetwork(const DeviceSettings& settings) {
  homeWifi = settings.wifi;
  if (homeWifi.staticIp) beginGatewayProbe(homeWifi.staticIp->gateway);
  accessPointSsid = settings.accessPoint.ssid.empty() ? makeAccessPointSsid() : settings.accessPoint.ssid;
  accessPointPassword = settings.accessPoint.password;
  accessPointAlwaysOn = settings.accessPoint.alwaysOn;
  showLinkSignal(LinkSignal::PoweredOn);

  // The settings live in our own storage, not in the WiFi driver's.
  WiFi.persistent(false);
  WiFi.onEvent(onStationDisconnected, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  // The core applies the hostname when the station starts, so it goes before mode().
  WiFi.setHostname(settings.hostname.c_str());
  setWifiMode(bootWifiMode());
  // Setting up the recovery network during the home WiFi handshake makes the handshake fail.
  if (accessPointAlwaysOn) startAccessPoint();
  if (hasHomeWifi()) startStationAttempt(0);
  linkState = initialLinkState(millis(), accessPointAlwaysOn);

  if (!MDNS.begin(settings.hostname.c_str())) {
    Serial.println("mdns: could not start");
    return;
  }
  mdnsRunning = true;
  MDNS.addService("http", "tcp", 80);
}

bool isMdnsRunning() { return mdnsRunning; }

void serviceNetwork() {
  const uint32_t nowMs = millis();
  trackStationAttempt(nowMs);
  stationUsable = checkStationUsable(nowMs);
  const int accessPointClients = linkState.accessPointOn ? WiFi.softAPgetStationNum() : 0;
  const LinkInputs inputs{hasHomeWifi(), stationUsable, stationAttemptRunning, accessPointClients, nowMs,
                          accessPointAlwaysOn};
  const LinkStep step = stepLink(linkState, inputs);
  linkState = step.state;
  applyLinkActions(step.actions);
  showLinkSignal(linkSignal(stationUsable, linkState.accessPointOn, accessPointClients));
  if (linkState.accessPointOn) captiveDns.processNextRequest();
}

WifiReport wifiReport() {
  return {stationUsable,
          homeWifi.ssid,
          stationUsable ? WiFi.localIP().toString().c_str() : "",
          WiFi.isConnected() ? std::optional<int>(WiFi.RSSI()) : heardRssi,
          reportedLastTry(),
          linkState.accessPointOn,
          accessPointSsid,
          makeAccessPointSsid(),
          linkState.accessPointOn ? WiFi.softAPIP().toString().c_str() : "",
          linkState.accessPointOn ? WiFi.softAPgetStationNum() : 0};
}

// The core turns the station on to scan. With only the recovery network up, it stays on after:
// switching it off again would drop the phone that asked for the scan.
std::optional<std::vector<WifiNetwork>> scanWifiNetworks() {
  stopStationAttempt();
  const int16_t count = WiFi.scanNetworks();
  lowerTransmitPower();
  if (count < 0) return std::nullopt;
  std::vector<WifiNetwork> heard;
  for (int16_t index = 0; index < count; ++index) heard.push_back(heardNetwork(index));
  WiFi.scanDelete();
  return listedNetworks(heard);
}
