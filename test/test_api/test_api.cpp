#include <ArduinoJson.h>
#include <unity.h>

#include "api_answers.h"
#include "control_request.h"
#include "status_report.h"

namespace {

StatusReport sampleReport() {
  PrinterReport printer{true, 3u, "", {"heater_generic panda_breath"},
                        {{"temperature_sensor Rockchip", 51.5f}, {"tmc2240 stepper_x", std::nullopt}},
                        {"temperature_sensor Rockchip", "tmc2240 stepper_x"}, "Workshop U1"};
  WifiReport wifi{true, "home", "192.0.2.10", -60, "signal lost (code 200)", false, "fan box", "electronics-fart-cc88", "192.168.69.2", 0};
  return {FIRMWARE_VERSION, 42, FanMode::Auto, 50, {35, CoolingReason::TemperatureCurve, {true, false}},
          {{900, false}, {0, true}, {std::nullopt, false}}, printer, wifi, {true, false, "wrong user or password"}};
}

}  // namespace

void setUp() {}
void tearDown() {}

void test_status_report_fields() {
  const std::string encoded = encodeStatusReport(sampleReport());
  JsonDocument document;
  TEST_ASSERT_FALSE(deserializeJson(document, encoded));
  TEST_ASSERT_EQUAL_STRING("auto", document["mode"]);
  TEST_ASSERT_EQUAL(35, document["duty_percent"].as<int>());
  TEST_ASSERT_EQUAL_STRING("temperature_curve", document["reason"]);
  TEST_ASSERT_EQUAL(2, document["fans"][1]["id"].as<int>());
  TEST_ASSERT_TRUE(document["fans"][1]["stalled"].as<bool>());
  TEST_ASSERT_EQUAL(900, document["fans"][0]["rpm"].as<int>());
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"({"id":3,"rpm":null,"stalled":false})"));
  TEST_ASSERT_TRUE(document["printer"]["heater_active"].as<bool>());
  TEST_ASSERT_EQUAL(3, document["printer"]["last_read_age_s"].as<int>());
  TEST_ASSERT_EQUAL_FLOAT(51.5f, document["printer"]["sensors"][0]["celsius"].as<float>());
  TEST_ASSERT_TRUE(document["printer"]["sensors"][1]["celsius"].isNull());
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"("name":"tmc2240 stepper_x","celsius":null)"));
  TEST_ASSERT_EQUAL(-60, document["wifi"]["station"]["rssi"].as<int>());
  TEST_ASSERT_EQUAL_STRING("signal lost (code 200)", document["wifi"]["station"]["last_try"]);
  TEST_ASSERT_EQUAL_STRING("fan box", document["wifi"]["access_point"]["ssid"]);
  TEST_ASSERT_EQUAL_STRING("electronics-fart-cc88", document["wifi"]["access_point"]["default_ssid"]);
  TEST_ASSERT_EQUAL_STRING("Workshop U1", document["printer"]["name"]);
}

void test_status_report_home_wifi_not_heard() {
  StatusReport report = sampleReport();
  report.wifi.stationConnected = false;
  report.wifi.stationRssi = std::nullopt;
  report.wifi.stationLastTry = "";
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encodeStatusReport(report).find(R"("rssi":null,"last_try":"")"));
}

void test_status_report_mqtt() {
  const std::string encoded = encodeStatusReport(sampleReport());
  TEST_ASSERT_NOT_EQUAL(std::string::npos,
                        encoded.find(R"("mqtt":{"on":true,"connected":false,"error":"wrong user or password"})"));
}

void test_status_report_mqtt_connected() {
  StatusReport report = sampleReport();
  report.mqtt = {true, true, ""};
  TEST_ASSERT_NOT_EQUAL(std::string::npos,
                        encodeStatusReport(report).find(R"("mqtt":{"on":true,"connected":true,"error":""})"));
}

void test_status_report_mqtt_off() {
  StatusReport report = sampleReport();
  report.mqtt = {false, false, ""};
  TEST_ASSERT_NOT_EQUAL(std::string::npos,
                        encodeStatusReport(report).find(R"("mqtt":{"on":false,"connected":false,"error":""})"));
}

void test_status_report_without_printer_name() {
  StatusReport report = sampleReport();
  report.printer.name = "";
  const std::string encoded = encodeStatusReport(report);
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"("printer":{"name":null,)"));
}

void test_status_report_before_first_reading() {
  StatusReport report = sampleReport();
  report.printer.lastReadAgeSeconds = std::nullopt;
  const std::string encoded = encodeStatusReport(report);
  JsonDocument document;
  TEST_ASSERT_FALSE(deserializeJson(document, encoded));
  TEST_ASSERT_TRUE(document["printer"]["last_read_age_s"].isNull());
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"("last_read_age_s":null)"));
}

void test_printers_found_body() {
  const std::string body = printersFoundBody({{"U1 lab", "Snapmaker U1", "192.0.2.20", 7125}});
  TEST_ASSERT_EQUAL_STRING(R"({"printers":[{"name":"U1 lab","model":"Snapmaker U1","host":"192.0.2.20","port":7125}]})",
                           body.c_str());
  TEST_ASSERT_EQUAL_STRING(R"({"printers":[]})", printersFoundBody({}).c_str());
}

