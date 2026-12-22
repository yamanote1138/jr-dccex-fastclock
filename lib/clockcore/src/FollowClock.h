#pragma once

#include <cstdint>

#include "ClockView.h"
#include "Frames.h"

// Follow mode: shows the fast time the command station broadcasts. For a
// Real view the caller fills in the seconds from NTP.
class FollowClock {
 public:
  // No frame for this many fast seconds means the master paused or left.
  static constexpr uint32_t kStallFastMs = 180000;
  static constexpr double kMinuteEnd = 59.9;

  void onConnected(uint32_t ms);
  void onDisconnected(uint32_t ms);
  void onClockFrame(const ClockFrame& f, uint32_t ms);
  ClockView view(uint32_t ms) const;

  bool hasFrame() const { return hasFrame_; }
  uint32_t lastFrameMs() const { return frameMs_; }
  int rate() const { return rateKnown_ ? rate_ : 0; }

 private:
  bool connected_ = false;
  bool hasFrame_ = false;
  bool rateKnown_ = false;
  int rate_ = 0;
  int frameMinute_ = 0;
  uint32_t frameMs_ = 0;
};
