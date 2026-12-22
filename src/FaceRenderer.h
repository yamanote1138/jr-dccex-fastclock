#pragma once

#include <string>

#include "ClockView.h"
#include "Overlay.h"

// Draws the clock in 320x40 bands: the face image from flash, then the label,
// hands and cap, or the overlay on top. No full-screen buffer, no flicker.
class FaceRenderer {
 public:
  void begin();
  void draw(const HandAngles& h, const std::string& label, const OverlayModel* overlay);
  // A plain screen for errors: a title and body text that wraps.
  void showMessage(const char* title, const std::string& body);
};
