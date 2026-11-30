#include <unity.h>

#include "moonraker_parse.h"
#include "moonraker_query.h"
#include "printer_address.h"
#include "printer_discovery.h"
#include "printer_link.h"
#include "printer_templates.h"
#include "sensor_suggestions.h"

namespace {

// Shaped like the Snapmaker U1 answers (Moonraker 2.1.2).
const char* const kCatalogBody =
    R"({"result":{"eventtime":1.0,"status":{"webhooks":{"state":"ready"},"heaters":{)"
    R"("available_heaters":["heater_bed","heater_generic panda_breath","extruder"],)"
    R"("available_sensors":["heater_bed","temperature_sensor Rockchip","temperature_sensor cavity"],)"
    R"("available_monitors":["tmc2240 stepper_x","tmc2240 stepper_y"]}}}})";

const char* const kStatusBody =
    R"({"result":{"eventtime":2.0,"status":{"webhooks":{"state":"ready"},)"
    R"("heater_bed":{"target":0.0},"heater_generic panda_breath":{"target":60.0},"extruder":{"target":0},)"
    R"("temperature_sensor Rockchip":{"temperature":48.5},"tmc2240 stepper_x":{"temperature":null}}}})";

// Shaped like a Klipper configfile settings answer: the U1 with the Bespok3d cpu-temp plugin,
// a toolhead MCU and a non-sensor section.
const char* const kConfigBody =
    R"({"result":{"eventtime":3.0,"status":{"configfile":{"settings":{)"
    R"("printer":{"kinematics":"corexy","max_velocity":500},)"
    R"("temperature_sensor rockchip":{"sensor_type":"temperature_host","min_temp":10.0,"max_temp":100.0},)"
    R"("temperature_sensor mcu_temp":{"sensor_type":"temperature_mcu","sensor_mcu":"mcu"},)"
    R"("temperature_sensor toolhead_temp":{"sensor_type":"temperature_mcu","sensor_mcu":"toolhead"},)"
    R"("temperature_sensor cavity":{"sensor_type":"NTC 100K MGB18-104F39050L32","sensor_pin":"PA1"}}}}}})";

const std::vector<std::string> kHeaters{"heater_bed", "heater_generic panda_breath", "extruder"};
const std::vector<std::string> kSensors{"temperature_sensor Rockchip", "tmc2240 stepper_x", "tmc2240 stepper_y"};

}  // namespace

void setUp() {}
void tearDown() {}

void test_object_names_are_percent_encoded() {
  TEST_ASSERT_EQUAL_STRING("temperature_sensor%20Rockchip", encodeQueryComponent("temperature_sensor Rockchip").c_str());
  TEST_ASSERT_EQUAL_STRING("a%26b%3D", encodeQueryComponent("a&b=").c_str());
}

void test_catalog_path() {
  TEST_ASSERT_EQUAL_STRING("/printer/objects/query?heaters=available_heaters,available_sensors,available_monitors&webhooks=state",
                           printerCatalogPath().c_str());
}

void test_status_path_lists_heaters_then_sensors() {
  TEST_ASSERT_EQUAL_STRING(
      "/printer/objects/query?webhooks=state&heater_bed=target&heater_generic%20panda_breath=target"
      "&tmc2240%20stepper_x=temperature",
      printerStatusPath({"heater_bed", "heater_generic panda_breath"}, {"tmc2240 stepper_x"}).c_str());
}

void test_status_path_asks_one_key_per_object() {
  TEST_ASSERT_EQUAL_STRING(
      "/printer/objects/query?webhooks=state&heater_bed=target,temperature&extruder=target",
      printerStatusPath({"heater_bed", "extruder"}, {"heater_bed", "heater_bed"}).c_str());
}

