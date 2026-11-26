#include "mqtt_link.h"

#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <esp_mac.h>

#include <algorithm>
#include <array>
#include <mutex>
#include <optional>
#include <utility>

#include "mqtt_device.h"
#include "mqtt_discovery.h"

namespace {

constexpr uint32_t kCycleMs = 100;
constexpr uint32_t kTaskStackBytes = 8192;
constexpr uint32_t kRetryMs = 10000;
constexpr uint32_t kStateIntervalMs = 10000;
// How long a connect waits for the broker's answer. PubSubClient waits 15 s by default.
constexpr uint16_t kSocketTimeoutSeconds = 5;
// After a subscribe the broker sends back every retained config at once: a few cycles read them.
constexpr int kMaxPacketsPerCycle = 32;
constexpr const char* kSendFailed = "could not send to the broker";

struct MqttTarget {
  MqttSettings broker;
  std::vector<std::string> temperatureNames;
};

std::mutex mqttLock;
MqttTarget sharedTarget{{"", 1883, "", ""}, {}};
bool sharedConnected = false;
std::string sharedError = "not connected yet";
// False until the task runs: a failed start keeps its error in the report.
bool sharedLinkStarted = false;

// Set before the task starts, then only the task uses them.
MqttDevice device;
std::vector<bool> deviceFanHasTach;
MqttReadingSource readReading;
WiFiClient network;
PubSubClient client(network);
// PubSubClient keeps only a pointer to the host, so the text must outlive each connect.
std::string brokerHost;
std::vector<std::string> wantedConfigTopics;
std::vector<std::string> staleConfigTopics;

struct LinkState {
  MqttSettings broker;
  bool linkUp;
  std::vector<std::string> announcedNames;
  std::optional<uint32_t> lastTryMs;
  std::optional<uint32_t> lastStateMs;
};

LinkState freshState(const MqttSettings& broker) { return {broker, false, {}, std::nullopt, std::nullopt}; }

MqttTarget currentTarget() {
  std::lock_guard<std::mutex> guard(mqttLock);
  return sharedTarget;
}

void setReport(bool connected, const std::string& error) {
  std::lock_guard<std::mutex> guard(mqttLock);
  sharedConnected = connected;
  sharedError = error;
}

bool isDue(const std::optional<uint32_t>& lastMs, uint32_t intervalMs) {
  return !lastMs || millis() - *lastMs >= intervalMs;
}

bool contains(const std::vector<std::string>& topics, const std::string& topic) {
  return std::find(topics.begin(), topics.end(), topic) != topics.end();
}

bool publishRetained(const std::string& topic, const std::string& payload) {
  return client.publish(topic.c_str(), reinterpret_cast<const uint8_t*>(payload.data()), payload.size(), true);
}

// An empty retained message is how Home Assistant is told to remove an entity.
bool removeRetained(const std::string& topic) { return client.publish(topic.c_str(), nullptr, 0, true); }

// Runs inside client.loop(): the topic lives in the client's buffer, so it is copied, and
// nothing is sent from here.
void noteConfig(char* topic, uint8_t*, unsigned int length) {
  // An empty one is a config already removed.
  if (length == 0) return;
  const std::string configTopic(topic);
  if (contains(wantedConfigTopics, configTopic) || contains(staleConfigTopics, configTopic)) return;
  staleConfigTopics.push_back(configTopic);
}

bool removeStaleConfigs() {
  const std::vector<std::string> stale = std::move(staleConfigTopics);
  staleConfigTopics.clear();
  return std::all_of(stale.begin(), stale.end(), removeRetained);
}

bool readIncoming() {
  for (int packet = 0; packet < kMaxPacketsPerCycle; ++packet) {
    if (!client.loop()) return false;
    if (network.available() <= 0) break;
  }
  return true;
}

// Subscribing again makes the broker send every retained config of the device back, so the old
// ones are found.
bool announce(LinkState& state, const std::vector<std::string>& temperatureNames) {
  const std::vector<DiscoveryMessage> messages = discoveryMessages(device, {deviceFanHasTach, temperatureNames});
  wantedConfigTopics.clear();
  for (const DiscoveryMessage& message : messages) wantedConfigTopics.push_back(message.topic);
  for (const DiscoveryMessage& message : messages) {
    if (!publishRetained(message.topic, message.payload)) return false;
  }
  if (!client.subscribe(mqttDiscoveryFilter(device.id).c_str())) return false;
  state.announcedNames = temperatureNames;
  return true;
}

bool publishState(LinkState& state, const std::vector<std::string>& temperatureNames) {
  const std::string payload = encodeMqttState(readReading(), {deviceFanHasTach, temperatureNames});
  state.lastStateMs = millis();
  return client.publish(mqttStateTopic(device.id).c_str(), reinterpret_cast<const uint8_t*>(payload.data()),
                        payload.size(), false);
}

// The socket is closed without an MQTT disconnect, so the broker sends the "offline" will.
void dropLink(LinkState& state, const std::string& error) {
  network.stop();
  state.linkUp = false;
  state.lastTryMs = millis();
  setReport(false, error);
}

// A clean disconnect makes the broker skip the "offline" will, so it is sent here. If it does not
// go out, the link is going down anyway.
void stopLink(LinkState& state) {
  if (client.connected()) publishRetained(mqttAvailabilityTopic(device.id), kMqttOffline);
  client.disconnect();
  state.linkUp = false;
}

const char* loginUser(const MqttSettings& broker) { return broker.user.empty() ? nullptr : broker.user.c_str(); }

// No user means no password either: MQTT sends a password only with a user.
const char* loginPassword(const MqttSettings& broker) {
  return (broker.user.empty() || broker.password.empty()) ? nullptr : broker.password.c_str();
}

void connectBroker(LinkState& state, const MqttTarget& target) {
  state.lastTryMs = millis();
  brokerHost = target.broker.host;
  client.setServer(brokerHost.c_str(), target.broker.port);
  const char* user = loginUser(target.broker);
  const char* password = loginPassword(target.broker);
  const std::string availability = mqttAvailabilityTopic(device.id);
  if (!client.connect(device.id.c_str(), user, password, availability.c_str(), 0, true, kMqttOffline)) {
    setReport(false, mqttErrorText(client.state()));
    return;
  }
  state.linkUp = true;
  const bool sent = publishRetained(availability, kMqttOnline) && announce(state, target.temperatureNames) &&
                    publishState(state, target.temperatureNames);
  if (!sent) return dropLink(state, kSendFailed);
  setReport(true, "");
}

void serviceLink(LinkState& state, const MqttTarget& target) {
  if (!readIncoming()) return dropLink(state, mqttErrorText(client.state()));
  if (!removeStaleConfigs()) return dropLink(state, kSendFailed);
  const bool namesChanged = target.temperatureNames != state.announcedNames;
  if (namesChanged && !announce(state, target.temperatureNames)) return dropLink(state, kSendFailed);
  if (!isDue(state.lastStateMs, kStateIntervalMs)) return;
  if (!publishState(state, target.temperatureNames)) dropLink(state, kSendFailed);
}

void runCycle(LinkState& state) {
  const MqttTarget target = currentTarget();
  if (target.broker != state.broker) {
    stopLink(state);
    state = freshState(target.broker);
    setReport(false, "not connected yet");
  }
  if (target.broker.host.empty()) return;
  if (WiFi.status() != WL_CONNECTED) {
    if (state.linkUp) network.stop();
    state.linkUp = false;
    return setReport(false, "wifi not connected");
  }
  if (state.linkUp && !client.connected()) dropLink(state, mqttErrorText(client.state()));
  if (state.linkUp) return serviceLink(state, target);
  if (isDue(state.lastTryMs, kRetryMs)) connectBroker(state, target);
}

void linkForever(void*) {
  LinkState state = freshState({"", 0, "", ""});
  for (;;) {
    runCycle(state);
    vTaskDelay(pdMS_TO_TICKS(kCycleMs));
  }
}

std::optional<std::string> deviceIdFromMac() {
  std::array<uint8_t, 6> mac{};
  if (esp_read_mac(mac.data(), ESP_MAC_WIFI_STA) != ESP_OK) return std::nullopt;
  return mqttDeviceId(mac);
}

void markLinkStarted() {
  std::lock_guard<std::mutex> guard(mqttLock);
  sharedLinkStarted = true;
}

void failStart(const char* error) {
  setReport(false, error);
  Serial.printf("mqtt: %s, MQTT stays off\n", error);
}

}  // namespace

