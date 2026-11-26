#include "mqtt_device.h"

#include <cstdio>

std::string mqttDeviceId(const std::array<uint8_t, 6>& mac) {
  char id[32];
  snprintf(id, sizeof(id), "electronics_fart_%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4],
           mac[5]);
  return id;
}

std::string mqttStateTopic(const std::string& deviceId) { return deviceId + "/state"; }

std::string mqttAvailabilityTopic(const std::string& deviceId) { return deviceId + "/availability"; }

std::string mqttDiscoveryFilter(const std::string& deviceId) { return "homeassistant/+/" + deviceId + "/+/config"; }

std::string mqttErrorText(int state) {
  switch (state) {
    case -4: return "the broker did not answer in time";
    case -3: return "the connection to the broker was lost";
    case -2: return "could not reach the broker";
    case -1: return "disconnected from the broker";
    case 0: return "";
    case 1: return "the broker does not speak MQTT 3.1.1";
    case 2: return "the broker refused the device id";
    case 3: return "the broker is not available";
    case 4: return "wrong user or password";
    case 5: return "the broker does not allow this user";
  }
  return "broker error " + std::to_string(state);
}
