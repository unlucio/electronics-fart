#pragma once

#include <functional>
#include <string>
#include <vector>

#include "device_settings.h"
#include "mqtt_state.h"
#include "status_report.h"

// Sends the readings to an MQTT broker for Home Assistant, in its own task. Send only: the one
// subscription is to this device's own discovery configs, to remove the ones no longer used.

using MqttReadingSource = std::function<MqttReading()>;

// The device name and the fans are fixed until the next restart.
void beginMqttLink(const std::string& deviceName, const std::vector<bool>& fanHasTach,
                   const MqttReadingSource& readingSource);
// An empty host turns MQTT off.
void setMqttTarget(const MqttSettings& broker, const std::vector<std::string>& temperatureNames);
MqttReport mqttReport();
// Tries a broker with a short connection of its own, the live link stays as it is. Answers the
// error, empty when the broker took the login. Slow: holds the caller up to about 8 seconds,
// longer for a name that does not resolve.
std::string testMqttBroker(const MqttSettings& broker);