void test_catalog_parse_joins_sensors_and_monitors() {
  const auto catalog = parsePrinterCatalog(kCatalogBody);
  TEST_ASSERT_TRUE(catalog.has_value());
  TEST_ASSERT_EQUAL(3, catalog->heaterNames.size());
  TEST_ASSERT_EQUAL(5, catalog->sensorNames.size());
  TEST_ASSERT_EQUAL_STRING("tmc2240 stepper_y", catalog->sensorNames.back().c_str());
}

void test_klipper_state_is_read() {
  TEST_ASSERT_EQUAL_STRING("ready", parsePrinterCatalog(kCatalogBody)->klipperState.c_str());
  const auto status = parsePrinterStatus(
      R"({"result":{"status":{"webhooks":{"state":"shutdown","state_message":"Emergency stop"}}}})", {}, {});
  TEST_ASSERT_TRUE(status.has_value());
  TEST_ASSERT_EQUAL_STRING("shutdown", status->klipperState.c_str());
}

void test_catalog_not_ready_has_no_lists() {
  const auto catalog = parsePrinterCatalog(R"({"result":{"status":{"webhooks":{"state":"error"}}}})");
  TEST_ASSERT_TRUE(catalog.has_value());
  TEST_ASSERT_EQUAL_STRING("error", catalog->klipperState.c_str());
  TEST_ASSERT_TRUE(catalog->sensorNames.empty());
  TEST_ASSERT_EQUAL_STRING("klipper not ready: error", klipperNotReadyError(catalog->klipperState).c_str());
}

void test_missing_klipper_state_is_not_ready() {
  const auto status = parsePrinterStatus(kStatusBody, kHeaters, kSensors);
  const auto stateless = parsePrinterStatus(R"({"result":{"status":{}}})", {}, {});
  TEST_ASSERT_TRUE(stateless.has_value());
  TEST_ASSERT_TRUE(stateless->klipperState.empty());
  TEST_ASSERT_EQUAL_STRING("klipper not ready: unknown", klipperNotReadyError(stateless->klipperState).c_str());
  TEST_ASSERT_EQUAL_STRING(kKlipperReady, status->klipperState.c_str());
}

void test_catalog_parse_rejects_bad_bodies() {
  TEST_ASSERT_FALSE(parsePrinterCatalog("not json").has_value());
  TEST_ASSERT_FALSE(parsePrinterCatalog(R"({"error":{"code":404}})").has_value());
  TEST_ASSERT_FALSE(parsePrinterCatalog(R"({"result":{"status":{"webhooks":{"state":"ready"}}}})").has_value());
}

void test_status_parse_finds_active_heaters() {
  const auto status = parsePrinterStatus(kStatusBody, kHeaters, kSensors);
  TEST_ASSERT_TRUE_MESSAGE(status.has_value(), "status did not parse");
  TEST_ASSERT_EQUAL(1, status->activeHeaterNames.size());
  TEST_ASSERT_EQUAL_STRING("heater_generic panda_breath", status->activeHeaterNames[0].c_str());
}

void test_status_parse_keeps_missing_temperatures_empty() {
  const auto status = parsePrinterStatus(kStatusBody, kHeaters, kSensors);
  TEST_ASSERT_TRUE_MESSAGE(status.has_value(), "status did not parse");
  TEST_ASSERT_EQUAL(3, status->sensors.size());
  TEST_ASSERT_TRUE(status->sensors[0].celsius.has_value());
  TEST_ASSERT_EQUAL_FLOAT(48.5f, *status->sensors[0].celsius);
  TEST_ASSERT_FALSE(status->sensors[1].celsius.has_value());
  TEST_ASSERT_FALSE(status->sensors[2].celsius.has_value());
}

void test_name_paths_ask_fluidd_then_mainsail() {
  const std::vector<std::string> paths = printerNamePaths();
  TEST_ASSERT_EQUAL(2, paths.size());
  TEST_ASSERT_EQUAL_STRING("/server/database/item?namespace=fluidd&key=uiSettings.general.instanceName",
                           paths[0].c_str());
  TEST_ASSERT_EQUAL_STRING("/server/database/item?namespace=mainsail&key=general.printername", paths[1].c_str());
}

