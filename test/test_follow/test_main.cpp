#include <unity.h>

#include "FollowClock.h"

void setUp() {}
void tearDown() {}

static ClockFrame frame(int minutes, std::optional<int> rate) { return ClockFrame{minutes, rate}; }

void test_real_before_connect() {
  FollowClock f;
  TEST_ASSERT_TRUE(f.view(0).mode == FaceMode::Real);
}

void test_real_until_frame() {
  FollowClock f;
  f.onConnected(0);
  TEST_ASSERT_TRUE(f.view(5000).mode == FaceMode::Real);
}

void test_frame_runs() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(375, 4), 1000);
  ClockView v = f.view(6000);
  TEST_ASSERT_TRUE(v.mode == FaceMode::Fast);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 22520.0, v.seconds);
  TEST_ASSERT_EQUAL_INT(4, v.rate);
}

// Never runs into a minute the master has not sent.
void test_capped_at_minute_end() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(375, 4), 1000);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 22559.9, f.view(20000).seconds);
}

// 3 fast minutes at x4 is 45 s of real time.
void test_stalls_to_stopped() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(375, 4), 1000);
  TEST_ASSERT_TRUE(f.view(1000 + 45000).mode == FaceMode::Fast);
  ClockView v = f.view(1000 + 45001);
  TEST_ASSERT_TRUE(v.mode == FaceMode::Stopped);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 22500.0, v.seconds);
}

void test_no_rate_keeps_last() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(375, 4), 0);
  f.onClockFrame(frame(376, std::nullopt), 15000);
  TEST_ASSERT_EQUAL_INT(4, f.rate());
}

// A time with no rate (the reply to <JC>) shows the minute, stopped, until a
// broadcast tells us the rate. Frozen hands must not say FAST.
void test_no_rate_unknown() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(375, std::nullopt), 0);
  ClockView v = f.view(1000);
  TEST_ASSERT_TRUE(v.mode == FaceMode::Stopped);
  TEST_ASSERT_EQUAL_INT(0, v.rate);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 22500.0, v.seconds);
}

// A station that no master has set since boot answers <JC> with minute 0.
void test_unset_station_stays_real() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(0, std::nullopt), 100);
  TEST_ASSERT_TRUE(f.view(1000).mode == FaceMode::Real);
  TEST_ASSERT_FALSE(f.hasFrame());
}

// Newer stations include the rate in the reply, so an unset one says <jC 0 0>.
void test_unset_station_with_rate_zero_stays_real() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(0, 0), 100);
  TEST_ASSERT_TRUE(f.view(1000).mode == FaceMode::Real);
}

// A master that sets midnight broadcasts a rate, so that frame counts.
void test_midnight_with_rate_counts() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(0, 4), 100);
  TEST_ASSERT_TRUE(f.view(1000).mode == FaceMode::Fast);
}

// A restarted station may run at another rate; do not carry the old one over.
void test_reconnect_forgets_rate() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(375, 4), 0);
  f.onDisconnected(1000);
  f.onConnected(2000);
  f.onClockFrame(frame(400, std::nullopt), 2100);
  TEST_ASSERT_TRUE(f.view(3000).mode == FaceMode::Stopped);
  TEST_ASSERT_EQUAL_INT(0, f.rate());
}

void test_rate_zero_stops() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(375, 0), 0);
  TEST_ASSERT_TRUE(f.view(10).mode == FaceMode::Stopped);
}

void test_disconnect_real() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(375, 4), 1000);
  f.onDisconnected(2000);
  TEST_ASSERT_TRUE(f.view(2001).mode == FaceMode::Real);
}

void test_reconnect_waits() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(375, 4), 1000);
  f.onDisconnected(2000);
  f.onConnected(3000);
  TEST_ASSERT_TRUE(f.view(4000).mode == FaceMode::Real);
}

void test_midnight() {
  FollowClock f;
  f.onConnected(0);
  f.onClockFrame(frame(1439, 60), 0);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 86399.9, f.view(1000).seconds);
  f.onClockFrame(frame(0, 60), 1000);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0.0, f.view(1000).seconds);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_real_before_connect);
  RUN_TEST(test_real_until_frame);
  RUN_TEST(test_frame_runs);
  RUN_TEST(test_capped_at_minute_end);
  RUN_TEST(test_stalls_to_stopped);
  RUN_TEST(test_no_rate_keeps_last);
  RUN_TEST(test_no_rate_unknown);
  RUN_TEST(test_unset_station_stays_real);
  RUN_TEST(test_unset_station_with_rate_zero_stays_real);
  RUN_TEST(test_midnight_with_rate_counts);
  RUN_TEST(test_reconnect_forgets_rate);
  RUN_TEST(test_rate_zero_stops);
  RUN_TEST(test_disconnect_real);
  RUN_TEST(test_reconnect_waits);
  RUN_TEST(test_midnight);
  return UNITY_END();
}