void beginMqttLink(const std::string& deviceName, const std::vector<bool>& fanHasTach,
                   const MqttReadingSource& readingSource) {
  const std::optional<std::string> deviceId = deviceIdFromMac();
  if (!deviceId) return failStart("could not read the MAC address");
  device = {*deviceId, deviceName, FIRMWARE_VERSION};
  deviceFanHasTach = fanHasTach;
  readReading = readingSource;
  client.setCallback(noteConfig);
  client.setSocketTimeout(kSocketTimeoutSeconds);
  if (!client.setBufferSize(kMqttBufferBytes)) return failStart("not enough memory for MQTT");
  if (xTaskCreate(linkForever, "mqtt", kTaskStackBytes, nullptr, 1, nullptr) != pdPASS) {
    return failStart("the MQTT task did not start");
  }
  markLinkStarted();
}

// A new broker is not connected yet: the report must not show the old one's state meanwhile.
void setMqttTarget(const MqttSettings& broker, const std::vector<std::string>& temperatureNames) {
  std::lock_guard<std::mutex> guard(mqttLock);
  if (sharedLinkStarted && broker != sharedTarget.broker) {
    sharedConnected = false;
    sharedError = "not connected yet";
  }
  sharedTarget = {broker, temperatureNames};
}

MqttReport mqttReport() {
  std::lock_guard<std::mutex> guard(mqttLock);
  const bool on = !sharedTarget.broker.host.empty();
  return {on, on && sharedConnected, on ? sharedError : ""};
}

// Its own client and client id: a second client with the live link's id makes the broker drop
// the live link.
std::string testMqttBroker(const MqttSettings& broker) {
  if (WiFi.status() != WL_CONNECTED) return "wifi not connected";
  const std::optional<std::string> deviceId = deviceIdFromMac();
  if (!deviceId) return "could not read the MAC address";
  WiFiClient testNetwork;
  PubSubClient testClient(testNetwork);
  // The constructor does not report a failed buffer malloc, and connect() writes to the buffer.
  if (!testClient.setBufferSize(MQTT_MAX_PACKET_SIZE)) return "not enough memory for MQTT";
  testClient.setServer(broker.host.c_str(), broker.port);
  testClient.setSocketTimeout(kSocketTimeoutSeconds);
  const std::string testId = *deviceId + "_test";
  if (!testClient.connect(testId.c_str(), loginUser(broker), loginPassword(broker))) {
    return mqttErrorText(testClient.state());
  }
  testClient.disconnect();
  return "";
}
