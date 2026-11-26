#include <ArduinoJson.h>
#include <unity.h>

#include <string>

#include "mqtt_device.h"
#include "mqtt_discovery.h"
#include "mqtt_entities.h"
#include "mqtt_state.h"

namespace {

const MqttDevice kDevice{"electronics_fart_aabbccddeeff", "fan-box", "0.1.0"};

MqttLayout sampleLayout() { return {{true, false, true}, {"temperature_sensor Rockchip", "tmc2240 stepper_x"}}; }

const DiscoveryMessage* messageWithTopic(const std::vector<DiscoveryMessage>& messages, const std::string& topic) {
  for (const DiscoveryMessage& message : messages) {
    if (message.topic == topic) return &message;
  }
  return nullptr;
}

JsonDocument parsed(const std::string& text) {
  JsonDocument document;
  TEST_ASSERT_FALSE(deserializeJson(document, text));
  return document;
}

std::string longName(char letter) { return std::string(64, letter); }

// PubSubClient needs room for a 5 byte header and the 2 byte topic length.
size_t mqttMessageBytes(const std::string& topic, const std::string& payload) { return 7 + topic.size() + payload.size(); }

}  // namespace

void setUp() {}
void tearDown() {}

void test_device_id_comes_from_the_mac() {
  TEST_ASSERT_EQUAL_STRING("electronics_fart_0a1b2c3d4e5f", mqttDeviceId({0x0a, 0x1b, 0x2c, 0x3d, 0x4e, 0x5f}).c_str());
}

void test_topics() {
  TEST_ASSERT_EQUAL_STRING("dev/state", mqttStateTopic("dev").c_str());
  TEST_ASSERT_EQUAL_STRING("dev/availability", mqttAvailabilityTopic("dev").c_str());
  TEST_ASSERT_EQUAL_STRING("homeassistant/+/dev/+/config", mqttDiscoveryFilter("dev").c_str());
}

void test_one_config_per_entity() {
  const std::vector<DiscoveryMessage> messages = discoveryMessages(kDevice, sampleLayout());
  // 4 cooling entities, 2 per tach fan, 1 per temperature.
  TEST_ASSERT_EQUAL(10, messages.size());
  TEST_ASSERT_NOT_NULL(messageWithTopic(messages, "homeassistant/sensor/electronics_fart_aabbccddeeff/fan_3_rpm/config"));
  TEST_ASSERT_NULL(messageWithTopic(messages, "homeassistant/sensor/electronics_fart_aabbccddeeff/fan_2_rpm/config"));
}

void test_temperature_config() {
  const std::vector<DiscoveryMessage> messages = discoveryMessages(kDevice, sampleLayout());
  const DiscoveryMessage* message = messageWithTopic(
      messages, "homeassistant/sensor/electronics_fart_aabbccddeeff/temp_temperature_sensor_rockchip/config");
  TEST_ASSERT_NOT_NULL(message);
  const JsonDocument config = parsed(message->payload);
  TEST_ASSERT_EQUAL_STRING("temperature_sensor Rockchip", config["name"]);
  TEST_ASSERT_EQUAL_STRING("electronics_fart_aabbccddeeff_temp_temperature_sensor_rockchip", config["uniq_id"]);
  TEST_ASSERT_EQUAL_STRING("electronics_fart_aabbccddeeff/state", config["stat_t"]);
  TEST_ASSERT_EQUAL_STRING("{{ value_json.temp_temperature_sensor_rockchip }}", config["val_tpl"]);
  TEST_ASSERT_EQUAL_STRING("electronics_fart_aabbccddeeff/availability", config["avty_t"]);
  TEST_ASSERT_EQUAL_STRING("\xc2\xb0" "C", config["unit_of_meas"]);
  TEST_ASSERT_EQUAL_STRING("temperature", config["dev_cla"]);
  TEST_ASSERT_EQUAL_STRING("measurement", config["stat_cla"]);
  TEST_ASSERT_EQUAL(1, config["suggested_display_precision"].as<int>());
  TEST_ASSERT_EQUAL_STRING("electronics_fart_aabbccddeeff", config["dev"]["ids"][0]);
  TEST_ASSERT_EQUAL_STRING("fan-box", config["dev"]["name"]);
  TEST_ASSERT_EQUAL_STRING("Electronics fart", config["dev"]["mdl"]);
  TEST_ASSERT_EQUAL_STRING("0.1.0", config["dev"]["sw"]);
}

void test_text_sensor_has_no_unit() {
  const std::vector<DiscoveryMessage> messages = discoveryMessages(kDevice, sampleLayout());
  const DiscoveryMessage* message =
      messageWithTopic(messages, "homeassistant/sensor/electronics_fart_aabbccddeeff/reason/config");
  TEST_ASSERT_NOT_NULL(message);
  const JsonDocument config = parsed(message->payload);
  TEST_ASSERT_FALSE(config["unit_of_meas"].is<const char*>());
  TEST_ASSERT_FALSE(config["dev_cla"].is<const char*>());
  TEST_ASSERT_FALSE(config["stat_cla"].is<const char*>());
}

