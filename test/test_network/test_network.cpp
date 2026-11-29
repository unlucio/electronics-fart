#include <unity.h>

#include "home_wifi_try.h"
#include "link_policy.h"
#include "link_signal.h"
#include "wifi_networks.h"

void setUp() {}
void tearDown() {}

void test_without_ssid_access_point_starts_at_once() {
  const LinkStep step = stepLink(initialLinkState(0, false), {false, false, false, 0, 0, false});
  TEST_ASSERT_TRUE(step.actions.startAccessPoint);
  TEST_ASSERT_TRUE(step.state.accessPointOn);
  const LinkStep again = stepLink(step.state, {false, false, false, 0, 500, false});
  TEST_ASSERT_FALSE(again.actions.startAccessPoint);
}

void test_access_point_waits_twenty_seconds() {
  const LinkState state = initialLinkState(1000, false);
  TEST_ASSERT_FALSE(stepLink(state, {true, false, false, 0, 20999, false}).actions.startAccessPoint);
  TEST_ASSERT_TRUE(stepLink(state, {true, false, false, 0, 21000, false}).actions.startAccessPoint);
}

void test_connection_resets_the_wait() {
  const LinkStep connected = stepLink(initialLinkState(0, false), {true, true, false, 0, 15000, false});
  TEST_ASSERT_FALSE(stepLink(connected.state, {true, false, false, 0, 30000, false}).actions.startAccessPoint);
  TEST_ASSERT_TRUE(stepLink(connected.state, {true, false, false, 0, 35000, false}).actions.startAccessPoint);
}

void test_retry_comes_a_few_seconds_after_the_last_try() {
  const LinkState open{true, 0, 20000};
  const uint32_t retryDueMs = open.lastStationAttemptMs + kStationRetryMs;
  TEST_ASSERT_FALSE(stepLink(open, {true, false, false, 0, retryDueMs - 1, false}).actions.retryStation);
  const LinkStep retry = stepLink(open, {true, false, false, 0, retryDueMs, false});
  TEST_ASSERT_TRUE(retry.actions.retryStation);
  TEST_ASSERT_EQUAL_UINT32(retryDueMs, retry.state.lastStationAttemptMs);
  TEST_ASSERT_FALSE(stepLink(retry.state, {true, false, false, 0, retryDueMs + kStationRetryMs - 1, false}).actions.retryStation);
  TEST_ASSERT_TRUE(stepLink(retry.state, {true, false, false, 0, retryDueMs + kStationRetryMs, false}).actions.retryStation);
}

void test_retry_also_with_a_phone_on_the_access_point() {
  const LinkState open{true, 0, 0};
  TEST_ASSERT_TRUE(stepLink(open, {true, false, false, 1, kStationRetryMs, false}).actions.retryStation);
  TEST_ASSERT_TRUE(stepLink(open, {true, false, false, 1, kStationRetryMs, true}).actions.retryStation);
}

void test_no_retry_while_a_try_is_running() {
  const LinkState open{true, 0, 0};
  const LinkStep running = stepLink(open, {true, false, true, 0, 100000, false});
  TEST_ASSERT_FALSE(running.actions.retryStation);
  TEST_ASSERT_EQUAL_UINT32(100000, running.state.lastStationAttemptMs);
  TEST_ASSERT_FALSE(stepLink(running.state, {true, false, false, 0, 100000 + kStationRetryMs - 1, false}).actions.retryStation);
  TEST_ASSERT_TRUE(stepLink(running.state, {true, false, false, 0, 100000 + kStationRetryMs, false}).actions.retryStation);
}

void test_access_point_closes_once_empty_after_reconnect() {
  const LinkState open{true, 0, 0};
  const LinkStep busy = stepLink(open, {true, true, false, 1, 5000, false});
  TEST_ASSERT_FALSE(busy.actions.stopAccessPoint);
  TEST_ASSERT_TRUE(busy.state.accessPointOn);
  const LinkStep empty = stepLink(busy.state, {true, true, false, 0, 6000, false});
  TEST_ASSERT_TRUE(empty.actions.stopAccessPoint);
  TEST_ASSERT_FALSE(empty.state.accessPointOn);
}

void test_millis_wrap_does_not_open_access_point() {
  const LinkState state = initialLinkState(0xFFFFF000u, false);
  TEST_ASSERT_FALSE(stepLink(state, {true, false, false, 0, 0x00000100u, false}).actions.startAccessPoint);
  const uint32_t dueMs = 0xFFFFF000u + kAccessPointDelayMs;
  TEST_ASSERT_TRUE(stepLink(state, {true, false, false, 0, dueMs, false}).actions.startAccessPoint);
}

