#include "mqtt_discovery.h"

#include <ArduinoJson.h>

#include "mqtt_entities.h"

namespace {

constexpr const char* kModelName = "Electronics fart";

void setIfGiven(JsonObject config, const char* field, const std::string& value) {
  if (!value.empty()) config[field] = value;
}

void encodeDevice(JsonObject target, const MqttDevice& device) {
  target["ids"].to<JsonArray>().add(device.id);
  target["name"] = device.name;
  target["mdl"] = kModelName;
  target["sw"] = device.firmwareVersion;
}

// The short field names are Home Assistant's own abbreviations.
std::string encodeConfig(const MqttDevice& device, const MqttEntity& entity) {
  JsonDocument document;
  JsonObject config = document.to<JsonObject>();
  config["name"] = entity.name;
  config["uniq_id"] = device.id + "_" + entity.key;
  config["stat_t"] = mqttStateTopic(device.id);
  config["val_tpl"] = "{{ value_json." + entity.key + " }}";
  config["avty_t"] = mqttAvailabilityTopic(device.id);
  setIfGiven(config, "unit_of_meas", entity.unit);
  setIfGiven(config, "dev_cla", entity.deviceClass);
  setIfGiven(config, "stat_cla", entity.stateClass);
  if (entity.displayPrecision) config["suggested_display_precision"] = *entity.displayPrecision;
  encodeDevice(config["dev"].to<JsonObject>(), device);
  std::string payload;
  serializeJson(document, payload);
  return payload;
}

std::string configTopic(const MqttDevice& device, const MqttEntity& entity) {
  return "homeassistant/" + entity.component + "/" + device.id + "/" + entity.key + "/config";
}

}  // namespace

std::vector<DiscoveryMessage> discoveryMessages(const MqttDevice& device, const MqttLayout& layout) {
  std::vector<DiscoveryMessage> messages;
  for (const MqttEntity& entity : mqttEntities(layout)) {
    messages.push_back({configTopic(device, entity), encodeConfig(device, entity)});
  }
  return messages;
}