void test_database_text_is_read() {
  const auto text = parseDatabaseText(R"({"result":{"namespace":"fluidd","key":"k","value":"Workshop U1"}})");
  TEST_ASSERT_TRUE(text.has_value());
  TEST_ASSERT_EQUAL_STRING("Workshop U1", text->c_str());
}

void test_database_text_refuses_empty_and_other_values() {
  TEST_ASSERT_FALSE(parseDatabaseText(R"({"result":{"value":""}})").has_value());
  TEST_ASSERT_FALSE(parseDatabaseText(R"({"result":{"value":42}})").has_value());
  TEST_ASSERT_FALSE(parseDatabaseText(R"({"result":{"value":null}})").has_value());
  TEST_ASSERT_FALSE(parseDatabaseText(R"({"error":{"code":404}})").has_value());
  TEST_ASSERT_FALSE(parseDatabaseText("not json").has_value());
}

void test_config_path() {
  TEST_ASSERT_EQUAL_STRING("/printer/objects/query?configfile=settings", printerConfigPath().c_str());
}

std::vector<ConfigSensor> configSensorsOf(const char* body) {
  JsonDocument answer;
  TEST_ASSERT_FALSE(deserializeJson(answer, body, DeserializationOption::Filter(configSensorsFilter())));
  const auto sensors = parseConfigSensors(answer);
  TEST_ASSERT_TRUE(sensors.has_value());
  return *sensors;
}

void test_config_parse_keeps_sensor_sections() {
  const std::vector<ConfigSensor> sensors = configSensorsOf(kConfigBody);
  TEST_ASSERT_EQUAL(4, sensors.size());
  TEST_ASSERT_EQUAL_STRING("temperature_sensor rockchip", sensors[0].sectionName.c_str());
  TEST_ASSERT_EQUAL_STRING("temperature_host", sensors[0].sensorType.c_str());
  TEST_ASSERT_EQUAL_STRING("", sensors[0].sensorMcu.c_str());
  TEST_ASSERT_EQUAL_STRING("toolhead", sensors[2].sensorMcu.c_str());
}

void test_config_parse_rejects_other_answers() {
  JsonDocument answer;
  TEST_ASSERT_FALSE(deserializeJson(answer, kCatalogBody, DeserializationOption::Filter(configSensorsFilter())));
  TEST_ASSERT_FALSE(parseConfigSensors(answer).has_value());
}

void test_suggestions_put_cpu_then_board_then_drivers() {
  const std::vector<std::string> names{"tmc2240 stepper_x", "temperature_sensor cavity", "temperature_sensor MCU_temp",
                                       "temperature_sensor toolhead_temp", "temperature_sensor Rockchip"};
  const std::vector<WatchedSensor> suggested = suggestSensors(names, configSensorsOf(kConfigBody), 4);
  TEST_ASSERT_EQUAL(3, suggested.size());
  TEST_ASSERT_EQUAL_STRING("temperature_sensor Rockchip", suggested[0].objectName.c_str());
  TEST_ASSERT_EQUAL_STRING("temperature_sensor MCU_temp", suggested[1].objectName.c_str());
  TEST_ASSERT_EQUAL_STRING("tmc2240 stepper_x", suggested[2].objectName.c_str());
  TEST_ASSERT_EQUAL_FLOAT(55.0f, suggested[0].curve.startCelsius);
  TEST_ASSERT_EQUAL_FLOAT(90.0f, suggested[2].curve.fullCelsius);
}

void test_suggestions_stop_at_the_limit() {
  const std::vector<std::string> names{"tmc2240 stepper_x", "tmc2240 stepper_y", "tmc2209 stepper_z"};
  const std::vector<WatchedSensor> suggested = suggestSensors(names, {}, 2);
  TEST_ASSERT_EQUAL(2, suggested.size());
  TEST_ASSERT_EQUAL_STRING("tmc2240 stepper_y", suggested[1].objectName.c_str());
}

