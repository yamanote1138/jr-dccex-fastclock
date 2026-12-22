#include "ClockView.h"

#include <cmath>
#include <cstdio>

std::string faceLabel(const ClockView& v) {
  switch (v.mode) {
    case FaceMode::NoTime: return "NO TIME";
    case FaceMode::Real: return "REAL";
    case FaceMode::Stopped: return "STOPPED";
    case FaceMode::Fast: return v.rate > 0 ? "FAST x" + std::to_string(v.rate) : "FAST";
  }
  return "";
}

HandAngles handAngles(const ClockView& v) {
  double s = v.seconds;
  HandAngles a;
  a.hourDeg = static_cast<float>(std::fmod(s, 43200.0) / 43200.0 * 360.0);
  a.minuteDeg = static_cast<float>(std::fmod(s, 3600.0) / 3600.0 * 360.0);
  a.secondDeg = static_cast<float>(std::fmod(s, 60.0) / 60.0 * 360.0);
  a.showSecond = v.mode == FaceMode::Real || (v.mode == FaceMode::Fast && v.rate > 0);
  return a;
}

std::string formatHHMM(int minute) {
  char buf[6];
  std::snprintf(buf, sizeof buf, "%02d:%02d", minute / 60, minute % 60);
  return buf;
}
