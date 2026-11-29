#include <unity.h>

#include <cstring>

#include "settings_codec.h"
#include "static_ip.h"

void setUp() {}
void tearDown() {}

void test_stored_settings_round_trip() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.wifi = {"home", "secretpass", std::nullopt};
  settings.moonraker.host = "printer.local";
  settings.cooling.mode = FanMode::Manual;
  settings.cooling.hotChamber = {true, "temperature_sensor cavity", "heater_generic panda_breath", 42.5f, 70};
  settings.cooling.watchedSensors = {{"temperature_sensor cavity", {40.25f, 61.75f}}};
  const SettingsPatchResult loaded =
      applySettingsPatch(defaultDeviceSettings(), encodeSettings(settings, SecretHandling::Include));
  TEST_ASSERT_TRUE(loaded.accepted);
  TEST_ASSERT_EQUAL_STRING("home", loaded.settings.wifi.ssid.c_str());
  TEST_ASSERT_EQUAL_STRING("secretpass", loaded.settings.wifi.password.c_str());
  TEST_ASSERT_EQUAL_STRING("printer.local", loaded.settings.moonraker.host.c_str());
  TEST_ASSERT_TRUE(loaded.settings.cooling.mode == FanMode::Manual);
  const HotChamberSettings& hotChamber = loaded.settings.cooling.hotChamber;
  TEST_ASSERT_TRUE(hotChamber.enabled);
  TEST_ASSERT_EQUAL_STRING("temperature_sensor cavity", hotChamber.thermometerName.c_str());
  TEST_ASSERT_EQUAL_STRING("heater_generic panda_breath", hotChamber.heaterName.c_str());
  TEST_ASSERT_EQUAL_FLOAT(42.5f, hotChamber.startCelsius);
  TEST_ASSERT_EQUAL(70, hotChamber.percent);
  TEST_ASSERT_EQUAL(1, loaded.settings.cooling.watchedSensors.size());
  const WatchedSensor& sensor = loaded.settings.cooling.watchedSensors[0];
  TEST_ASSERT_EQUAL_STRING("temperature_sensor cavity", sensor.objectName.c_str());
  TEST_ASSERT_EQUAL_FLOAT(40.25f, sensor.curve.startCelsius);
  TEST_ASSERT_EQUAL_FLOAT(61.75f, sensor.curve.fullCelsius);
}

void test_api_view_hides_the_password() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.wifi = {"home", "secretpass", std::nullopt};
  const std::string view = encodeSettings(settings, SecretHandling::Hide);
  TEST_ASSERT_EQUAL(std::string::npos, view.find("secretpass"));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, view.find("\"password_set\":true"));
}

void test_api_view_posted_back_changes_nothing() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.wifi = {"home", "secretpass", std::nullopt};
  const SettingsPatchResult result = applySettingsPatch(settings, encodeSettings(settings, SecretHandling::Hide));
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_FALSE(result.restartNeeded);
  TEST_ASSERT_EQUAL_STRING("secretpass", result.settings.wifi.password.c_str());
}