void test_no_suggestions_without_known_sensors() {
  TEST_ASSERT_EQUAL(0, suggestSensors({"temperature_sensor cavity", "heater_bed"}, {}, 4).size());
}

void test_no_suggestions_for_names_too_long_to_save() {
  const std::string longName = "tmc2209 " + std::string(57, 'x');
  TEST_ASSERT_EQUAL(0, suggestSensors({longName}, {}, 4).size());
  TEST_ASSERT_EQUAL(1, suggestSensors({longName.substr(0, 64)}, {}, 4).size());
}

void test_link_is_not_fresh_before_first_reading() {
  TEST_ASSERT_FALSE(isPrinterLinkFresh({false, 0}, 0));
  TEST_ASSERT_FALSE(isPrinterLinkFresh({false, 0}, 1000));
}

void test_link_goes_stale_after_max_age() {
  TEST_ASSERT_TRUE(isPrinterLinkFresh({true, 1000}, 1000 + kPrinterReadingMaxAgeMs));
  TEST_ASSERT_FALSE(isPrinterLinkFresh({true, 1000}, 1001 + kPrinterReadingMaxAgeMs));
}

void test_link_survives_millis_wrap() {
  const uint32_t lastReadMs = 0xFFFFFF00u;
  TEST_ASSERT_TRUE(isPrinterLinkFresh({true, lastReadMs}, lastReadMs + kPrinterReadingMaxAgeMs));
  TEST_ASSERT_FALSE(isPrinterLinkFresh({true, lastReadMs}, lastReadMs + kPrinterReadingMaxAgeMs + 1));
}

void test_u1_is_found_on_moonraker_port() {
  const std::vector<FoundPrinter> printers = foundPrinters(
      {{PrinterService::Snapmaker, "U1-SN123", "192.0.2.20", 1884, "Snapmaker U1", "U1 lab", "192.0.2.20"}});
  TEST_ASSERT_EQUAL(1, printers.size());
  TEST_ASSERT_EQUAL_STRING("U1 lab", printers[0].name.c_str());
  TEST_ASSERT_EQUAL_STRING("Snapmaker U1", printers[0].model.c_str());
  TEST_ASSERT_EQUAL_STRING("192.0.2.20", printers[0].host.c_str());
  TEST_ASSERT_EQUAL(7125, printers[0].moonrakerPort);
}

void test_moonraker_printer_keeps_its_port() {
  const std::vector<FoundPrinter> printers =
      foundPrinters({{PrinterService::Moonraker, "voron", "192.0.2.30", 7130, "", "", ""}});
  TEST_ASSERT_EQUAL(1, printers.size());
  TEST_ASSERT_EQUAL_STRING("voron", printers[0].name.c_str());
  TEST_ASSERT_TRUE(printers[0].model.empty());
  TEST_ASSERT_EQUAL(7130, printers[0].moonrakerPort);
}

void test_same_printer_is_listed_once_as_snapmaker() {
  const std::vector<FoundPrinter> printers =
      foundPrinters({{PrinterService::Moonraker, "U1-SN123", "192.0.2.20", 7125, "", "", ""},
                     {PrinterService::Snapmaker, "U1-SN123", "192.0.2.20", 1884, "Snapmaker U1", "U1 lab", ""}});
  TEST_ASSERT_EQUAL(1, printers.size());
  TEST_ASSERT_EQUAL_STRING("Snapmaker U1", printers[0].model.c_str());
}

void test_address_falls_back_to_txt_ip_then_name() {
  const std::vector<FoundPrinter> printers =
      foundPrinters({{PrinterService::Snapmaker, "U1-A", "", 1884, "Snapmaker U1", "", "192.0.2.21"},
                     {PrinterService::Moonraker, "voron", "", 7125, "", "", ""},
                     {PrinterService::Moonraker, "", "", 7125, "", "", ""},
                     {PrinterService::Moonraker, "zero", "192.0.2.31", 0, "", "", ""}});
  TEST_ASSERT_EQUAL(2, printers.size());
  TEST_ASSERT_EQUAL_STRING("192.0.2.21", printers[0].host.c_str());
  TEST_ASSERT_EQUAL_STRING("U1-A", printers[0].name.c_str());
  TEST_ASSERT_EQUAL_STRING("voron.local", printers[1].host.c_str());
}

