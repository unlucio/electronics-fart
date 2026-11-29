#include <unity.h>

#include "cooling_names.h"
#include "cooling_policy.h"
#include "temperature_curve.h"

namespace {

const TemperatureCurve kBoardCurve{55.0f, 75.0f};

const HotChamberSettings kNoHotChamber{false, "", "", 45.0f, 60};
const HotChamberSettings kHotChamber{true, "temperature_sensor chamber", "heater_generic chamber", 45.0f, 60};

CoolingSettings autoSettings() {
  return {FanMode::Auto, 50, 20, kNoHotChamber, {{"board", kBoardCurve}, {"driver", {60.0f, 90.0f}}}};
}

CoolingSettings hotChamberSettings(FanMode mode) {
  CoolingSettings settings = autoSettings();
  settings.mode = mode;
  settings.hotChamber = kHotChamber;
  return settings;
}

PrinterReading readingWith(std::optional<float> boardCelsius, std::optional<float> driverCelsius) {
  return {true, {}, {{"board", boardCelsius}, {"driver", driverCelsius}}};
}

PrinterReading chamberReading(bool heaterOn, std::optional<float> chamberCelsius, float boardCelsius) {
  const std::vector<std::string> heaters = heaterOn ? std::vector<std::string>{"heater_generic chamber"}
                                                    : std::vector<std::string>{};
  return {true, heaters, {{"board", boardCelsius}, {"temperature_sensor chamber", chamberCelsius}}};
}

}  // namespace

void setUp() {}
void tearDown() {}

void test_curve_is_zero_below_start() { TEST_ASSERT_EQUAL(0, curveDutyPercent(kBoardCurve, 54.9f, 20)); }

void test_curve_starts_at_minimum() { TEST_ASSERT_EQUAL(20, curveDutyPercent(kBoardCurve, 55.0f, 20)); }

void test_curve_is_linear_in_between() { TEST_ASSERT_EQUAL(60, curveDutyPercent(kBoardCurve, 65.0f, 20)); }

void test_curve_with_start_at_full_is_a_switch() {
  const TemperatureCurve atOnce{80.0f, 80.0f};
  TEST_ASSERT_EQUAL(0, curveDutyPercent(atOnce, 79.9f, 20));
  TEST_ASSERT_EQUAL(100, curveDutyPercent(atOnce, 80.0f, 20));
}

void test_curve_is_full_at_and_above_full() {
  TEST_ASSERT_EQUAL(100, curveDutyPercent(kBoardCurve, 75.0f, 20));
  TEST_ASSERT_EQUAL(100, curveDutyPercent(kBoardCurve, 120.0f, 20));
}

void test_off_mode_stops_fans_even_without_printer() {
  CoolingSettings settings = autoSettings();
  settings.mode = FanMode::Off;
  const CoolingDecision decision = decideCooling(settings, {false, {}, {}}, {true, false});
  TEST_ASSERT_EQUAL(0, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::ModeOff);
}

void test_manual_mode_ignores_lost_printer() {
  CoolingSettings settings = autoSettings();
  settings.mode = FanMode::Manual;
  const CoolingDecision decision = decideCooling(settings, {false, {}, {}}, {false, false});
  TEST_ASSERT_EQUAL(50, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::ManualSpeed);
}

void test_lost_printer_keeps_hot_chamber_in_manual() {
  const CoolingDecision decision = decideCooling(hotChamberSettings(FanMode::Manual), {false, {}, {}}, {false, true});
  TEST_ASSERT_EQUAL(60, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::HotChamber);
  TEST_ASSERT_TRUE(decision.memory.hotChamberOn);
}

void test_lost_printer_runs_full_in_auto() {
  const CoolingDecision decision = decideCooling(autoSettings(), {false, {}, {}}, {false, false});
  TEST_ASSERT_EQUAL(100, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::PrinterLost);
}

void test_hot_chamber_does_nothing_in_off() {
  const CoolingDecision decision = decideCooling(hotChamberSettings(FanMode::Off), chamberReading(true, 50.0f, 20.0f), {false, false});
  TEST_ASSERT_EQUAL(0, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::ModeOff);
}

void test_heater_on_sets_manual_to_hot_chamber_speed() {
  const CoolingDecision decision = decideCooling(hotChamberSettings(FanMode::Manual), chamberReading(true, 20.0f, 20.0f), {false, false});
  TEST_ASSERT_EQUAL(60, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::HotChamber);
}

