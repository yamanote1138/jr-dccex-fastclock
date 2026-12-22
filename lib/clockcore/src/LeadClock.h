#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ClockView.h"
#include "FastTime.h"
#include "Frames.h"

struct LeadState {
  int minute;
  int rate;
  bool running;
};

// Lead mode: this clock keeps fast time and sends it to the command station.
class LeadClock {
 public:
  static constexpr uint32_t kConflictMs = 60000;
  static constexpr uint32_t kSaveIntervalMs = 60000;  // limits flash wear while running

  LeadClock(std::vector<int> rates, int startMinute, int defaultRate);

  // Always comes back stopped. A rate not in the list becomes the default.
  void restore(const LeadState& s, uint32_t ms);
  LeadState state(uint32_t ms) const;

  void toggleRunning(uint32_t ms);
  void nextRate(uint32_t ms);
  void addMinutes(int delta, uint32_t ms);  // wraps at midnight, zeroes seconds
  void reset(uint32_t ms);                  // start time, stopped
  void onConnected(uint32_t ms);

  // The next <JC mmmm rr> to send, if any: once after a connect or user
  // action, and once per fast minute while running. The rate is 0 while stopped.
  std::optional<std::string> poll(uint32_t ms);

  // A broadcast minute we did not send means another master is active.
  void onClockFrame(const ClockFrame& f, uint32_t ms);
  bool conflict(uint32_t ms) const;

  // True when the state should be written to flash now.
  bool takeSaveRequest(uint32_t ms);

  ClockView view(uint32_t ms) const;
  int startMinute() const { return startMinute_; }

 private:
  void userAction();
  bool inRates(int rate) const;

  std::vector<int> rates_;
  int startMinute_;
  int defaultRate_;
  FastTime time_;
  bool sendPending_ = false;
  int lastSentMinute_ = -1;
  bool conflictActive_ = false;
  uint32_t conflictUntil_ = 0;
  bool saveRequested_ = false;
  uint32_t lastSaveMs_ = 0;
  int lastSavedMinute_ = -1;
};
