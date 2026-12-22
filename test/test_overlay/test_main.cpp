#include <unity.h>

#include <string>
#include <vector>

#include "Overlay.h"

void setUp() {}
void tearDown() {}

static NetStatus net(bool wifiUp = true, bool linkUp = true, bool hasFrame = false, uint32_t lastFrameMs = 0) {
  return {wifiUp, linkUp, "dccex-bench.local", 2560, hasFrame, lastFrameMs};
}

static const ClockView kStopped{FaceMode::Stopped, 375 * 60.0, 4};
static const ClockView kRunning{FaceMode::Fast, 375 * 60.0, 4};

static void assertLines(const std::vector<std::string>& expected, const std::vector<std::string>& got) {
  TEST_ASSERT_EQUAL_size_t(expected.size(), got.size());
  for (size_t i = 0; i < expected.size(); i++) TEST_ASSERT_EQUAL_STRING(expected[i].c_str(), got[i].c_str());
}

void test_lead_texts_stopped() {
  OverlayModel m = leadOverlay(kStopped, 360, false, net());
  std::vector<std::string> texts;
  for (const Button& b : m.buttons) texts.push_back(b.text);
  assertLines({"START", "RATE x4", "H -", "H +", "M -", "M +", "RESET 06:00"}, texts);
  assertLines({"06:15 stopped", "dccex-bench.local: OK"}, m.status);
  TEST_ASSERT_EQUAL_STRING("", m.warning.c_str());
}

void test_lead_texts_running() {
  OverlayModel m = leadOverlay(kRunning, 360, false, net());
  TEST_ASSERT_EQUAL_STRING("STOP", m.buttons[0].text.c_str());
  TEST_ASSERT_EQUAL_STRING("06:15 x4", m.status[0].c_str());
}

void test_lead_warnings() {
  TEST_ASSERT_EQUAL_STRING("Another master is sending time",
                           leadOverlay(kRunning, 360, true, net()).warning.c_str());
  TEST_ASSERT_EQUAL_STRING("WiFi not connected",
                           leadOverlay(kRunning, 360, false, net(false, false)).warning.c_str());
}

void test_follow_lines() {
  OverlayModel m = followOverlay(kRunning, net(true, true, true, 3000), 15000);
  assertLines({"FOLLOW MODE", "Station: dccex-bench.local:2560", "Link: connected", "Rate: x4",
               "Last update: 12 s ago"},
              m.status);
  TEST_ASSERT_EQUAL_size_t(0, m.buttons.size());
}

void test_follow_no_frame() {
  ClockView real{FaceMode::Real, 0, 0};
  OverlayModel m = followOverlay(real, net(true, false), 15000);
  TEST_ASSERT_EQUAL_STRING("Link: offline", m.status[2].c_str());
  TEST_ASSERT_EQUAL_STRING("Rate: unknown", m.status[3].c_str());
  TEST_ASSERT_EQUAL_STRING("Last update: none", m.status[4].c_str());
  TEST_ASSERT_EQUAL_STRING("WiFi: not connected", followOverlay(real, net(false, false), 0).status[2].c_str());
}

void test_hit_each_button() {
  OverlayModel m = leadOverlay(kStopped, 360, false, net());
  struct { int x, y; Action a; } cases[] = {
      {84, 38, Action::StartStop}, {236, 38, Action::NextRate}, {47, 102, Action::HourDown},
      {121, 102, Action::HourUp},  {199, 102, Action::MinDown}, {273, 102, Action::MinUp},
      {84, 166, Action::Reset},
  };
  for (auto& c : cases) TEST_ASSERT_TRUE(hitTest(m, c.x, c.y) == c.a);
}

void test_hit_outside() {
  TEST_ASSERT_TRUE(hitTest(leadOverlay(kStopped, 360, false, net()), 160, 230) == Action::None);
  TEST_ASSERT_TRUE(hitTest(followOverlay(kRunning, net(), 0), 160, 120) == Action::None);
}

void test_timer() {
  OverlayTimer t;
  t.show(1000);
  TEST_ASSERT_TRUE(t.visible(10999));
  TEST_ASSERT_FALSE(t.visible(11000));
  t.show(1000);
  t.hide();
  TEST_ASSERT_FALSE(t.visible(1001));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_lead_texts_stopped);
  RUN_TEST(test_lead_texts_running);
  RUN_TEST(test_lead_warnings);
  RUN_TEST(test_follow_lines);
  RUN_TEST(test_follow_no_frame);
  RUN_TEST(test_hit_each_button);
  RUN_TEST(test_hit_outside);
  RUN_TEST(test_timer);
  return UNITY_END();
}