void test_heater_alone_is_enough() {
  CoolingSettings settings = hotChamberSettings(FanMode::Manual);
  settings.hotChamber.thermometerName = "";
  TEST_ASSERT_EQUAL(60, decideCooling(settings, chamberReading(true, 20.0f, 20.0f), {false, false}).dutyPercent);
  TEST_ASSERT_EQUAL(50, decideCooling(settings, chamberReading(false, 80.0f, 20.0f), {false, false}).dutyPercent);
}

void test_thermometer_alone_is_enough() {
  CoolingSettings settings = hotChamberSettings(FanMode::Manual);
  settings.hotChamber.heaterName = "";
  TEST_ASSERT_EQUAL(60, decideCooling(settings, chamberReading(false, 45.0f, 20.0f), {false, false}).dutyPercent);
  TEST_ASSERT_EQUAL(50, decideCooling(settings, chamberReading(true, 20.0f, 20.0f), {false, false}).dutyPercent);
}

void test_warm_chamber_sets_manual_to_hot_chamber_speed() {
  const CoolingDecision decision = decideCooling(hotChamberSettings(FanMode::Manual), chamberReading(false, 45.0f, 20.0f), {false, false});
  TEST_ASSERT_EQUAL(60, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.memory.hotChamberOn);
}

void test_cool_chamber_keeps_manual_speed() {
  const CoolingDecision decision = decideCooling(hotChamberSettings(FanMode::Manual), chamberReading(false, 44.9f, 20.0f), {false, false});
  TEST_ASSERT_EQUAL(50, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::ManualSpeed);
}

void test_hot_chamber_stays_on_inside_hysteresis() {
  const CoolingSettings settings = hotChamberSettings(FanMode::Manual);
  TEST_ASSERT_EQUAL(60, decideCooling(settings, chamberReading(false, 43.0f, 20.0f), {false, true}).dutyPercent);
  TEST_ASSERT_EQUAL(50, decideCooling(settings, chamberReading(false, 41.9f, 20.0f), {false, true}).dutyPercent);
}

void test_silent_thermometer_keeps_hot_chamber_as_it_was() {
  const CoolingSettings settings = hotChamberSettings(FanMode::Manual);
  TEST_ASSERT_EQUAL(60, decideCooling(settings, chamberReading(false, std::nullopt, 20.0f), {false, true}).dutyPercent);
  TEST_ASSERT_EQUAL(50, decideCooling(settings, chamberReading(false, std::nullopt, 20.0f), {false, false}).dutyPercent);
}

void test_hot_chamber_is_the_auto_floor_when_cool() {
  const CoolingDecision decision = decideCooling(hotChamberSettings(FanMode::Auto), chamberReading(true, 20.0f, 20.0f), {false, false});
  TEST_ASSERT_EQUAL(60, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::HotChamber);
}

void test_hot_chamber_is_the_auto_curve_start() {
  // Board at 65 is half way from 55 to 75: half way from 60 to 100.
  const CoolingDecision decision = decideCooling(hotChamberSettings(FanMode::Auto), chamberReading(true, 20.0f, 65.0f), {false, false});
  TEST_ASSERT_EQUAL(80, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::TemperatureCurve);
}

void test_auto_curve_starts_at_auto_start_speed() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(55.0f, std::nullopt), {false, false});
  TEST_ASSERT_EQUAL(20, decision.dutyPercent);
}

void test_watched_object_names_add_the_chamber_once() {
  CoolingSettings settings = hotChamberSettings(FanMode::Auto);
  const std::vector<std::string> names = watchedObjectNames(settings);
  TEST_ASSERT_EQUAL(3, names.size());
  TEST_ASSERT_EQUAL_STRING("temperature_sensor chamber", names[2].c_str());
  settings.hotChamber.thermometerName = "board";
  TEST_ASSERT_EQUAL(2, watchedObjectNames(settings).size());
  settings.hotChamber.thermometerName = "";
  TEST_ASSERT_EQUAL(2, watchedObjectNames(settings).size());
  settings.hotChamber.enabled = false;
  settings.hotChamber.thermometerName = "chamber";
  TEST_ASSERT_EQUAL(2, watchedObjectNames(settings).size());
}

void test_auto_takes_the_hottest_demand() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(65.0f, 89.0f), {false, false});
  TEST_ASSERT_EQUAL(97, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.memory.autoRunning);
}

void test_auto_ignores_missing_readings() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(65.0f, std::nullopt), {false, false});
  TEST_ASSERT_EQUAL(60, decision.dutyPercent);
}

