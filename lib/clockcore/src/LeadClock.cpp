#include "LeadClock.h"

#include <algorithm>

LeadClock::LeadClock(std::vector<int> rates, int startMinute, int defaultRate)
    : rates_(std::move(rates)), startMinute_(startMinute), defaultRate_(defaultRate) {
  time_.set(startMinute_ * 60.0, 0);
  time_.setRate(defaultRate_, 0);
}

bool LeadClock::inRates(int rate) const {
  return std::find(rates_.begin(), rates_.end(), rate) != rates_.end();
}

void LeadClock::userAction() {
  sendPending_ = true;
  saveRequested_ = true;
}

void LeadClock::restore(const LeadState& s, uint32_t ms) {
  time_.setRunning(false, ms);
  time_.set((((s.minute % 1440) + 1440) % 1440) * 60.0, ms);
  time_.setRate(inRates(s.rate) ? s.rate : defaultRate_, ms);
}

LeadState LeadClock::state(uint32_t ms) const {
  return {time_.minute(ms), time_.rate(), time_.running()};
}

void LeadClock::toggleRunning(uint32_t ms) {
  time_.setRunning(!time_.running(), ms);
  userAction();
}

void LeadClock::nextRate(uint32_t ms) {
  auto it = std::find(rates_.begin(), rates_.end(), time_.rate());
  int next = (it == rates_.end() || it + 1 == rates_.end()) ? rates_.front() : *(it + 1);
  time_.setRate(next, ms);
  userAction();
}

void LeadClock::addMinutes(int delta, uint32_t ms) {
  int m = ((time_.minute(ms) + delta) % 1440 + 1440) % 1440;
  time_.set(m * 60.0, ms);
  userAction();
}

void LeadClock::reset(uint32_t ms) {
  time_.setRunning(false, ms);
  time_.set(startMinute_ * 60.0, ms);
  userAction();
}

void LeadClock::onConnected(uint32_t) { sendPending_ = true; }

std::optional<std::string> LeadClock::poll(uint32_t ms) {
  // Clear an expired warning, so the signed compare in conflict() cannot turn
  // true again when millis() has moved 2^31 ms on.
  if (conflictActive_ && static_cast<int32_t>(conflictUntil_ - ms) <= 0) conflictActive_ = false;
  int m = time_.minute(ms);
  bool minuteTick = time_.running() && m != lastSentMinute_;
  if (!sendPending_ && !minuteTick) return std::nullopt;
  sendPending_ = false;
  lastSentMinute_ = m;
  return formatSetClock(m, time_.running() ? time_.rate() : 0);
}

void LeadClock::onClockFrame(const ClockFrame& f, uint32_t ms) {
  if (f.minutes == lastSentMinute_) return;
  conflictActive_ = true;
  conflictUntil_ = ms + kConflictMs;
}

bool LeadClock::conflict(uint32_t ms) const {
  return conflictActive_ && static_cast<int32_t>(conflictUntil_ - ms) > 0;
}

bool LeadClock::takeSaveRequest(uint32_t ms) {
  int m = time_.minute(ms);
  bool due = time_.running() && m != lastSavedMinute_ && ms - lastSaveMs_ >= kSaveIntervalMs;
  if (!saveRequested_ && !due) return false;
  saveRequested_ = false;
  lastSaveMs_ = ms;
  lastSavedMinute_ = m;
  return true;
}

ClockView LeadClock::view(uint32_t ms) const {
  return {time_.running() ? FaceMode::Fast : FaceMode::Stopped, time_.now(ms), time_.rate()};
}
