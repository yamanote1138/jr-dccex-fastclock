#include <unity.h>

#include "ClockView.h"

void setUp() {}
void tearDown() {}

void test_labels() {
  TEST_ASSERT_EQUAL_STRING("NO TIME", faceLabel({FaceMode::NoTime, 0, 0}).c_str());
  TEST_ASSERT_EQUAL_STRING("REAL", faceLabel({FaceMode::Real, 0, 0}).c_str());
  TEST_ASSERT_EQUAL_STRING("FAST x4", faceLabel({FaceMode::Fast, 0, 4}).c_str());
  TEST_ASSERT_EQUAL_STRING("FAST", faceLabel({FaceMode::Fast, 0, 0}).c_str());
  TEST_ASSERT_EQUAL_STRING("STOPPED", faceLabel({FaceMode::Stopped, 0, 4}).c_str());
}

void test_angles_noon() {
  HandAngles a = handAngles({FaceMode::Real, 0, 1});
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, a.hourDeg);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, a.minuteDeg);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, a.secondDeg);
}

// 12:53:23, the time in the reference photo.
void test_angles_1253() {
  HandAngles a = handAngles({FaceMode::Real, 46403, 1});
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 26.69f, a.hourDeg);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 320.3f, a.minuteDeg);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 138.0f, a.secondDeg);
}

void test_second_hidden() {
  TEST_ASSERT_FALSE(handAngles({FaceMode::Stopped, 0, 4}).showSecond);
  TEST_ASSERT_FALSE(handAngles({FaceMode::Fast, 0, 0}).showSecond);
  TEST_ASSERT_TRUE(handAngles({FaceMode::Real, 0, 0}).showSecond);
  TEST_ASSERT_TRUE(handAngles({FaceMode::Fast, 0, 4}).showSecond);
}

void test_hhmm() {
  TEST_ASSERT_EQUAL_STRING("06:05", formatHHMM(365).c_str());
  TEST_ASSERT_EQUAL_STRING("00:00", formatHHMM(0).c_str());
  TEST_ASSERT_EQUAL_STRING("23:59", formatHHMM(1439).c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_labels);
  RUN_TEST(test_angles_noon);
  RUN_TEST(test_angles_1253);
  RUN_TEST(test_second_hidden);
  RUN_TEST(test_hhmm);
  return UNITY_END();
}
