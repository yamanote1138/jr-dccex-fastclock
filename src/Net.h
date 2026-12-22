#pragma once

#include <WiFi.h>

#include <cstdint>
#include <functional>
#include <string>

#include "Config.h"
#include "Frames.h"

// WiFi, mDNS, NTP and the TCP link to the command station, with reconnect
// backoff. Call loop() often; callbacks run from inside loop().
class Net {
 public:
  void begin(const Config& c);
  void loop(uint32_t ms);

  bool wifiUp() const;
  bool linkUp() const { return linked_; }
  bool send(const std::string& s);

  void onConnect(std::function<void()> f) { onConnect_ = std::move(f); }
  void onDisconnect(std::function<void()> f) { onDisconnect_ = std::move(f); }
  void onFrame(std::function<void(const std::string&)> f) { onFrame_ = std::move(f); }

  // Real time from NTP, in the configured timezone.
  bool timeValid() const;
  double localSeconds() const;

 private:
  void dropLink();
  bool tryConnect();

  static constexpr uint32_t kMinBackoffMs = 1000;
  static constexpr uint32_t kMaxBackoffMs = 30000;

  Config config_;
  WiFiClient client_;
  FrameSplitter splitter_;
  bool linked_ = false;
  bool mdnsStarted_ = false;
  uint32_t backoffMs_ = kMinBackoffMs;
  uint32_t nextAttemptMs_ = 0;
  std::function<void()> onConnect_, onDisconnect_;
  std::function<void(const std::string&)> onFrame_;
};