void test_u1_takes_the_port_its_moonraker_tells() {
  const std::vector<FoundPrinter> printers =
      foundPrinters({{PrinterService::Moonraker, "u1-sn123", "", 7130, "", "", ""},
                     {PrinterService::Snapmaker, "U1-SN123", "192.0.2.20", 1884, "Snapmaker U1", "U1 lab", ""}});
  TEST_ASSERT_EQUAL(1, printers.size());
  TEST_ASSERT_EQUAL_STRING("U1 lab", printers[0].name.c_str());
  TEST_ASSERT_EQUAL_STRING("192.0.2.20", printers[0].host.c_str());
  TEST_ASSERT_EQUAL(7130, printers[0].moonrakerPort);
}

void test_two_moonrakers_on_one_machine_are_both_listed() {
  const std::vector<FoundPrinter> printers =
      foundPrinters({{PrinterService::Moonraker, "rack", "192.0.2.40", 7125, "", "", ""},
                     {PrinterService::Moonraker, "rack", "192.0.2.40", 7126, "", "", ""},
                     {PrinterService::Moonraker, "rack", "192.0.2.40", 7125, "", "", ""}});
  TEST_ASSERT_EQUAL(2, printers.size());
  TEST_ASSERT_EQUAL(7125, printers[0].moonrakerPort);
  TEST_ASSERT_EQUAL(7126, printers[1].moonrakerPort);
}

void test_printer_without_name_is_named_by_its_address() {
  const std::vector<FoundPrinter> printers =
      foundPrinters({{PrinterService::Snapmaker, "", "192.0.2.22", 1884, "Snapmaker U1", "", ""}});
  TEST_ASSERT_EQUAL(1, printers.size());
  TEST_ASSERT_EQUAL_STRING("192.0.2.22", printers[0].name.c_str());
}

void test_addresses_the_setting_refuses_are_left_out() {
  const std::string longName(60, 'a');
  const std::vector<FoundPrinter> printers =
      foundPrinters({{PrinterService::Moonraker, "bad_name", "", 7125, "", "", ""},
                     {PrinterService::Moonraker, longName, "", 7125, "", "", ""},
                     {PrinterService::Moonraker, "good", "", 7125, "", "", ""}});
  TEST_ASSERT_EQUAL(1, printers.size());
  TEST_ASSERT_EQUAL_STRING("good.local", printers[0].host.c_str());
}

void test_printer_address_is_read() {
  const PrinterAddressResult result = parsePrinterAddress("u1.local", "7125");
  TEST_ASSERT_TRUE(result.address.has_value());
  TEST_ASSERT_EQUAL_STRING("u1.local", result.address->host.c_str());
  TEST_ASSERT_EQUAL(7125, result.address->port);
  const PrinterAddressResult highest = parsePrinterAddress("192.0.2.20", "65535");
  TEST_ASSERT_TRUE(highest.address.has_value());
  TEST_ASSERT_EQUAL(65535, highest.address->port);
}

void test_bad_printer_addresses_are_refused() {
  const char* badPorts[] = {"", "0", "65536", "99999", "123456", "-1", "+80", "80a", " 80", "7125.0"};
  for (const char* port : badPorts) {
    const PrinterAddressResult result = parsePrinterAddress("u1.local", port);
    TEST_ASSERT_FALSE_MESSAGE(result.address.has_value(), port);
    TEST_ASSERT_EQUAL_STRING("moonraker port must be a whole number 1 to 65535", result.error.c_str());
  }
  TEST_ASSERT_EQUAL_STRING("moonraker host is empty", parsePrinterAddress("", "7125").error.c_str());
  TEST_ASSERT_EQUAL_STRING("moonraker host must be a name or IP address",
                           parsePrinterAddress("u1.local/x", "7125").error.c_str());
  TEST_ASSERT_EQUAL_STRING("moonraker host is longer than 64", parsePrinterAddress(std::string(65, 'a'), "7125").error.c_str());
}

