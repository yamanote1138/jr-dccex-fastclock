#include "Overlay.h"

static int viewMinute(const ClockView& v) { return static_cast<int>(v.seconds / 60.0) % 1440; }

OverlayModel leadOverlay(const ClockView& v, int startMinute, bool conflict, const NetStatus& n) {
  bool running = v.mode == FaceMode::Fast;
  OverlayModel m;
  m.buttons = {
      {12, 12, 144, 52, Action::StartStop, running ? "STOP" : "START"},
      {164, 12, 144, 52, Action::NextRate, "RATE x" + std::to_string(v.rate)},
      {12, 76, 70, 52, Action::HourDown, "H -"},
      {86, 76, 70, 52, Action::HourUp, "H +"},
      {164, 76, 70, 52, Action::MinDown, "M -"},
      {238, 76, 70, 52, Action::MinUp, "M +"},
      {12, 140, 144, 52, Action::Reset, "RESET " + formatHHMM(startMinute)},
  };
  m.status = {
      formatHHMM(viewMinute(v)) + (running ? " x" + std::to_string(v.rate) : " stopped"),
      n.host + (n.linkUp ? ": OK" : ": offline"),
  };
  if (conflict) m.warning = "Another master is sending time";
  else if (!n.wifiUp) m.warning = "WiFi not connected";
  return m;
}

OverlayModel followOverlay(const ClockView& v, const NetStatus& n, uint32_t ms) {
  OverlayModel m;
  m.status.push_back("FOLLOW MODE");
  m.status.push_back("Station: " + n.host + ":" + std::to_string(n.port));
  if (!n.wifiUp) m.status.push_back("WiFi: not connected");
  else m.status.push_back(n.linkUp ? "Link: connected" : "Link: offline");
  m.status.push_back(v.rate > 0 ? "Rate: x" + std::to_string(v.rate) : "Rate: unknown");
  m.status.push_back(n.hasFrame ? "Last update: " + std::to_string((ms - n.lastFrameMs) / 1000) + " s ago"
                                : "Last update: none");
  return m;
}

Action hitTest(const OverlayModel& m, int x, int y) {
  for (const Button& b : m.buttons)
    if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return b.action;
  return Action::None;
}
