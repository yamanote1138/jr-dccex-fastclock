#include <unity.h>

#include <string>
#include <vector>

#include "Frames.h"

void setUp() {}
void tearDown() {}

static std::vector<std::string> collect(FrameSplitter& s, const std::string& data) {
  std::vector<std::string> out;
  s.feed(data.data(), data.size(), [&](const std::string& f) { out.push_back(f); });
  return out;
}

static void assertFrames(const std::vector<std::string>& expected, const std::vector<std::string>& got) {
  TEST_ASSERT_EQUAL_size_t(expected.size(), got.size());
  for (size_t i = 0; i < expected.size(); i++) TEST_ASSERT_EQUAL_STRING(expected[i].c_str(), got[i].c_str());
}

void test_split_across_reads() {
  FrameSplitter s;
  assertFrames({}, collect(s, "<jC 3"));
  assertFrames({"jC 375 4"}, collect(s, "75 4>"));
}

void test_two_frames_one_read() {
  FrameSplitter s;
  assertFrames({"p1", "jC 375 4"}, collect(s, "<p1><jC 375 4>\n"));
}

void test_junk_between_frames() {
  FrameSplitter s;
  assertFrames({"jC 1 2"}, collect(s, "abc<jC 1 2>xyz"));
}

void test_restart_on_open() {
  FrameSplitter s;
  assertFrames({"jC 2 3"}, collect(s, "<jC 1<jC 2 3>"));
}

void test_overlong_dropped() {
  FrameSplitter s;
  assertFrames({"jC 5 1"}, collect(s, "<" + std::string(200, 'a') + "><jC 5 1>"));
}

void test_parse_with_rate() {
  auto f = parseClockFrame("jC 375 4");
  TEST_ASSERT_TRUE(f.has_value());
  TEST_ASSERT_EQUAL_INT(375, f->minutes);
  TEST_ASSERT_TRUE(f->rate.has_value());
  TEST_ASSERT_EQUAL_INT(4, *f->rate);
}

void test_parse_without_rate() {
  auto f = parseClockFrame("jC  375");
  TEST_ASSERT_TRUE(f.has_value());
  TEST_ASSERT_EQUAL_INT(375, f->minutes);
  TEST_ASSERT_FALSE(f->rate.has_value());
}

void test_parse_wraps_minutes() {
  auto f = parseClockFrame("jC 1500 1");
  TEST_ASSERT_TRUE(f.has_value());
  TEST_ASSERT_EQUAL_INT(60, f->minutes);
}

void test_parse_rejects() {
  TEST_ASSERT_FALSE(parseClockFrame("jC -5 1").has_value());
  TEST_ASSERT_FALSE(parseClockFrame("jC abc").has_value());
  TEST_ASSERT_FALSE(parseClockFrame("jC").has_value());
  TEST_ASSERT_FALSE(parseClockFrame("p1").has_value());
  TEST_ASSERT_FALSE(parseClockFrame("l 3 0 0 0").has_value());
}

void test_parse_rate_zero() {
  auto f = parseClockFrame("jC 10 -1");
  TEST_ASSERT_TRUE(f.has_value());
  TEST_ASSERT_EQUAL_INT(0, *f->rate);
}

void test_format() {
  TEST_ASSERT_EQUAL_STRING("<JC 375 4>", formatSetClock(375, 4).c_str());
  TEST_ASSERT_EQUAL_STRING("<JC>", formatQueryClock().c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_split_across_reads);
  RUN_TEST(test_two_frames_one_read);
  RUN_TEST(test_junk_between_frames);
  RUN_TEST(test_restart_on_open);
  RUN_TEST(test_overlong_dropped);
  RUN_TEST(test_parse_with_rate);
  RUN_TEST(test_parse_without_rate);
  RUN_TEST(test_parse_wraps_minutes);
  RUN_TEST(test_parse_rejects);
  RUN_TEST(test_parse_rate_zero);
  RUN_TEST(test_format);
  return UNITY_END();
}
