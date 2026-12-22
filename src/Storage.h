#pragma once

#include <cstdint>
#include <string>

#include "LeadClock.h"

// LittleFS holds /config.json; Preferences (namespace "fastclock") holds the
// lead-mode state and the touch calibration.
namespace Storage {
bool loadConfigText(std::string& out);
bool loadLeadState(LeadState& out);
void saveLeadState(const LeadState& s);
bool loadTouchCal(uint16_t cal[8]);
void saveTouchCal(const uint16_t cal[8]);
}  // namespace Storage