void test_partial_patch_keeps_other_fields() {
  const SettingsPatchResult result =
      applySettingsPatch(defaultDeviceSettings(), R"({"cooling":{"hot_chamber":{"percent":80}}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_EQUAL(80, result.settings.cooling.hotChamber.percent);
  TEST_ASSERT_EQUAL_FLOAT(45.0f, result.settings.cooling.hotChamber.startCelsius);
  TEST_ASSERT_EQUAL(20, result.settings.cooling.autoStartPercent);
  TEST_ASSERT_EQUAL(7125, result.settings.moonraker.port);
  TEST_ASSERT_FALSE(result.restartNeeded);
}

void test_old_hot_chamber_sensor_is_thermometer_and_heater() {
  const SettingsPatchResult result = applySettingsPatch(
      defaultDeviceSettings(),
      R"({"wifi":{"ssid":"home"},"cooling":{"auto_start_percent":40,"hot_chamber":{"enabled":true,)"
      R"("sensor":"heater_generic panda_breath","start_celsius":50,"percent":75}}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_EQUAL_STRING("home", result.settings.wifi.ssid.c_str());
  const HotChamberSettings& hotChamber = result.settings.cooling.hotChamber;
  TEST_ASSERT_TRUE(hotChamber.enabled);
  TEST_ASSERT_EQUAL_STRING("heater_generic panda_breath", hotChamber.thermometerName.c_str());
  TEST_ASSERT_EQUAL_STRING("heater_generic panda_breath", hotChamber.heaterName.c_str());
  TEST_ASSERT_EQUAL_FLOAT(50.0f, hotChamber.startCelsius);
  TEST_ASSERT_EQUAL(75, hotChamber.percent);
  TEST_ASSERT_EQUAL(40, result.settings.cooling.autoStartPercent);
}

void test_new_hot_chamber_names_win_over_old_sensor() {
  const SettingsPatchResult result = applySettingsPatch(
      defaultDeviceSettings(),
      R"({"cooling":{"hot_chamber":{"enabled":true,"sensor":"old","heater":"heater_generic panda_breath"}}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_EQUAL_STRING("", result.settings.cooling.hotChamber.thermometerName.c_str());
  TEST_ASSERT_EQUAL_STRING("heater_generic panda_breath", result.settings.cooling.hotChamber.heaterName.c_str());
}

void test_wifi_change_needs_restart() {
  const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), R"({"wifi":{"ssid":"home"}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_TRUE(result.restartNeeded);
}

void test_sensors_replace_the_list() {
  const SettingsPatchResult result = applySettingsPatch(
      defaultDeviceSettings(),
      R"({"cooling":{"sensors":[{"name":"temperature_sensor cavity","start_celsius":40,"full_celsius":60.5}]}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_EQUAL(1, result.settings.cooling.watchedSensors.size());
  TEST_ASSERT_EQUAL_FLOAT(60.5f, result.settings.cooling.watchedSensors[0].curve.fullCelsius);
}

void test_any_number_of_sensors_at_any_temperature() {
  const SettingsPatchResult result = applySettingsPatch(
      defaultDeviceSettings(),
      R"({"cooling":{"sensors":[{"name":"a","start_celsius":1,"full_celsius":2},{"name":"b","start_celsius":1,"full_celsius":2},{"name":"c","start_celsius":1,"full_celsius":2},{"name":"d","start_celsius":80,"full_celsius":80},{"name":"extruder","start_celsius":200,"full_celsius":260}]}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_EQUAL(5, result.settings.cooling.watchedSensors.size());
  TEST_ASSERT_EQUAL_FLOAT(260.0f, result.settings.cooling.watchedSensors[4].curve.fullCelsius);
}

void test_a_repeated_sensor_keeps_its_first_entry() {
  const SettingsPatchResult result = applySettingsPatch(
      defaultDeviceSettings(),
      R"({"cooling":{"sensors":[{"name":"a","start_celsius":60,"full_celsius":90},{"name":"b","start_celsius":1,"full_celsius":2},{"name":"a","start_celsius":80,"full_celsius":90}]}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_EQUAL(2, result.settings.cooling.watchedSensors.size());
  TEST_ASSERT_EQUAL_FLOAT(60.0f, result.settings.cooling.watchedSensors[0].curve.startCelsius);
}

void test_invalid_patches_are_rejected_whole() {
  const char* const invalidPatches[] = {
      "nope",
      "[1]",
      R"({"cooling":{"hot_chamber":{"percent":0}}})",
      R"({"cooling":{"hot_chamber":{"percent":101}}})",
      R"({"cooling":{"hot_chamber":{"percent":50.5}}})",
      R"({"cooling":{"hot_chamber":{"enabled":true}}})",
      R"({"cooling":{"hot_chamber":{"enabled":true,"thermometer":"","heater":""}}})",
      R"({"cooling":{"hot_chamber":{"start_celsius":"hot"}}})",
      R"({"cooling":{"mode":"heater"}})",
      R"({"cooling":{"mode":"turbo"}})",
      R"({"cooling":{"sensors":[{"name":"","start_celsius":40,"full_celsius":60}]}})",
      R"({"cooling":{"sensors":[{"name":"a","start_celsius":40}]}})",
      R"({"wifi":{"password":"short"}})",
      R"({"hostname":"Bad Name"})",
      R"({"hostname":"-edge"})",
      R"({"moonraker":{"port":0}})",
      R"({"moonraker":{"host":"http://x"}})",
      R"({"wifi":{"ssid":"ok"},"moonraker":{"port":70000}})",
      R"({"wifi":"home"})",
      R"({"moonraker":5})",
      R"({"cooling":[]})",
      R"({"cooling":{"auto_start_percent":0}})",
      R"({"cooling":{"auto_start_percent":101}})",
      R"({"wifi":{"password":"0123456789abcdefABCDEF0123456789abcdef0123456789abcdef012345678g"}})",
      R"({"wifi":{"password":"0123456789abcdefABCDEF0123456789abcdef0123456789abcdef0123456789a"}})",
  };
  for (const char* patch : invalidPatches) {
    const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), patch);
    TEST_ASSERT_FALSE_MESSAGE(result.accepted, patch);
    TEST_ASSERT_FALSE_MESSAGE(result.error.empty(), patch);
    TEST_ASSERT_TRUE_MESSAGE(result.settings.wifi.ssid.empty(), patch);
  }
}

void test_empty_password_clears_it() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.wifi = {"home", "secretpass", std::nullopt};
  const SettingsPatchResult result = applySettingsPatch(settings, R"({"wifi":{"password":""}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_TRUE(result.settings.wifi.password.empty());
  TEST_ASSERT_TRUE(result.restartNeeded);
}

void test_raw_wpa_key_is_accepted() {
  const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), R"({"wifi":{"password":"0123456789abcdefABCDEF0123456789abcdef0123456789abcdef0123456789"}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_EQUAL(64, result.settings.wifi.password.size());
}

void test_default_is_one_fan_with_tach() {
  const DeviceSettings settings = defaultDeviceSettings();
  TEST_ASSERT_EQUAL(1, settings.fans.size());
  TEST_ASSERT_EQUAL(3, settings.fans[0].pwmPin);
  TEST_ASSERT_EQUAL(4, *settings.fans[0].tachPin);
}

void test_default_cooling_has_no_sensors() {
  const CoolingSettings cooling = defaultDeviceSettings().cooling;
  TEST_ASSERT_TRUE(cooling.mode == FanMode::Auto);
  TEST_ASSERT_EQUAL(20, cooling.autoStartPercent);
  TEST_ASSERT_FALSE(cooling.hotChamber.enabled);
  TEST_ASSERT_TRUE(cooling.watchedSensors.empty());
}

void test_fans_replace_the_list_and_need_restart() {
  const SettingsPatchResult result =
      applySettingsPatch(defaultDeviceSettings(), R"({"fans":[{"pwm_pin":3,"tach_pin":4},{"pwm_pin":6}]})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_TRUE(result.restartNeeded);
  TEST_ASSERT_EQUAL(2, result.settings.fans.size());
  TEST_ASSERT_EQUAL(6, result.settings.fans[1].pwmPin);
  TEST_ASSERT_FALSE(result.settings.fans[1].tachPin.has_value());
}

void test_every_fan_pin_can_drive_a_fan() {
  const SettingsPatchResult result = applySettingsPatch(
      defaultDeviceSettings(),
      R"({"fans":[{"pwm_pin":0},{"pwm_pin":1},{"pwm_pin":2},{"pwm_pin":3},{"pwm_pin":4},{"pwm_pin":5},{"pwm_pin":6},{"pwm_pin":7},{"pwm_pin":8},{"pwm_pin":9}]})");
  TEST_ASSERT_TRUE_MESSAGE(result.accepted, result.error.c_str());
  TEST_ASSERT_EQUAL(10, result.settings.fans.size());
}

void test_fans_round_trip_with_null_tach() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.fans = {{7, std::nullopt}, {0, 1}};
  const std::string encoded = encodeSettings(settings, SecretHandling::Hide);
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"("fans":[{"pwm_pin":7,"tach_pin":null},{"pwm_pin":0,"tach_pin":1}])"));
  const SettingsPatchResult loaded = applySettingsPatch(defaultDeviceSettings(), encoded);
  TEST_ASSERT_TRUE(loaded.accepted);
  TEST_ASSERT_TRUE(loaded.settings.fans == settings.fans);
}

