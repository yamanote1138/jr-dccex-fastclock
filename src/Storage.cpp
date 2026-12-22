#include "Storage.h"

#include <LittleFS.h>
#include <Preferences.h>

static constexpr const char* kNamespace = "fastclock";

bool Storage::loadConfigText(std::string& out) {
  if (!LittleFS.begin(false)) return false;
  File f = LittleFS.open("/config.json", "r");
  if (!f) return false;
  out.clear();
  out.reserve(f.size());
  while (f.available()) out += static_cast<char>(f.read());
  f.close();
  return true;
}

bool Storage::loadLeadState(LeadState& out) {
  Preferences p;
  p.begin(kNamespace, false);  // read-write: creates the namespace on first boot
  bool found = p.isKey("lead_min");
  if (found) out = {p.getInt("lead_min"), p.getInt("lead_rate"), false};
  p.end();
  return found;
}

void Storage::saveLeadState(const LeadState& s) {
  Preferences p;
  p.begin(kNamespace, false);
  p.putInt("lead_min", s.minute);
  p.putInt("lead_rate", s.rate);
  p.end();
}

bool Storage::loadTouchCal(uint16_t cal[8]) {
  Preferences p;
  p.begin(kNamespace, false);  // read-write: creates the namespace on first boot
  bool found = p.getBytesLength("touch_cal") == 8 * sizeof(uint16_t);
  if (found) p.getBytes("touch_cal", cal, 8 * sizeof(uint16_t));
  p.end();
  return found;
}

void Storage::saveTouchCal(const uint16_t cal[8]) {
  Preferences p;
  p.begin(kNamespace, false);
  p.putBytes("touch_cal", cal, 8 * sizeof(uint16_t));
  p.end();
}
