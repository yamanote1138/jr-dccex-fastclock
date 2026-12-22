#include "Frames.h"

#include <sstream>
#include <vector>

static std::string trim(const std::string& s) {
  size_t b = s.find_first_not_of(" \t\r\n");
  if (b == std::string::npos) return "";
  size_t e = s.find_last_not_of(" \t\r\n");
  return s.substr(b, e - b + 1);
}

void FrameSplitter::feed(const char* data, size_t len,
                         const std::function<void(const std::string&)>& onFrame) {
  for (size_t i = 0; i < len; i++) {
    char c = data[i];
    if (c == '<') {
      buf_.clear();
      inFrame_ = true;
      overlong_ = false;
    } else if (!inFrame_) {
      continue;
    } else if (c == '>') {
      inFrame_ = false;
      if (!overlong_) onFrame(trim(buf_));
      buf_.clear();
    } else if (buf_.size() < kMaxFrame) {
      buf_ += c;
    } else {
      overlong_ = true;
    }
  }
}

// Parses a whole token as an int; rejects trailing characters.
static std::optional<int> toInt(const std::string& tok) {
  try {
    size_t used = 0;
    int v = std::stoi(tok, &used);
    if (used != tok.size()) return std::nullopt;
    return v;
  } catch (...) {
    return std::nullopt;
  }
}

std::optional<ClockFrame> parseClockFrame(const std::string& frame) {
  std::istringstream in(frame);
  std::vector<std::string> tokens;
  for (std::string t; in >> t;) tokens.push_back(t);
  if (tokens.size() < 2 || tokens.size() > 3 || tokens[0] != "jC") return std::nullopt;

  auto minutes = toInt(tokens[1]);
  if (!minutes || *minutes < 0) return std::nullopt;

  ClockFrame f{*minutes % 1440, std::nullopt};
  if (tokens.size() == 3) {
    auto rate = toInt(tokens[2]);
    if (!rate) return std::nullopt;
    f.rate = *rate > 0 ? *rate : 0;
  }
  return f;
}

std::string formatSetClock(int minutes, int rate) {
  return "<JC " + std::to_string(minutes) + " " + std::to_string(rate) + ">";
}

std::string formatQueryClock() { return "<JC>"; }