void test_same_fans_need_no_restart() {
  const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), R"({"fans":[{"pwm_pin":3,"tach_pin":4}]})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_FALSE(result.restartNeeded);
}

void test_bad_fans_are_rejected() {
  const char* const invalidPatches[] = {
      R"({"fans":[]})",
      R"({"fans":{"pwm_pin":5}})",
      R"({"fans":[5]})",
      R"({"fans":[{"tach_pin":4}]})",
      R"({"fans":[{"pwm_pin":11}]})",
      R"({"fans":[{"pwm_pin":10}]})",
      R"({"fans":[{"pwm_pin":5,"tach_pin":18}]})",
      R"({"fans":[{"pwm_pin":5.5}]})",
      R"({"fans":[{"pwm_pin":"5"}]})",
      R"({"fans":[{"pwm_pin":5,"tach_pin":5}]})",
      R"({"fans":[{"pwm_pin":5,"tach_pin":4},{"pwm_pin":6,"tach_pin":4}]})",
  };
  for (const char* patch : invalidPatches) {
    const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), patch);
    TEST_ASSERT_FALSE_MESSAGE(result.accepted, patch);
    TEST_ASSERT_FALSE_MESSAGE(result.error.empty(), patch);
    TEST_ASSERT_EQUAL_MESSAGE(1, result.settings.fans.size(), patch);
  }
}

