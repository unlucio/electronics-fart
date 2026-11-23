#include <unity.h>

#include "fan_tach.h"

void setUp() {}
void tearDown() {}

void test_rpm_from_two_pulses_per_turn() {
  TEST_ASSERT_EQUAL(1200, rpmFromPulses(40, 1000));
  TEST_ASSERT_EQUAL(0, rpmFromPulses(40, 0));
}

void test_stall_needs_ten_slow_seconds() {
  StallWatch watch = watchForStall({false, 0, false}, 50, 0, 1000);
  TEST_ASSERT_FALSE(watch.stalled);
  watch = watchForStall(watch, 50, 0, 10999);
  TEST_ASSERT_FALSE(watch.stalled);
  watch = watchForStall(watch, 50, 0, 11000);
  TEST_ASSERT_TRUE(watch.stalled);
}

void test_stall_clears_when_fan_turns() {
  const StallWatch watch = watchForStall({true, 0, true}, 50, 800, 20000);
  TEST_ASSERT_FALSE(watch.stalled);
  TEST_ASSERT_FALSE(watch.slowSeen);
}

void test_stopped_fan_is_not_stalled() {
  const StallWatch watch = watchForStall({true, 0, true}, 0, 0, 20000);
  TEST_ASSERT_FALSE(watch.stalled);
}

void test_duty_counts_cover_the_range() {
  TEST_ASSERT_EQUAL_UINT32(0, dutyCounts(0, 10));
  TEST_ASSERT_EQUAL_UINT32(512, dutyCounts(50, 10));
  TEST_ASSERT_EQUAL_UINT32(1023, dutyCounts(100, 10));
  TEST_ASSERT_EQUAL_UINT32(1023, dutyCounts(150, 10));
  TEST_ASSERT_EQUAL_UINT32(0, dutyCounts(-5, 10));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_rpm_from_two_pulses_per_turn);
  RUN_TEST(test_stall_needs_ten_slow_seconds);
  RUN_TEST(test_stall_clears_when_fan_turns);
  RUN_TEST(test_stopped_fan_is_not_stalled);
  RUN_TEST(test_duty_counts_cover_the_range);
  return UNITY_END();
}
