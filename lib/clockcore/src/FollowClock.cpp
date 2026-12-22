#include "FollowClock.h"

#include <algorithm>

void FollowClock::onConnected(uint32_t) {
  connected_ = true;
  hasFrame_ = false;
}

void FollowClock::onDisconnected(uint32_t) {
  connected_ = false;
  hasFrame_ = false;
}

void FollowClock::onClockFrame(const ClockFrame& f, uint32_t ms) {
  frameMinute_ = f.minutes;
  frameMs_ = ms;
  hasFrame_ = true;
  if (f.rate) {
    rate_ = *f.rate;
    rateKnown_ = true;
  }
}

ClockView FollowClock::view(uint32_t ms) const {
  if (!connected_ || !hasFrame_) return {FaceMode::Real, 0, rate()};

  double minuteStart = frameMinute_ * 60.0;
  if (rateKnown_ && rate_ == 0) return {FaceMode::Stopped, minuteStart, 0};

  uint32_t elapsed = ms - frameMs_;
  uint32_t stallMs = rateKnown_ ? kStallFastMs / rate_ : kStallFastMs;
  if (elapsed > stallMs) return {FaceMode::Stopped, minuteStart, rate()};

  double fastSec = rateKnown_ ? elapsed / 1000.0 * rate_ : 0.0;
  return {FaceMode::Fast, minuteStart + std::min(fastSec, kMinuteEnd), rate()};
}