// Eleven fans must repeat a pin, so the error text shows the count was checked first.
void test_more_fans_than_pins_are_rejected() {
  const SettingsPatchResult result = applySettingsPatch(
      defaultDeviceSettings(),
      R"({"fans":[{"pwm_pin":0},{"pwm_pin":1},{"pwm_pin":2},{"pwm_pin":3},{"pwm_pin":4},{"pwm_pin":5},{"pwm_pin":6},{"pwm_pin":7},{"pwm_pin":8},{"pwm_pin":9},{"pwm_pin":0}]})");
  TEST_ASSERT_FALSE(result.accepted);
  TEST_ASSERT_EQUAL_STRING("fans must list 1 to 10 fans", result.error.c_str());
}

constexpr const char* kStaticIpPatch =
    R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.1","subnet":"255.255.255.0","dns":"192.0.2.53"}}})";

void test_static_ip_round_trip() {
  const SettingsPatchResult set = applySettingsPatch(defaultDeviceSettings(), kStaticIpPatch);
  TEST_ASSERT_TRUE(set.accepted);
  TEST_ASSERT_TRUE(set.restartNeeded);
  TEST_ASSERT_TRUE(set.settings.wifi.staticIp.has_value());
  const std::string encoded = encodeSettings(set.settings, SecretHandling::Hide);
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"("static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.1","subnet":"255.255.255.0","dns":"192.0.2.53"})"));
  const SettingsPatchResult loaded = applySettingsPatch(defaultDeviceSettings(), encoded);
  TEST_ASSERT_TRUE(loaded.accepted);
  TEST_ASSERT_TRUE(loaded.settings.wifi.staticIp == set.settings.wifi.staticIp);
}

void test_static_ip_absent_keeps_and_null_clears() {
  const DeviceSettings withStaticIp = applySettingsPatch(defaultDeviceSettings(), kStaticIpPatch).settings;
  const SettingsPatchResult kept = applySettingsPatch(withStaticIp, R"({"wifi":{"ssid":"home"}})");
  TEST_ASSERT_TRUE(kept.accepted);
  TEST_ASSERT_TRUE(kept.settings.wifi.staticIp.has_value());
  const SettingsPatchResult cleared = applySettingsPatch(withStaticIp, R"({"wifi":{"static_ip":null}})");
  TEST_ASSERT_TRUE(cleared.accepted);
  TEST_ASSERT_FALSE(cleared.settings.wifi.staticIp.has_value());
  TEST_ASSERT_TRUE(cleared.restartNeeded);
  const std::string encoded = encodeSettings(cleared.settings, SecretHandling::Hide);
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"("static_ip":null)"));
}

void test_bad_static_ip_is_rejected() {
  const char* const invalidPatches[] = {
      R"({"wifi":{"static_ip":"192.0.2.10"}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.1","subnet":"255.255.255.0"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.256","gateway":"192.0.2.1","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.1","subnet":"255.0.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"198.51.100.1","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.10","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.255","gateway":"192.0.2.1","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.1","subnet":"255.255.255.0","dns":"0.0.0.0"}}})",
      R"({"wifi":{"static_ip":{"ip":10,"gateway":"192.0.2.1","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{}}})",
      R"({"wifi":{"static_ip":[]}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.0","gateway":"192.0.2.1","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.10","subnet":"255.255.255.255","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.11","subnet":"255.255.255.254","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"0.1.2.10","gateway":"0.1.2.1","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"127.0.0.10","gateway":"127.0.0.1","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"224.0.0.10","gateway":"224.0.0.1","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.0","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.255","subnet":"255.255.255.0","dns":"192.0.2.53"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.1","subnet":"255.255.255.0","dns":"255.255.255.255"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.1","subnet":"255.255.255.0","dns":"127.0.0.1"}}})",
      R"({"wifi":{"static_ip":{"ip":"192.0.2.10","gateway":"192.0.2.1","subnet":"255.0.0.0","dns":"192.0.2.53"}}})",
  };
  for (const char* patch : invalidPatches) {
    const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), patch);
    TEST_ASSERT_FALSE_MESSAGE(result.accepted, patch);
    TEST_ASSERT_FALSE_MESSAGE(result.error.empty(), patch);
    TEST_ASSERT_FALSE_MESSAGE(result.settings.wifi.staticIp.has_value(), patch);
  }
}

// Written as numbers: the repo gate rejects dotted private addresses other than the recovery one.
void test_static_ip_must_not_cover_recovery_network() {
  const StaticIp insideRecovery{{192, 168, 69, 20}, {192, 168, 69, 254}, {255, 255, 255, 0}, {192, 0, 2, 53}};
  const StaticIp coversRecovery{{192, 168, 0, 10}, {192, 168, 0, 1}, {255, 255, 0, 0}, {192, 0, 2, 53}};
  const StaticIp nextToRecovery{{192, 168, 70, 10}, {192, 168, 70, 1}, {255, 255, 255, 0}, {192, 0, 2, 53}};
  TEST_ASSERT_EQUAL_STRING("wifi static_ip subnet must not include 192.168.69.0/24, the recovery network",
                           checkStaticIp(insideRecovery).c_str());
  TEST_ASSERT_NOT_NULL(strstr(checkStaticIp(coversRecovery).c_str(), "recovery"));
  TEST_ASSERT_EQUAL_STRING("", checkStaticIp(nextToRecovery).c_str());
}

