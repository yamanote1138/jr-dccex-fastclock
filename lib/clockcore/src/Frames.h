#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>

// Splits a DCC-EX byte stream into frames. Emits the text between '<' and
// '>', trimmed. Text outside brackets is ignored, a '<' inside a frame starts
// a new frame, and frames longer than kMaxFrame characters are dropped.
class FrameSplitter {
 public:
  static constexpr size_t kMaxFrame = 128;

  void feed(const char* data, size_t len, const std::function<void(const std::string&)>& onFrame);

 private:
  std::string buf_;
  bool inFrame_ = false;
  bool overlong_ = false;
};

struct ClockFrame {
  int minutes;              // 0..1439
  std::optional<int> rate;  // absent when the station sends time only; <= 0 becomes 0
};

// Parses "jC mmmm" or "jC mmmm rr". Returns nullopt for any other frame.
std::optional<ClockFrame> parseClockFrame(const std::string& frame);

std::string formatSetClock(int minutes, int rate);
std::string formatQueryClock();
