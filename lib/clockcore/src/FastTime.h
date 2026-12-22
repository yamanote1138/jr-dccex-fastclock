#pragma once

#include <cstdint>

constexpr double kDaySeconds = 86400.0;

// Fast time of day as an anchor plus a rate. All times are seconds of day
// in [0, 86400); `ms` is a millis() reading and may wrap.
class FastTime {
 public:
  void set(double fastSec, uint32_t ms);
  // Changing the rate or running state re-anchors at the current fast time.
  void setRate(int rate, uint32_t ms);
  void setRunning(bool running, uint32_t ms);

  double now(uint32_t ms) const;
  int minute(uint32_t ms) const;
  int rate() const { return rate_; }
  bool running() const { return running_; }

 private:
  double anchorSec_ = 0;
  uint32_t anchorMs_ = 0;
  int rate_ = 1;
  bool running_ = false;
};