void test_u1_template_matches_the_u1_sensors() {
  const std::optional<MatchedTemplate> matched = matchPrinterTemplate(
      {"heater_bed", "temperature_sensor Rockchip", "tmc2240 stepper_x", "tmc2240 stepper_y", "extruder"});
  TEST_ASSERT_TRUE(matched.has_value());
  TEST_ASSERT_EQUAL_STRING("Snapmaker U1", matched->name.c_str());
  TEST_ASSERT_EQUAL(3, matched->sensors.size());
  TEST_ASSERT_EQUAL_STRING("tmc2240 stepper_x", matched->sensors[1].objectName.c_str());
  TEST_ASSERT_EQUAL_FLOAT(90.0f, matched->sensors[1].curve.fullCelsius);
}

void test_no_template_without_all_its_sensors() {
  TEST_ASSERT_FALSE(matchPrinterTemplate({"temperature_sensor Rockchip", "tmc2240 stepper_x"}).has_value());
  TEST_ASSERT_FALSE(matchPrinterTemplate({}).has_value());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_u1_template_matches_the_u1_sensors);
  RUN_TEST(test_no_template_without_all_its_sensors);
  RUN_TEST(test_object_names_are_percent_encoded);
  RUN_TEST(test_catalog_path);
  RUN_TEST(test_status_path_lists_heaters_then_sensors);
  RUN_TEST(test_status_path_asks_one_key_per_object);
  RUN_TEST(test_catalog_parse_joins_sensors_and_monitors);
  RUN_TEST(test_klipper_state_is_read);
  RUN_TEST(test_catalog_not_ready_has_no_lists);
  RUN_TEST(test_missing_klipper_state_is_not_ready);
  RUN_TEST(test_catalog_parse_rejects_bad_bodies);
  RUN_TEST(test_status_parse_finds_active_heaters);
  RUN_TEST(test_status_parse_keeps_missing_temperatures_empty);
  RUN_TEST(test_name_paths_ask_fluidd_then_mainsail);
  RUN_TEST(test_database_text_is_read);
  RUN_TEST(test_database_text_refuses_empty_and_other_values);
  RUN_TEST(test_config_path);
  RUN_TEST(test_config_parse_keeps_sensor_sections);
  RUN_TEST(test_config_parse_rejects_other_answers);
  RUN_TEST(test_suggestions_put_cpu_then_board_then_drivers);
  RUN_TEST(test_suggestions_stop_at_the_limit);
  RUN_TEST(test_no_suggestions_without_known_sensors);
  RUN_TEST(test_no_suggestions_for_names_too_long_to_save);
  RUN_TEST(test_link_is_not_fresh_before_first_reading);
  RUN_TEST(test_link_goes_stale_after_max_age);
  RUN_TEST(test_link_survives_millis_wrap);
  RUN_TEST(test_u1_is_found_on_moonraker_port);
  RUN_TEST(test_moonraker_printer_keeps_its_port);
  RUN_TEST(test_same_printer_is_listed_once_as_snapmaker);
  RUN_TEST(test_address_falls_back_to_txt_ip_then_name);
  RUN_TEST(test_u1_takes_the_port_its_moonraker_tells);
  RUN_TEST(test_two_moonrakers_on_one_machine_are_both_listed);
  RUN_TEST(test_printer_without_name_is_named_by_its_address);
  RUN_TEST(test_addresses_the_setting_refuses_are_left_out);
  RUN_TEST(test_printer_address_is_read);
  RUN_TEST(test_bad_printer_addresses_are_refused);
  return UNITY_END();
}
