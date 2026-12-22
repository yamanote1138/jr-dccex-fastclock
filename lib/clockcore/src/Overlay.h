#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ClockView.h"

enum class Action { None, StartStop, NextRate, HourDown, HourUp, MinDown, MinUp, Reset };

// A button on the 320x240 screen.
struct Button {
  int16_t x, y, w, h;
  Action action;
  std::string text;
};

struct NetStatus {
  bool wifiUp;
  bool linkUp;
  std::string host;
  uint16_t port;
  bool hasFrame;
  uint32_t lastFrameMs;
};

struct OverlayModel {
  std::vector<Button> buttons;
  std::vector<std::string> status;  // lines of text
  std::string warning;              // bottom row, empty for none
};

OverlayModel leadOverlay(const ClockView& v, int startMinute, bool conflict, const NetStatus& n);
OverlayModel followOverlay(const ClockView& v, const NetStatus& n, uint32_t ms);
Action hitTest(const OverlayModel& m, int x, int y);

// Hides the overlay 10 s after the last show().
class OverlayTimer {
 public:
  static constexpr uint32_t kTimeoutMs = 10000;

  void show(uint32_t ms) {
    shown_ = true;
    shownMs_ = ms;
  }
  void hide() { shown_ = false; }
  bool visible(uint32_t ms) const { return shown_ && ms - shownMs_ < kTimeoutMs; }

 private:
  bool shown_ = false;
  uint32_t shownMs_ = 0;
};