void test_binary_sensors() {
  const std::vector<DiscoveryMessage> messages = discoveryMessages(kDevice, sampleLayout());
  const DiscoveryMessage* printer =
      messageWithTopic(messages, "homeassistant/binary_sensor/electronics_fart_aabbccddeeff/printer/config");
  const DiscoveryMessage* stalled =
      messageWithTopic(messages, "homeassistant/binary_sensor/electronics_fart_aabbccddeeff/fan_1_stalled/config");
  TEST_ASSERT_NOT_NULL(printer);
  TEST_ASSERT_NOT_NULL(stalled);
  TEST_ASSERT_EQUAL_STRING("connectivity", parsed(printer->payload)["dev_cla"]);
  TEST_ASSERT_EQUAL_STRING("problem", parsed(stalled->payload)["dev_cla"]);
  TEST_ASSERT_EQUAL_STRING("Fan 1 stalled", parsed(stalled->payload)["name"]);
}

void test_temperature_keys_never_repeat() {
  const std::vector<std::string> keys = temperatureKeys({"A b", "a_b", "a-b"});
  TEST_ASSERT_EQUAL_STRING("temp_a_b", keys[0].c_str());
  TEST_ASSERT_EQUAL_STRING("temp_a_b_2", keys[1].c_str());
  TEST_ASSERT_EQUAL_STRING("temp_a_b_3", keys[2].c_str());
}

void test_state_has_every_key() {
  const MqttReading reading{35, FanMode::Auto, CoolingReason::TemperatureCurve, true,
                            {{900, false}, {std::nullopt, false}, {0, true}},
                            {{"tmc2240 stepper_x", 41.5f}, {"temperature_sensor Rockchip", std::nullopt}}};
  const std::string encoded = encodeMqttState(reading, sampleLayout());
  const JsonDocument state = parsed(encoded);
  TEST_ASSERT_EQUAL(35, state["duty_percent"].as<int>());
  TEST_ASSERT_EQUAL_STRING("auto", state["mode"]);
  TEST_ASSERT_EQUAL_STRING("temperature_curve", state["reason"]);
  TEST_ASSERT_EQUAL_STRING("ON", state["printer"]);
  TEST_ASSERT_EQUAL(900, state["fan_1_rpm"].as<int>());
  TEST_ASSERT_EQUAL_STRING("OFF", state["fan_1_stalled"]);
  TEST_ASSERT_FALSE(state["fan_2_rpm"].is<int>());
  TEST_ASSERT_TRUE(state["fan_2_rpm"].isNull());
  TEST_ASSERT_EQUAL(0, state["fan_3_rpm"].as<int>());
  TEST_ASSERT_EQUAL_STRING("ON", state["fan_3_stalled"]);
  TEST_ASSERT_EQUAL_FLOAT(41.5f, state["temp_tmc2240_stepper_x"].as<float>());
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"("temp_temperature_sensor_rockchip":null)"));
  TEST_ASSERT_EQUAL(10, state.as<JsonObjectConst>().size());
}

void test_state_before_any_reading() {
  const MqttReading reading{100, FanMode::Auto, CoolingReason::PrinterLost, false, {}, {}};
  const std::string encoded = encodeMqttState(reading, sampleLayout());
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"("fan_1_rpm":null,"fan_1_stalled":"OFF")"));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"("temp_tmc2240_stepper_x":null)"));
  TEST_ASSERT_EQUAL_STRING("OFF", parsed(encoded)["printer"]);
}

// Longest names, ten fans with tach and five temperatures: every message must still fit.
void test_biggest_messages_fit_the_buffer() {
  const MqttDevice device{"electronics_fart_aabbccddeeff", std::string(32, 'n'), "10.10.10"};
  const MqttLayout layout{std::vector<bool>(10, true),
                          {longName('a'), longName('b'), longName('c'), longName('d'), longName('e')}};
  for (const DiscoveryMessage& message : discoveryMessages(device, layout)) {
    TEST_ASSERT_LESS_OR_EQUAL(kMqttBufferBytes, mqttMessageBytes(message.topic, message.payload));
  }
  std::vector<MqttFanReading> fans(10, MqttFanReading{99999, true});
  std::vector<SensorReading> sensors;
  for (const std::string& name : layout.temperatureNames) sensors.push_back({name, -123.456f});
  const MqttReading reading{100, FanMode::Manual, CoolingReason::NoSensorReading, true, fans, sensors};
  const std::string state = encodeMqttState(reading, layout);
  TEST_ASSERT_LESS_OR_EQUAL(kMqttBufferBytes, mqttMessageBytes(mqttStateTopic(device.id), state));
}

void test_error_text() {
  TEST_ASSERT_EQUAL_STRING("wrong user or password", mqttErrorText(4).c_str());
  TEST_ASSERT_EQUAL_STRING("could not reach the broker", mqttErrorText(-2).c_str());
  TEST_ASSERT_EQUAL_STRING("", mqttErrorText(0).c_str());
  TEST_ASSERT_EQUAL_STRING("broker error 9", mqttErrorText(9).c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_device_id_comes_from_the_mac);
  RUN_TEST(test_topics);
  RUN_TEST(test_one_config_per_entity);
  RUN_TEST(test_temperature_config);
  RUN_TEST(test_text_sensor_has_no_unit);
  RUN_TEST(test_binary_sensors);
  RUN_TEST(test_temperature_keys_never_repeat);
  RUN_TEST(test_state_has_every_key);
  RUN_TEST(test_state_before_any_reading);
  RUN_TEST(test_biggest_messages_fit_the_buffer);
  RUN_TEST(test_error_text);
  return UNITY_END();
}
