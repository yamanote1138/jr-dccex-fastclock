#include "FastTime.h"

#include <cmath>

static double wrapDay(double sec) {
  double s = std::fmod(sec, kDaySeconds);
  return s < 0 ? s + kDaySeconds : s;
}

void FastTime::set(double fastSec, uint32_t ms) {
  anchorSec_ = wrapDay(fastSec);
  anchorMs_ = ms;
}

void FastTime::setRate(int rate, uint32_t ms) {
  set(now(ms), ms);
  rate_ = rate;
}

void FastTime::setRunning(bool running, uint32_t ms) {
  set(now(ms), ms);
  running_ = running;
}

double FastTime::now(uint32_t ms) const {
  if (!running_) return anchorSec_;
  uint32_t elapsedMs = ms - anchorMs_;  // unsigned: safe across millis() wrap
  return wrapDay(anchorSec_ + elapsedMs / 1000.0 * rate_);
}

int FastTime::minute(uint32_t ms) const {
  return static_cast<int>(now(ms) / 60.0) % 1440;
}
