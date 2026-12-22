#include <unity.h>

#include "FastTime.h"

void setUp() {}
void tearDown() {}

// 06:15:00 at x4; 5 s later the fast time is 06:15:20.
void test_runs_at_rate() {
  FastTime t;
  t.set(22500, 1000);
  t.setRate(4, 1000);
  t.setRunning(true, 1000);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 22520.0, t.now(6000));
  TEST_ASSERT_EQUAL_INT(375, t.minute(6000));
}

void test_stopped_does_not_move() {
  FastTime t;
  t.set(22500, 1000);
  t.setRate(4, 1000);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 22500.0, t.now(60000));
}

// x4 for 5 s, then x12 for 5 s: 20 + 60 fast seconds.
void test_rate_change_keeps_time() {
  FastTime t;
  t.set(0, 0);
  t.setRate(4, 0);
  t.setRunning(true, 0);
  t.setRate(12, 5000);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 80.0, t.now(10000));
}

// 23:59:50 at x1; 15 s later the fast time is 00:00:05.
void test_wraps_at_midnight() {
  FastTime t;
  t.set(86390, 0);
  t.setRate(1, 0);
  t.setRunning(true, 0);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 5.0, t.now(15000));
  TEST_ASSERT_EQUAL_INT(0, t.minute(15000));
}

// Anchor 10 ms before millis() wraps; 1000 ms later is ms = 990.
void test_millis_rollover() {
  FastTime t;
  t.set(100, 0xFFFFFFF6u);
  t.setRate(1, 0xFFFFFFF6u);
  t.setRunning(true, 0xFFFFFFF6u);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 101.0, t.now(990));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_runs_at_rate);
  RUN_TEST(test_stopped_does_not_move);
  RUN_TEST(test_rate_change_keeps_time);
  RUN_TEST(test_wraps_at_midnight);
  RUN_TEST(test_millis_rollover);
  return UNITY_END();
}
