#pragma once

#include <cstdint>
#include <string>
#include <vector>

enum class Mode { Follow, Lead };

struct Config {
  std::string ssid, password, hostname = "fastclock", host;
  uint16_t port = 2560;
  Mode mode = Mode::Follow;
  std::string timezone = "UTC0";  // POSIX TZ string
  int startMinute = 360;          // lead.start_time, minutes after midnight
  std::vector<int> rates{1, 2, 3, 4, 6, 8, 10, 12};
  int defaultRate = 4;
};

struct ConfigResult {
  bool ok;
  Config config;
  std::string error;  // one plain sentence for the screen when !ok
};

ConfigResult parseConfig(const std::string& json);
