#include <unity.h>

#include "firmware_trial.h"

void setUp() {}
void tearDown() {}

void test_trial_waits_for_a_minute() {
  TEST_ASSERT_TRUE(judgeTrial({0, true}) == TrialVerdict::Waiting);
  TEST_ASSERT_TRUE(judgeTrial({59999, true}) == TrialVerdict::Waiting);
}

void test_trial_passes_after_a_minute_with_the_printer() {
  TEST_ASSERT_TRUE(judgeTrial({60000, true}) == TrialVerdict::Passed);
  TEST_ASSERT_TRUE(judgeTrial({200000, true}) == TrialVerdict::Passed);
}

void test_trial_waits_for_the_printer_until_the_deadline() {
  TEST_ASSERT_TRUE(judgeTrial({60000, false}) == TrialVerdict::Waiting);
  TEST_ASSERT_TRUE(judgeTrial({299999, false}) == TrialVerdict::Waiting);
}

void test_trial_fails_without_the_printer_after_the_deadline() {
  TEST_ASSERT_TRUE(judgeTrial({300000, false}) == TrialVerdict::Failed);
}

void test_loop_stuck_after_a_minute() {
  TEST_ASSERT_FALSE(isLoopStuck(0));
  TEST_ASSERT_FALSE(isLoopStuck(59999));
  TEST_ASSERT_TRUE(isLoopStuck(60000));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_trial_waits_for_a_minute);
  RUN_TEST(test_trial_passes_after_a_minute_with_the_printer);
  RUN_TEST(test_trial_waits_for_the_printer_until_the_deadline);
  RUN_TEST(test_trial_fails_without_the_printer_after_the_deadline);
  RUN_TEST(test_loop_stuck_after_a_minute);
  return UNITY_END();
}
