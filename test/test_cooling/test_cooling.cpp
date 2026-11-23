#include <unity.h>

#include "cooling_names.h"
#include "cooling_policy.h"
#include "temperature_curve.h"

namespace {

const TemperatureCurve kBoardCurve{55.0f, 75.0f};

CoolingSettings autoSettings() {
  return {FanMode::Auto, 50, 60, 20, {{"board", kBoardCurve}, {"driver", {60.0f, 90.0f}}}};
}

PrinterReading readingWith(std::optional<float> boardCelsius, std::optional<float> driverCelsius) {
  return {true, false, {{"board", boardCelsius}, {"driver", driverCelsius}}};
}

}  // namespace

void setUp() {}
void tearDown() {}

void test_curve_is_zero_below_start() { TEST_ASSERT_EQUAL(0, curveDutyPercent(kBoardCurve, 54.9f, 20)); }

void test_curve_starts_at_minimum() { TEST_ASSERT_EQUAL(20, curveDutyPercent(kBoardCurve, 55.0f, 20)); }

void test_curve_is_linear_in_between() { TEST_ASSERT_EQUAL(60, curveDutyPercent(kBoardCurve, 65.0f, 20)); }

void test_curve_is_full_at_and_above_full() {
  TEST_ASSERT_EQUAL(100, curveDutyPercent(kBoardCurve, 75.0f, 20));
  TEST_ASSERT_EQUAL(100, curveDutyPercent(kBoardCurve, 120.0f, 20));
}

void test_off_mode_stops_fans_even_without_printer() {
  CoolingSettings settings = autoSettings();
  settings.mode = FanMode::Off;
  const CoolingDecision decision = decideCooling(settings, {false, true, {}}, {true});
  TEST_ASSERT_EQUAL(0, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::ModeOff);
}

void test_manual_mode_ignores_lost_printer() {
  CoolingSettings settings = autoSettings();
  settings.mode = FanMode::Manual;
  const CoolingDecision decision = decideCooling(settings, {false, false, {}}, {false});
  TEST_ASSERT_EQUAL(50, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::ManualSpeed);
}

void test_lost_printer_runs_full_in_heater_and_auto() {
  CoolingSettings settings = autoSettings();
  const CoolingDecision autoDecision = decideCooling(settings, {false, false, {}}, {false});
  settings.mode = FanMode::Heater;
  const CoolingDecision heaterDecision = decideCooling(settings, {false, false, {}}, {false});
  TEST_ASSERT_EQUAL(100, autoDecision.dutyPercent);
  TEST_ASSERT_TRUE(autoDecision.reason == CoolingReason::PrinterLost);
  TEST_ASSERT_EQUAL(100, heaterDecision.dutyPercent);
  TEST_ASSERT_TRUE(heaterDecision.reason == CoolingReason::PrinterLost);
}

void test_heater_mode_follows_heaters() {
  CoolingSettings settings = autoSettings();
  settings.mode = FanMode::Heater;
  TEST_ASSERT_EQUAL(60, decideCooling(settings, {true, true, {}}, {false}).dutyPercent);
  const CoolingDecision idle = decideCooling(settings, {true, false, {}}, {false});
  TEST_ASSERT_EQUAL(0, idle.dutyPercent);
  TEST_ASSERT_TRUE(idle.reason == CoolingReason::HeatersOff);
}

void test_auto_takes_the_hottest_demand() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(65.0f, 89.0f), {false});
  TEST_ASSERT_EQUAL(97, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.memory.autoRunning);
}

void test_auto_ignores_missing_readings() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(65.0f, std::nullopt), {false});
  TEST_ASSERT_EQUAL(60, decision.dutyPercent);
}

void test_auto_holds_minimum_inside_hysteresis() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(53.0f, std::nullopt), {true});
  TEST_ASSERT_EQUAL(20, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::TemperatureCurve);
}

void test_auto_does_not_start_inside_hysteresis() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(53.0f, std::nullopt), {false});
  TEST_ASSERT_EQUAL(0, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::AllCool);
}

void test_auto_stops_below_hysteresis() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(51.9f, 40.0f), {true});
  TEST_ASSERT_EQUAL(0, decision.dutyPercent);
  TEST_ASSERT_FALSE(decision.memory.autoRunning);
}

void test_lost_printer_keeps_auto_memory() {
  const CoolingDecision decision = decideCooling(autoSettings(), {false, false, {}}, {true});
  TEST_ASSERT_TRUE(decision.memory.autoRunning);
}

void test_auto_runs_full_without_any_sensor_reading() {
  const CoolingDecision decision = decideCooling(autoSettings(), readingWith(std::nullopt, std::nullopt), {true});
  TEST_ASSERT_EQUAL(100, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::NoSensorReading);
  TEST_ASSERT_TRUE(decision.memory.autoRunning);
}

void test_auto_runs_full_without_watched_sensors() {
  CoolingSettings settings = autoSettings();
  settings.watchedSensors.clear();
  const CoolingDecision decision = decideCooling(settings, readingWith(65.0f, 89.0f), {false});
  TEST_ASSERT_EQUAL(100, decision.dutyPercent);
  TEST_ASSERT_TRUE(decision.reason == CoolingReason::NoSensorReading);
}

void test_reason_names() {
  TEST_ASSERT_EQUAL_STRING("all_cool", coolingReasonName(CoolingReason::AllCool));
  TEST_ASSERT_EQUAL_STRING("no_sensor_reading", coolingReasonName(CoolingReason::NoSensorReading));
}

void test_mode_names_round_trip() {
  for (const FanMode mode : {FanMode::Off, FanMode::Manual, FanMode::Heater, FanMode::Auto}) {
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
  RUN_TEST(test_off_mode_stops_fans_even_without_printer);
  RUN_TEST(test_manual_mode_ignores_lost_printer);
  RUN_TEST(test_lost_printer_runs_full_in_heater_and_auto);
  RUN_TEST(test_heater_mode_follows_heaters);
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