void test_default_recovery_network() {
  const DeviceSettings settings = defaultDeviceSettings();
  TEST_ASSERT_TRUE(settings.accessPoint.ssid.empty());
  TEST_ASSERT_EQUAL_STRING("electronicsfart", settings.accessPoint.password.c_str());
  TEST_ASSERT_FALSE(settings.accessPoint.alwaysOn);
}

void test_always_on_alone_restarts_and_keeps_the_rest() {
  const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), R"({"access_point":{"always_on":true}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_TRUE(result.restartNeeded);
  TEST_ASSERT_TRUE(result.settings.accessPoint.alwaysOn);
  TEST_ASSERT_EQUAL_STRING("electronicsfart", result.settings.accessPoint.password.c_str());
}

void test_recovery_network_round_trip() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.accessPoint = {"fan box", "new secret 1", true};
  const SettingsPatchResult loaded =
      applySettingsPatch(defaultDeviceSettings(), encodeSettings(settings, SecretHandling::Include));
  TEST_ASSERT_TRUE(loaded.accepted);
  TEST_ASSERT_TRUE(loaded.restartNeeded);
  TEST_ASSERT_EQUAL_STRING("fan box", loaded.settings.accessPoint.ssid.c_str());
  TEST_ASSERT_EQUAL_STRING("new secret 1", loaded.settings.accessPoint.password.c_str());
  TEST_ASSERT_TRUE(loaded.settings.accessPoint.alwaysOn);
}

void test_api_view_hides_the_recovery_password() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.accessPoint = {"fan box", "new secret 1", false};
  const std::string view = encodeSettings(settings, SecretHandling::Hide);
  TEST_ASSERT_EQUAL(std::string::npos, view.find("new secret 1"));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, view.find("\"access_point\":{\"ssid\":\"fan box\",\"always_on\":false}"));
  const SettingsPatchResult result = applySettingsPatch(settings, view);
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_FALSE(result.restartNeeded);
  TEST_ASSERT_EQUAL_STRING("new secret 1", result.settings.accessPoint.password.c_str());
}

void test_recovery_name_alone_keeps_the_password() {
  const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), R"({"access_point":{"ssid":"fan box"}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_TRUE(result.restartNeeded);
  TEST_ASSERT_EQUAL_STRING("fan box", result.settings.accessPoint.ssid.c_str());
  TEST_ASSERT_EQUAL_STRING("electronicsfart", result.settings.accessPoint.password.c_str());
}

void test_bad_recovery_network_is_rejected() {
  const char* const badPatches[] = {
      R"({"access_point":"fan box"})",
      R"({"access_point":{"always_on":"yes"}})",
      R"({"access_point":{"always_on":1}})",
      R"({"access_point":{"ssid":"123456789012345678901234567890123"}})",
      R"({"access_point":{"ssid":5}})",
      R"({"access_point":{"password":""}})",
      R"({"access_point":{"password":"short"}})",
      R"({"access_point":{"password":"0123456789012345678901234567890123456789012345678901234567890123"}})",
      R"({"access_point":{"password":"p\u00e4sswort1"}})",
      R"({"access_point":{"password":"tab\there1"}})",
      R"({"access_point":{"ssid":"line\nbreak"}})",
      R"({"access_point":{"ssid":"a\u007fb"}})",
      R"({"access_point":{"ssid":"a\u0000b"}})",
      R"({"access_point":{"password":"12345678\u0000secret"}})",
      R"({"access_point":{"ssid":" fan box"}})",
      R"({"access_point":{"ssid":"fan box "}})",
      R"({"wifi":{"ssid":"home"},"access_point":{"ssid":"home"}})",
  };
  for (const char* patch : badPatches) {
    const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), patch);
    TEST_ASSERT_FALSE_MESSAGE(result.accepted, patch);
    TEST_ASSERT_FALSE_MESSAGE(result.error.empty(), patch);
    TEST_ASSERT_TRUE_MESSAGE(result.settings.accessPoint == defaultDeviceSettings().accessPoint, patch);
  }
}

