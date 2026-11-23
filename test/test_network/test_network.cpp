#include <unity.h>

#include "link_policy.h"
#include "wifi_networks.h"

void setUp() {}
void tearDown() {}

void test_without_ssid_access_point_starts_at_once() {
  const LinkStep step = stepLink(initialLinkState(0), {false, false, 0, 0});
  TEST_ASSERT_TRUE(step.actions.startAccessPoint);
  TEST_ASSERT_TRUE(step.state.accessPointOn);
  const LinkStep again = stepLink(step.state, {false, false, 0, 500});
  TEST_ASSERT_FALSE(again.actions.startAccessPoint);
}

void test_access_point_waits_twenty_seconds() {
  const LinkState state = initialLinkState(1000);
  TEST_ASSERT_FALSE(stepLink(state, {true, false, 0, 20999}).actions.startAccessPoint);
  TEST_ASSERT_TRUE(stepLink(state, {true, false, 0, 21000}).actions.startAccessPoint);
}

void test_connection_resets_the_wait() {
  const LinkStep connected = stepLink(initialLinkState(0), {true, true, 0, 15000});
  TEST_ASSERT_FALSE(stepLink(connected.state, {true, false, 0, 30000}).actions.startAccessPoint);
  TEST_ASSERT_TRUE(stepLink(connected.state, {true, false, 0, 35000}).actions.startAccessPoint);
}

void test_retry_only_when_nobody_is_on_the_access_point() {
  const LinkState open{true, 0, 20000};
  TEST_ASSERT_FALSE(stepLink(open, {true, false, 0, 139999}).actions.retryStation);
  TEST_ASSERT_FALSE(stepLink(open, {true, false, 1, 140000}).actions.retryStation);
  const LinkStep retry = stepLink(open, {true, false, 0, 140000});
  TEST_ASSERT_TRUE(retry.actions.retryStation);
  TEST_ASSERT_EQUAL_UINT32(140000, retry.state.lastStationAttemptMs);
}

void test_access_point_closes_once_empty_after_reconnect() {
  const LinkState open{true, 0, 0};
  const LinkStep busy = stepLink(open, {true, true, 1, 5000});
  TEST_ASSERT_FALSE(busy.actions.stopAccessPoint);
  TEST_ASSERT_TRUE(busy.state.accessPointOn);
  const LinkStep empty = stepLink(busy.state, {true, true, 0, 6000});
  TEST_ASSERT_TRUE(empty.actions.stopAccessPoint);
  TEST_ASSERT_FALSE(empty.state.accessPointOn);
}

void test_millis_wrap_does_not_open_access_point() {
  const LinkState state = initialLinkState(0xFFFFF000u);
  TEST_ASSERT_FALSE(stepLink(state, {true, false, 0, 0x00000100u}).actions.startAccessPoint);
  const uint32_t dueMs = 0xFFFFF000u + kAccessPointDelayMs;
  TEST_ASSERT_TRUE(stepLink(state, {true, false, 0, dueMs}).actions.startAccessPoint);
}

void test_networks_are_listed_strongest_first() {
  const std::vector<WifiNetwork> listed = listedNetworks({{"far", -85, false}, {"near", -40, true}, {"middle", -60, false}});
  TEST_ASSERT_EQUAL(3, listed.size());
  TEST_ASSERT_EQUAL_STRING("near", listed[0].ssid.c_str());
  TEST_ASSERT_TRUE(listed[0].open);
  TEST_ASSERT_EQUAL_STRING("middle", listed[1].ssid.c_str());
  TEST_ASSERT_EQUAL_STRING("far", listed[2].ssid.c_str());
}

void test_a_name_heard_twice_keeps_the_strongest() {
  const std::vector<WifiNetwork> listed = listedNetworks({{"home", -80, false}, {"home", -50, false}, {"home", -70, false}});
  TEST_ASSERT_EQUAL(1, listed.size());
  TEST_ASSERT_EQUAL(-50, listed[0].rssi);
}

void test_hidden_networks_are_left_out() {
  const std::vector<WifiNetwork> listed = listedNetworks({{"", -30, false}, {"home", -60, false}});
  TEST_ASSERT_EQUAL(1, listed.size());
  TEST_ASSERT_EQUAL_STRING("home", listed[0].ssid.c_str());
  TEST_ASSERT_EQUAL(0, listedNetworks({}).size());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_without_ssid_access_point_starts_at_once);
  RUN_TEST(test_access_point_waits_twenty_seconds);
  RUN_TEST(test_connection_resets_the_wait);
  RUN_TEST(test_retry_only_when_nobody_is_on_the_access_point);
  RUN_TEST(test_access_point_closes_once_empty_after_reconnect);
  RUN_TEST(test_millis_wrap_does_not_open_access_point);
  RUN_TEST(test_networks_are_listed_strongest_first);
  RUN_TEST(test_a_name_heard_twice_keeps_the_strongest);
  RUN_TEST(test_hidden_networks_are_left_out);
  return UNITY_END();
}
