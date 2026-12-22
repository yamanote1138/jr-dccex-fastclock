#include <unity.h>

#include "LeadClock.h"

void setUp() {}
void tearDown() {}

static LeadClock makeClock() { return LeadClock({1, 2, 3, 4, 6, 8, 10, 12}, 360, 4); }

static void assertState(int minute, int rate, bool running, const LeadState& s) {
  TEST_ASSERT_EQUAL_INT(minute, s.minute);
  TEST_ASSERT_EQUAL_INT(rate, s.rate);
  TEST_ASSERT_EQUAL(running, s.running);
}

static void assertSends(const char* expected, std::optional<std::string> got) {
  TEST_ASSERT_TRUE_MESSAGE(got.has_value(), expected);
  TEST_ASSERT_EQUAL_STRING(expected, got->c_str());
}

void test_initial() {
  LeadClock lc = makeClock();
  assertState(360, 4, false, lc.state(0));
  TEST_ASSERT_TRUE(lc.view(0).mode == FaceMode::Stopped);
}

void test_connect_sends() {
  LeadClock lc = makeClock();
  lc.onConnected(0);
  assertSends("<JC 360 0>", lc.poll(0));
  TEST_ASSERT_FALSE(lc.poll(1).has_value());
}

// At x4 a fast minute is 15 s of real time.
void test_running_sends_each_minute() {
  LeadClock lc = makeClock();
  lc.onConnected(0);
  lc.poll(0);
  lc.toggleRunning(0);
  assertSends("<JC 360 4>", lc.poll(0));
  TEST_ASSERT_FALSE(lc.poll(14999).has_value());
  assertSends("<JC 361 4>", lc.poll(15000));
}

void test_stopped_sends_nothing() {
  LeadClock lc = makeClock();
  lc.onConnected(0);
  lc.poll(0);
  TEST_ASSERT_FALSE(lc.poll(600000).has_value());
}

void test_add_minutes_wrap() {
  LeadClock lc = makeClock();
  lc.restore({0, 4, false}, 0);
  lc.addMinutes(-60, 0);
  TEST_ASSERT_EQUAL_INT(1380, lc.state(0).minute);
  lc.restore({1439, 4, false}, 0);
  lc.addMinutes(1, 0);
  TEST_ASSERT_EQUAL_INT(0, lc.state(0).minute);
}

void test_add_zeroes_seconds() {
  LeadClock lc = makeClock();
  lc.toggleRunning(0);
  lc.addMinutes(1, 10000);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 361 * 60.0, lc.view(10000).seconds);
}

void test_reset() {
  LeadClock lc = makeClock();
  lc.restore({500, 4, false}, 0);
  lc.toggleRunning(0);
  lc.reset(0);
  assertState(360, 4, false, lc.state(0));
  assertSends("<JC 360 0>", lc.poll(0));
}

void test_next_rate() {
  LeadClock lc = makeClock();
  for (int expected : {6, 8, 10, 12, 1}) {
    lc.nextRate(0);
    TEST_ASSERT_EQUAL_INT(expected, lc.state(0).rate);
  }
  lc.restore({360, 5, false}, 0);
  TEST_ASSERT_EQUAL_INT(4, lc.state(0).rate);
  lc.nextRate(0);
  TEST_ASSERT_EQUAL_INT(6, lc.state(0).rate);
}

void test_restore_stopped() {
  LeadClock lc = makeClock();
  lc.restore({700, 8, true}, 0);
  assertState(700, 8, false, lc.state(0));
}

void test_conflict() {
  LeadClock lc = makeClock();
  lc.onConnected(0);
  lc.poll(0);
  lc.onClockFrame({360, 0}, 10);  // the station's echo of our own send
  TEST_ASSERT_FALSE(lc.conflict(10));
  lc.onClockFrame({100, 2}, 20);
  TEST_ASSERT_TRUE(lc.conflict(20));
  TEST_ASSERT_FALSE(lc.conflict(60020));
}

// The warning must not come back when millis() has moved 2^31 ms on.
void test_conflict_expires_for_good() {
  LeadClock lc = makeClock();
  lc.onConnected(0);
  lc.poll(0);
  lc.onClockFrame({100, 2}, 20);
  lc.poll(70000);
  TEST_ASSERT_FALSE(lc.conflict(60020u + 0x80000001u));
}

void test_save_requests() {
  LeadClock lc = makeClock();
  lc.nextRate(0);
  TEST_ASSERT_TRUE(lc.takeSaveRequest(0));
  TEST_ASSERT_FALSE(lc.takeSaveRequest(0));

  LeadClock lc2({60}, 360, 60);  // one fast minute per real second
  lc2.toggleRunning(0);
  TEST_ASSERT_TRUE(lc2.takeSaveRequest(0));
  TEST_ASSERT_FALSE(lc2.takeSaveRequest(30000));
  TEST_ASSERT_TRUE(lc2.takeSaveRequest(60000));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_initial);
  RUN_TEST(test_connect_sends);
  RUN_TEST(test_running_sends_each_minute);
  RUN_TEST(test_stopped_sends_nothing);
  RUN_TEST(test_add_minutes_wrap);
  RUN_TEST(test_add_zeroes_seconds);
  RUN_TEST(test_reset);
  RUN_TEST(test_next_rate);
  RUN_TEST(test_restore_stopped);
  RUN_TEST(test_conflict);
  RUN_TEST(test_conflict_expires_for_good);
  RUN_TEST(test_save_requests);
  return UNITY_END();
}