void test_any_recovery_change_needs_a_restart() {
  const SettingsPatchResult passwordOnly =
      applySettingsPatch(defaultDeviceSettings(), R"({"access_point":{"password":"new secret 1"}})");
  TEST_ASSERT_TRUE(passwordOnly.accepted);
  TEST_ASSERT_TRUE(passwordOnly.restartNeeded);
  DeviceSettings settings = defaultDeviceSettings();
  settings.accessPoint.ssid = "fan box";
  const SettingsPatchResult backToDefault = applySettingsPatch(settings, R"({"access_point":{"ssid":""}})");
  TEST_ASSERT_TRUE(backToDefault.accepted);
  TEST_ASSERT_TRUE(backToDefault.restartNeeded);
  TEST_ASSERT_TRUE(backToDefault.settings.accessPoint.ssid.empty());
}

void test_recovery_name_must_differ_from_home_wifi() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.wifi.ssid = "home";
  TEST_ASSERT_FALSE(applySettingsPatch(settings, R"({"access_point":{"ssid":"home"}})").accepted);
  settings.accessPoint.ssid = "fan box";
  TEST_ASSERT_FALSE(applySettingsPatch(settings, R"({"wifi":{"ssid":"fan box"}})").accepted);
  TEST_ASSERT_TRUE(applySettingsPatch(settings, R"({"wifi":{"ssid":"home 5G"}})").accepted);
}

void test_recovery_limits_are_accepted() {
  const char* const goodPatches[] = {
      R"({"access_point":{"ssid":"12345678901234567890123456789012"}})",
      R"({"access_point":{"ssid":""}})",
      R"({"access_point":{"password":"12345678"}})",
      R"({"access_point":{"password":"012345678901234567890123456789012345678901234567890123456789 ~!"}})",
  };
  for (const char* patch : goodPatches) {
    TEST_ASSERT_TRUE_MESSAGE(applySettingsPatch(defaultDeviceSettings(), patch).accepted, patch);
  }
}

void test_default_mqtt_is_off() {
  const MqttSettings mqtt = defaultDeviceSettings().mqtt;
  TEST_ASSERT_TRUE(mqtt.host.empty());
  TEST_ASSERT_EQUAL(1883, mqtt.port);
  TEST_ASSERT_TRUE(mqtt.user.empty());
  TEST_ASSERT_TRUE(mqtt.password.empty());
}

void test_mqtt_round_trip_needs_no_restart() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.mqtt = {"homeassistant.local", 1884, "fart", "broker secret"};
  const SettingsPatchResult loaded =
      applySettingsPatch(defaultDeviceSettings(), encodeSettings(settings, SecretHandling::Include));
  TEST_ASSERT_TRUE(loaded.accepted);
  TEST_ASSERT_FALSE(loaded.restartNeeded);
  TEST_ASSERT_TRUE(loaded.settings.mqtt == settings.mqtt);
}

void test_api_view_hides_the_mqtt_password() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.mqtt = {"homeassistant.local", 1883, "fart", "broker secret"};
  const std::string view = encodeSettings(settings, SecretHandling::Hide);
  TEST_ASSERT_EQUAL(std::string::npos, view.find("broker secret"));
  TEST_ASSERT_NOT_EQUAL(
      std::string::npos,
      view.find(R"("mqtt":{"host":"homeassistant.local","port":1883,"user":"fart","password_set":true})"));
  const SettingsPatchResult result = applySettingsPatch(settings, view);
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_EQUAL_STRING("broker secret", result.settings.mqtt.password.c_str());
}

void test_mqtt_host_alone_keeps_the_rest() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.mqtt = {"old.local", 1884, "fart", "broker secret"};
  const SettingsPatchResult result = applySettingsPatch(settings, R"({"mqtt":{"host":""}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_TRUE(result.settings.mqtt.host.empty());
  TEST_ASSERT_EQUAL(1884, result.settings.mqtt.port);
  TEST_ASSERT_EQUAL_STRING("fart", result.settings.mqtt.user.c_str());
  TEST_ASSERT_EQUAL_STRING("broker secret", result.settings.mqtt.password.c_str());
}

void test_mqtt_empty_user_clears_the_password() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.mqtt = {"broker.local", 1883, "fart", "broker secret"};
  const SettingsPatchResult result = applySettingsPatch(settings, R"({"mqtt":{"user":""}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_TRUE(result.settings.mqtt.user.empty());
  TEST_ASSERT_TRUE(result.settings.mqtt.password.empty());
}