void test_always_on_open_from_boot_is_not_started_again() {
  const LinkState boot = initialLinkState(1000, true);
  TEST_ASSERT_TRUE(boot.accessPointOn);
  const LinkStep waiting = stepLink(boot, {true, false, false, 0, 1100, true});
  TEST_ASSERT_FALSE(waiting.actions.startAccessPoint);
  TEST_ASSERT_FALSE(waiting.actions.retryStation);
  TEST_ASSERT_TRUE(stepLink(boot, {true, false, false, 0, 1000 + kStationRetryMs, true}).actions.retryStation);
  const LinkStep connected = stepLink(boot, {true, true, false, 0, 1100, true});
  TEST_ASSERT_FALSE(connected.actions.startAccessPoint);
  TEST_ASSERT_FALSE(connected.actions.stopAccessPoint);
  TEST_ASSERT_TRUE(connected.state.accessPointOn);
}

void test_last_try_names_the_reason() {
  TEST_ASSERT_EQUAL_STRING("network not found (code 201)", disconnectReasonText(201).c_str());
  TEST_ASSERT_EQUAL_STRING("password handshake failed (code 15)", disconnectReasonText(15).c_str());
  TEST_ASSERT_EQUAL_STRING("router did not answer (code 39)", disconnectReasonText(39).c_str());
  TEST_ASSERT_EQUAL_STRING("failed (code 1)", disconnectReasonText(1).c_str());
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

void test_led_signal_follows_the_connections() {
  TEST_ASSERT_TRUE(linkSignal(false, false, 0) == LinkSignal::PoweredOn);
  TEST_ASSERT_TRUE(linkSignal(false, true, 0) == LinkSignal::RecoveryWaiting);
  TEST_ASSERT_TRUE(linkSignal(false, true, 1) == LinkSignal::RecoveryJoined);
  TEST_ASSERT_TRUE(linkSignal(true, false, 0) == LinkSignal::HomeWifi);
  TEST_ASSERT_TRUE(linkSignal(true, true, 0) == LinkSignal::HomeWifi);
  TEST_ASSERT_TRUE(linkSignal(true, true, 1) == LinkSignal::RecoveryJoined);
}

void test_blue_led_is_solid_on_home_wifi() {
  TEST_ASSERT_TRUE(blueLedLit(LinkSignal::HomeWifi, 0));
  TEST_ASSERT_TRUE(blueLedLit(LinkSignal::HomeWifi, 499));
  TEST_ASSERT_TRUE(blueLedLit(LinkSignal::HomeWifi, 750));
}

void test_blue_led_blinks_slowly_while_waiting() {
  for (const LinkSignal signal : {LinkSignal::PoweredOn, LinkSignal::RecoveryWaiting}) {
    TEST_ASSERT_TRUE(blueLedLit(signal, 0));
    TEST_ASSERT_TRUE(blueLedLit(signal, 499));
    TEST_ASSERT_FALSE(blueLedLit(signal, 500));
    TEST_ASSERT_FALSE(blueLedLit(signal, 999));
    TEST_ASSERT_TRUE(blueLedLit(signal, 1000));
  }
}

void test_blue_led_blinks_fast_with_someone_on_recovery() {
  TEST_ASSERT_TRUE(blueLedLit(LinkSignal::RecoveryJoined, 0));
  TEST_ASSERT_TRUE(blueLedLit(LinkSignal::RecoveryJoined, 99));
  TEST_ASSERT_FALSE(blueLedLit(LinkSignal::RecoveryJoined, 100));
  TEST_ASSERT_FALSE(blueLedLit(LinkSignal::RecoveryJoined, 199));
  TEST_ASSERT_TRUE(blueLedLit(LinkSignal::RecoveryJoined, 200));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_without_ssid_access_point_starts_at_once);
  RUN_TEST(test_access_point_waits_twenty_seconds);
  RUN_TEST(test_connection_resets_the_wait);
  RUN_TEST(test_retry_comes_a_few_seconds_after_the_last_try);
  RUN_TEST(test_retry_also_with_a_phone_on_the_access_point);
  RUN_TEST(test_no_retry_while_a_try_is_running);
  RUN_TEST(test_access_point_closes_once_empty_after_reconnect);
  RUN_TEST(test_millis_wrap_does_not_open_access_point);
  RUN_TEST(test_always_on_open_from_boot_is_not_started_again);
  RUN_TEST(test_last_try_names_the_reason);
  RUN_TEST(test_networks_are_listed_strongest_first);
  RUN_TEST(test_a_name_heard_twice_keeps_the_strongest);
  RUN_TEST(test_hidden_networks_are_left_out);
  RUN_TEST(test_led_signal_follows_the_connections);
  RUN_TEST(test_blue_led_is_solid_on_home_wifi);
  RUN_TEST(test_blue_led_blinks_slowly_while_waiting);
  RUN_TEST(test_blue_led_blinks_fast_with_someone_on_recovery);
  return UNITY_END();
}
