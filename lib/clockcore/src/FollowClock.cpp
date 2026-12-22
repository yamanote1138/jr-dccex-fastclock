#include "FollowClock.h"

#include <algorithm>

void FollowClock::onConnected(uint32_t) {
  connected_ = true;
  hasFrame_ = false;
  rateKnown_ = false;  // a restarted station may run at another rate
}

void FollowClock::onDisconnected(uint32_t) {
  connected_ = false;
  hasFrame_ = false;
}

void FollowClock::onClockFrame(const ClockFrame& f, uint32_t ms) {
  // The station's clock starts at minute 0, rate 0, and <JC> returns that
  // (older stations leave the rate out). It means no master has set the time
  // since boot, so keep showing real time. A running master that sets
  // midnight broadcasts a rate above 0, and that frame counts.
  if (!hasFrame_ && f.minutes == 0 && f.rate.value_or(0) == 0) return;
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
  // Without a rate the hands cannot move, so do not claim FAST.
  if (!rateKnown_ || rate_ == 0) return {FaceMode::Stopped, minuteStart, rate()};

  uint32_t elapsed = ms - frameMs_;
  if (elapsed > kStallFastMs / rate_) return {FaceMode::Stopped, minuteStart, rate_};

  double fastSec = elapsed / 1000.0 * rate_;
  return {FaceMode::Fast, minuteStart + std::min(fastSec, kMinuteEnd), rate_};
}