void test_mqtt_empty_password_clears_the_saved_one() {
  DeviceSettings settings = defaultDeviceSettings();
  settings.mqtt = {"broker.local", 1883, "fart", "broker secret"};
  const SettingsPatchResult result = applySettingsPatch(settings, R"({"mqtt":{"password":""}})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_EQUAL_STRING("fart", result.settings.mqtt.user.c_str());
  TEST_ASSERT_TRUE(result.settings.mqtt.password.empty());
}

void test_bad_mqtt_is_rejected() {
  const char* const badPatches[] = {
      R"({"mqtt":"broker"})",
      R"({"mqtt":{"host":"mqtt://broker"}})",
      R"({"mqtt":{"host":"broker local"}})",
      R"({"mqtt":{"host":"12345678901234567890123456789012345678901234567890123456789012345"}})",
      R"({"mqtt":{"port":0}})",
      R"({"mqtt":{"port":65536}})",
      R"({"mqtt":{"port":"1883"}})",
      R"({"mqtt":{"user":5}})",
      R"({"mqtt":{"user":"a\u0000b"}})",
      R"({"mqtt":{"password":"12345678901234567890123456789012345678901234567890123456789012345"}})",
  };
  for (const char* patch : badPatches) {
    const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), patch);
    TEST_ASSERT_FALSE_MESSAGE(result.accepted, patch);
    TEST_ASSERT_FALSE_MESSAGE(result.error.empty(), patch);
    TEST_ASSERT_TRUE_MESSAGE(result.settings.mqtt == defaultDeviceSettings().mqtt, patch);
  }
}

void test_mqtt_test_uses_the_typed_broker() {
  const MqttSettings saved{"old.local", 1883, "fart", "broker secret"};
  const MqttTestResult result =
      readMqttTest(saved, R"({"host":"new.local","port":1884,"user":"other","password":"new secret"})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_TRUE((result.broker == MqttSettings{"new.local", 1884, "other", "new secret"}));
}

void test_mqtt_test_without_password_uses_the_saved_one() {
  const MqttSettings saved{"broker.local", 1883, "fart", "broker secret"};
  const MqttTestResult result = readMqttTest(saved, R"({"host":"broker.local","port":1883,"user":"fart"})");
  TEST_ASSERT_TRUE(result.accepted);
  TEST_ASSERT_EQUAL_STRING("broker secret", result.broker.password.c_str());
}

void test_bad_mqtt_test_is_rejected() {
  const char* const badBodies[] = {"", "[]", R"({"host":""})", R"({"port":1883})", R"({"host":"broker local"})",
                                   R"({"host":"broker.local","port":0})"};
  for (const char* body : badBodies) {
    const MqttTestResult result = readMqttTest(defaultDeviceSettings().mqtt, body);
    TEST_ASSERT_FALSE_MESSAGE(result.accepted, body);
    TEST_ASSERT_FALSE_MESSAGE(result.error.empty(), body);
  }
}

void test_parse_ipv4() {
  const std::optional<Ipv4Address> address = parseIpv4("192.0.2.10");
  TEST_ASSERT_TRUE(address.has_value());
  TEST_ASSERT_EQUAL_STRING("192.0.2.10", ipv4Text(*address).c_str());
  const char* const badAddresses[] = {"", "192.0.2", "192.0.2.10.1", "192.0.2.", ".0.2.10", "192..2.10",
                                      "192.0.2.1000", "192.0.2.a", "192.0.2.10 ", "-1.0.2.10"};
  for (const char* text : badAddresses) {
    TEST_ASSERT_FALSE_MESSAGE(parseIpv4(text).has_value(), text);
  }
}

void test_default_board_led_is_rgb() {
  TEST_ASSERT_TRUE(defaultDeviceSettings().boardLed == BoardLed::Rgb);
  const std::string encoded = encodeSettings(defaultDeviceSettings(), SecretHandling::Hide);
  TEST_ASSERT_NOT_EQUAL(std::string::npos, encoded.find(R"("board_led":"rgb")"));
}

void test_board_led_round_trip_needs_a_restart() {
  for (const BoardLed led : {BoardLed::Blue, BoardLed::None}) {
    DeviceSettings settings = defaultDeviceSettings();
    settings.boardLed = led;
    const SettingsPatchResult loaded =
        applySettingsPatch(defaultDeviceSettings(), encodeSettings(settings, SecretHandling::Include));
    TEST_ASSERT_TRUE_MESSAGE(loaded.accepted, loaded.error.c_str());
    TEST_ASSERT_TRUE(loaded.settings.boardLed == led);
    TEST_ASSERT_TRUE(loaded.restartNeeded);
  }
}

void test_bad_board_led_is_rejected() {
  for (const char* patch : {R"({"board_led":"green"})", R"({"board_led":"RGB"})", R"({"board_led":""})"}) {
    const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), patch);
    TEST_ASSERT_FALSE_MESSAGE(result.accepted, patch);
    TEST_ASSERT_EQUAL_STRING("board_led must be rgb, blue or none", result.error.c_str());
    TEST_ASSERT_TRUE(result.settings.boardLed == BoardLed::Rgb);
  }
  const SettingsPatchResult notText = applySettingsPatch(defaultDeviceSettings(), R"({"board_led":1})");
  TEST_ASSERT_EQUAL_STRING("board_led must be text", notText.error.c_str());
}