void test_auto_holds_minimum_inside_hysteresis() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(53.0f, std::nullopt), {true, false});
  TEST_ASSERT_EQUAL(20, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::TemperatureCurve);
}

void test_auto_does_not_start_inside_hysteresis() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(53.0f, std::nullopt), {false, false});
  TEST_ASSERT_EQUAL(0, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::AllCool);
}

void test_auto_stops_below_hysteresis() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(51.9f, 40.0f), {true, false});
  TEST_ASSERT_EQUAL(0, decision.dutyPercent);
  TEST_ASSERT_FALSE(decision.memory.autoRunning);
}

void test_lost_printer_keeps_auto_memory() {
  const CoolingDecision decision = decideCooling(autoSettings(), {false, {}, {}}, {true, false});
  TEST_ASSERT_TRUE(decision.memory.autoRunning);
}

void test_auto_runs_full_without_any_sensor_reading() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(std::nullopt, std::nullopt), {true, false});
  TEST_ASSERT_EQUAL(100, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::NoSensorReading);
  TEST_ASSERT_TRUE(decision.memory.autoRunning);
}

void test_auto_runs_full_without_watched_sensors() {
  CoolingSettings settings = autoSettings();
  settings.watchedSensors.clear();
  const CoolingDecision decision = decideCooling(settings, readingWith(65.0f, 89.0f), {false, false});
  TEST_ASSERT_EQUAL(100, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::NoSensorReading);
}

void test_reason_names() {
  TEST_ASSERT_EQUAL_STRING("all_cool", coolingReasonName(CoolingReason::AllCool));
  TEST_ASSERT_EQUAL_STRING("no_sensor_reading", coolingReasonName(CoolingReason::NoSensorReading));
  TEST_ASSERT_EQUAL_STRING("hot_chamber", coolingReasonName(CoolingReason::HotChamber));
}

void test_mode_names_round_trip() {
  for (const FanMode mode : {FanMode::Off, FanMode::Manual, FanMode::Auto}) {
    TEST_ASSERT_TRUE(parseFanMode(fanModeName(mode)) == mode);
  }
  TEST_ASSERT_FALSE(parseFanMode("turbo").has_value());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_curve_is_zero_below_start);
  RUN_TEST(test_curve_starts_at_minimum);
  RUN_TEST(test_curve_is_linear_in_between);
  RUN_TEST(test_curve_is_full_at_and_above_full);
  RUN_TEST(test_curve_with_start_at_full_is_a_switch);
  RUN_TEST(test_off_mode_stops_fans_even_without_printer);
  RUN_TEST(test_manual_mode_ignores_lost_printer);
  RUN_TEST(test_lost_printer_keeps_hot_chamber_in_manual);
  RUN_TEST(test_lost_printer_runs_full_in_auto);
  RUN_TEST(test_hot_chamber_does_nothing_in_off);
  RUN_TEST(test_heater_on_sets_manual_to_hot_chamber_speed);
  RUN_TEST(test_heater_alone_is_enough);
  RUN_TEST(test_thermometer_alone_is_enough);
  RUN_TEST(test_silent_thermometer_keeps_hot_chamber_as_it_was);
  RUN_TEST(test_warm_chamber_sets_manual_to_hot_chamber_speed);
  RUN_TEST(test_cool_chamber_keeps_manual_speed);
  RUN_TEST(test_hot_chamber_stays_on_inside_hysteresis);
  RUN_TEST(test_hot_chamber_is_the_auto_floor_when_cool);
  RUN_TEST(test_hot_chamber_is_the_auto_curve_start);
  RUN_TEST(test_auto_curve_starts_at_auto_start_speed);
  RUN_TEST(test_watched_object_names_add_the_chamber_once);
  RUN_TEST(test_auto_takes_the_hottest_demand);
  RUN_TEST(test_auto_ignores_missing_readings);
  RUN_TEST(test_auto_holds_minimum_inside_hysteresis);
  RUN_TEST(test_auto_does_not_start_inside_hysteresis);
  RUN_TEST(test_auto_stops_below_hysteresis);
  RUN_TEST(test_lost_printer_keeps_auto_memory);
  RUN_TEST(test_auto_runs_full_without_any_sensor_reading);
  RUN_TEST(test_auto_runs_full_without_watched_sensors);
  RUN_TEST(test_reason_names);
  RUN_TEST(test_mode_names_round_trip);
  return UNITY_END();
}