void test_printer_sensors_body() {
  TEST_ASSERT_EQUAL_STRING(
      R"({"sensors":["temperature_sensor Rockchip","tmc2240 stepper_x"],"heaters":["heater_generic panda_breath"],)"
      R"("suggested":[{"name":"tmc2240 stepper_x","start_celsius":60,"full_celsius":90.5}],"template":null})",
      printerSensorsBody({"temperature_sensor Rockchip", "tmc2240 stepper_x"}, {"heater_generic panda_breath"},
                         {{"tmc2240 stepper_x", {60.0f, 90.5f}}}, std::nullopt)
          .c_str());
  TEST_ASSERT_EQUAL_STRING(R"({"sensors":[],"heaters":[],"suggested":[],"template":null})",
                           printerSensorsBody({}, {}, {}, std::nullopt).c_str());
  TEST_ASSERT_EQUAL_STRING(R"({"sensors":[],"heaters":[],"suggested":[],"template":"Snapmaker U1"})",
                           printerSensorsBody({}, {}, {}, std::string("Snapmaker U1")).c_str());
}

void test_board_body_lists_the_fan_pins() {
  TEST_ASSERT_EQUAL_STRING(R"({"fan_pins":[0,1,2,3,4,5,6,7,8,9]})", boardBody().c_str());
}

void test_wifi_networks_body() {
  TEST_ASSERT_EQUAL_STRING(R"({"networks":[{"ssid":"home","rssi":-60,"open":false},{"ssid":"cafe","rssi":-80,"open":true}]})",
                           wifiNetworksBody({{"home", -60, false}, {"cafe", -80, true}}).c_str());
  TEST_ASSERT_EQUAL_STRING(R"({"networks":[]})", wifiNetworksBody({}).c_str());
}

void test_control_sets_mode_and_speed() {
  const ControlRequestResult result = applyControlRequest(FanMode::Auto, 50, R"({"mode":"manual","manual_percent":70})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_TRUE(result.mode == FanMode::Manual);
  TEST_ASSERT_EQUAL(70, result.manualPercent);
}

void test_control_keeps_absent_fields() {
  const ControlRequestResult result = applyControlRequest(FanMode::Off, 40, R"({})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_TRUE(result.mode == FanMode::Off);
  TEST_ASSERT_EQUAL(40, result.manualPercent);
}

void test_control_rejects_bad_values() {
  const char* const invalidBodies[] = {"", "3", R"({"mode":"turbo"})", R"({"mode":1})",
                                       R"({"manual_percent":101})", R"({"manual_percent":"50"})"};
  for (const char* body : invalidBodies) {
    const ControlRequestResult result = applyControlRequest(FanMode::Auto, 50, body);
    TEST_ASSERT_FALSE_MESSAGE(result.accepted, body);
    TEST_ASSERT_TRUE_MESSAGE(result.mode == FanMode::Auto, body);
  }
}

void test_control_rejects_the_whole_request() {
  const ControlRequestResult result = applyControlRequest(FanMode::Auto, 50, R"({"mode":"manual","manual_percent":101})");
  TEST_ASSERT_FALSE(result.accepted);
  TEST_ASSERT_TRUE(result.mode == FanMode::Auto);
  TEST_ASSERT_EQUAL(50, result.manualPercent);
}

void test_error_body_escapes_message() {
  JsonDocument document;
  TEST_ASSERT_FALSE(deserializeJson(document, errorBody("bad \"port\"")));
  TEST_ASSERT_EQUAL_STRING("bad \"port\"", document["error"]);
}

void test_answer_bodies() {
  TEST_ASSERT_EQUAL_STRING(R"({"saved":true,"restarting":false})", settingsSavedBody(false).c_str());
  TEST_ASSERT_EQUAL_STRING(R"({"mode":"manual","manual_percent":70})",
                           controlAcceptedBody(FanMode::Manual, 70).c_str());
  TEST_ASSERT_EQUAL_STRING(R"({"updated":true,"restarting":true})", firmwareAcceptedBody().c_str());
  TEST_ASSERT_EQUAL_STRING(R"({"restarting":true})", restartingBody().c_str());
  TEST_ASSERT_EQUAL_STRING(R"({"connected":true})", mqttTestPassedBody().c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_status_report_fields);
  RUN_TEST(test_status_report_before_first_reading);
  RUN_TEST(test_status_report_without_printer_name);
  RUN_TEST(test_status_report_home_wifi_not_heard);
  RUN_TEST(test_status_report_mqtt);
  RUN_TEST(test_status_report_mqtt_connected);
  RUN_TEST(test_status_report_mqtt_off);
  RUN_TEST(test_printers_found_body);
  RUN_TEST(test_control_sets_mode_and_speed);
  RUN_TEST(test_control_keeps_absent_fields);
  RUN_TEST(test_control_rejects_bad_values);
  RUN_TEST(test_control_rejects_the_whole_request);
  RUN_TEST(test_error_body_escapes_message);
  RUN_TEST(test_answer_bodies);
  RUN_TEST(test_printer_sensors_body);
  RUN_TEST(test_board_body_lists_the_fan_pins);
  RUN_TEST(test_wifi_networks_body);
  return UNITY_END();
}
