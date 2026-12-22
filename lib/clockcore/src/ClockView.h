#pragma once

#include <string>

enum class FaceMode { NoTime, Real, Fast, Stopped };

// What the face shows: a mode, a time of day in seconds, and the fast rate
// (0 = unknown or not fast).
struct ClockView {
  FaceMode mode;
  double seconds;
  int rate;
};

// The status label under the center. ASCII "x": the label font has no "×".
std::string faceLabel(const ClockView& v);

// Degrees clockwise from 12 o'clock.
struct HandAngles {
  float hourDeg, minuteDeg, secondDeg;
  bool showSecond;
};

HandAngles handAngles(const ClockView& v);

std::string formatHHMM(int minute);