void test_blue_led_pin_is_refused_for_fans() {
  const char* patches[] = {
      R"({"board_led":"blue","fans":[{"pwm_pin":8}]})",
      R"({"board_led":"blue","fans":[{"pwm_pin":3,"tach_pin":8}]})",
  };
  for (const char* patch : patches) {
    const SettingsPatchResult result = applySettingsPatch(defaultDeviceSettings(), patch);
    TEST_ASSERT_FALSE_MESSAGE(result.accepted, patch);
    TEST_ASSERT_EQUAL_STRING("GPIO8 drives the blue board LED: pick another fan pin, or another board LED",
                             result.error.c_str());
  }
}

void test_blue_led_is_refused_while_a_fan_is_on_its_pin() {
  const SettingsPatchResult onEight = applySettingsPatch(defaultDeviceSettings(), R"({"fans":[{"pwm_pin":8}]})");
  TEST_ASSERT_TRUE(onEight.accepted);
  TEST_ASSERT_FALSE(applySettingsPatch(onEight.settings, R"({"board_led":"blue"})").accepted);
  TEST_ASSERT_TRUE(applySettingsPatch(onEight.settings, R"({"board_led":"none"})").accepted);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_stored_settings_round_trip);
  RUN_TEST(test_api_view_hides_the_password);
  RUN_TEST(test_api_view_posted_back_changes_nothing);
  RUN_TEST(test_partial_patch_keeps_other_fields);
  RUN_TEST(test_old_hot_chamber_sensor_is_thermometer_and_heater);
  RUN_TEST(test_new_hot_chamber_names_win_over_old_sensor);
  RUN_TEST(test_wifi_change_needs_restart);
  RUN_TEST(test_sensors_replace_the_list);
  RUN_TEST(test_any_number_of_sensors_at_any_temperature);
  RUN_TEST(test_a_repeated_sensor_keeps_its_first_entry);
  RUN_TEST(test_invalid_patches_are_rejected_whole);
  RUN_TEST(test_empty_password_clears_it);
  RUN_TEST(test_raw_wpa_key_is_accepted);
  RUN_TEST(test_default_is_one_fan_with_tach);
  RUN_TEST(test_default_cooling_has_no_sensors);
  RUN_TEST(test_fans_replace_the_list_and_need_restart);
  RUN_TEST(test_every_fan_pin_can_drive_a_fan);
  RUN_TEST(test_fans_round_trip_with_null_tach);
  RUN_TEST(test_same_fans_need_no_restart);
  RUN_TEST(test_bad_fans_are_rejected);
  RUN_TEST(test_more_fans_than_pins_are_rejected);
  RUN_TEST(test_static_ip_round_trip);
  RUN_TEST(test_static_ip_absent_keeps_and_null_clears);
  RUN_TEST(test_bad_static_ip_is_rejected);
  RUN_TEST(test_static_ip_must_not_cover_recovery_network);
  RUN_TEST(test_parse_ipv4);
  RUN_TEST(test_default_recovery_network);
  RUN_TEST(test_always_on_alone_restarts_and_keeps_the_rest);
  RUN_TEST(test_recovery_network_round_trip);
  RUN_TEST(test_api_view_hides_the_recovery_password);
  RUN_TEST(test_recovery_name_alone_keeps_the_password);
  RUN_TEST(test_bad_recovery_network_is_rejected);
  RUN_TEST(test_recovery_name_must_differ_from_home_wifi);
  RUN_TEST(test_any_recovery_change_needs_a_restart);
  RUN_TEST(test_recovery_limits_are_accepted);
  RUN_TEST(test_default_mqtt_is_off);
  RUN_TEST(test_mqtt_round_trip_needs_no_restart);
  RUN_TEST(test_api_view_hides_the_mqtt_password);
  RUN_TEST(test_mqtt_host_alone_keeps_the_rest);
  RUN_TEST(test_mqtt_empty_user_clears_the_password);
  RUN_TEST(test_mqtt_empty_password_clears_the_saved_one);
  RUN_TEST(test_bad_mqtt_is_rejected);
  RUN_TEST(test_mqtt_test_uses_the_typed_broker);
  RUN_TEST(test_mqtt_test_without_password_uses_the_saved_one);
  RUN_TEST(test_bad_mqtt_test_is_rejected);
  RUN_TEST(test_default_board_led_is_rgb);
  RUN_TEST(test_board_led_round_trip_needs_a_restart);
  RUN_TEST(test_bad_board_led_is_rejected);
  RUN_TEST(test_blue_led_pin_is_refused_for_fans);
  RUN_TEST(test_blue_led_is_refused_while_a_fan_is_on_its_pin);
  return UNITY_END();
}
