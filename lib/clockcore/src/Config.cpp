#include "Config.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cctype>
#include <cstring>

static ConfigResult fail(const char* error) { return {false, Config{}, error}; }

static bool isNonEmptyString(JsonVariantConst v) {
  return v.is<const char*>() && v.as<const char*>()[0] != '\0';
}

// Parses "HH:MM" (00:00..23:59) into minutes after midnight.
static bool parseHHMM(const char* s, int& minute) {
  if (!s || std::strlen(s) != 5 || s[2] != ':') return false;
  for (int i : {0, 1, 3, 4})
    if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
  int h = (s[0] - '0') * 10 + (s[1] - '0');
  int m = (s[3] - '0') * 10 + (s[4] - '0');
  if (h > 23 || m > 59) return false;
  minute = h * 60 + m;
  return true;
}

ConfigResult parseConfig(const std::string& json) {
  JsonDocument doc;
  if (deserializeJson(doc, json) || !doc.is<JsonObjectConst>()) return fail("config is not valid JSON");

  Config c;
  JsonVariantConst wifi = doc["wifi"];
  if (!isNonEmptyString(wifi["ssid"])) return fail("wifi.ssid is missing");
  c.ssid = wifi["ssid"].as<const char*>();
  if (wifi["password"].is<const char*>()) c.password = wifi["password"].as<const char*>();

  if (isNonEmptyString(doc["hostname"])) c.hostname = doc["hostname"].as<const char*>();

  JsonVariantConst dccex = doc["dccex"];
  if (!isNonEmptyString(dccex["host"])) return fail("dccex.host is missing");
  c.host = dccex["host"].as<const char*>();
  if (!dccex["port"].isNull()) {
    if (!dccex["port"].is<int>() || dccex["port"].as<int>() < 1 || dccex["port"].as<int>() > 65535)
      return fail("dccex.port must be a number from 1 to 65535");
    c.port = static_cast<uint16_t>(dccex["port"].as<int>());
  }

  if (!doc["mode"].isNull()) {
    std::string mode = doc["mode"].is<const char*>() ? doc["mode"].as<const char*>() : "";
    if (mode == "follow") c.mode = Mode::Follow;
    else if (mode == "lead") c.mode = Mode::Lead;
    else return fail("mode must be \"follow\" or \"lead\"");
  }

  if (isNonEmptyString(doc["timezone"])) c.timezone = doc["timezone"].as<const char*>();

  JsonVariantConst lead = doc["lead"];
  if (!lead["start_time"].isNull() &&
      !parseHHMM(lead["start_time"].as<const char*>(), c.startMinute))
    return fail("lead.start_time must be HH:MM");

  if (!lead["rates"].isNull()) {
    JsonArrayConst arr = lead["rates"].as<JsonArrayConst>();
    if (arr.isNull() || arr.size() == 0) return fail("lead.rates must be whole numbers from 1 to 127");
    c.rates.clear();
    for (JsonVariantConst r : arr) {
      if (!r.is<int>() || r.as<int>() < 1 || r.as<int>() > 127)
        return fail("lead.rates must be whole numbers from 1 to 127");
      c.rates.push_back(r.as<int>());
    }
  }

  auto inRates = [&](int r) { return std::find(c.rates.begin(), c.rates.end(), r) != c.rates.end(); };
  if (!lead["default_rate"].isNull()) {
    if (!lead["default_rate"].is<int>() || !inRates(lead["default_rate"].as<int>()))
      return fail("lead.default_rate must be one of lead.rates");
    c.defaultRate = lead["default_rate"].as<int>();
  } else {
    c.defaultRate = inRates(4) ? 4 : c.rates[0];
  }

  return {true, c, ""};
}
