#include "Net.h"

#include <lwip/sockets.h>

#include <ESPmDNS.h>
#include <sys/time.h>
#include <time.h>

static bool endsWith(const std::string& s, const std::string& suffix) {
  return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

void Net::begin(const Config& c) {
  config_ = c;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(c.hostname.c_str());
  WiFi.setAutoReconnect(true);
  WiFi.begin(c.ssid.c_str(), c.password.c_str());
  configTzTime(c.timezone.c_str(), "pool.ntp.org", "time.nist.gov");
}

bool Net::wifiUp() const { return WiFi.status() == WL_CONNECTED; }

void Net::dropLink() {
  client_.stop();
  if (linked_) {
    Serial.println("net: station link dropped");
    linked_ = false;
    if (onDisconnect_) onDisconnect_();
  }
}

bool Net::tryConnect() {
  IPAddress ip;
  if (endsWith(config_.host, ".local")) {
    // WiFiClient does not resolve mDNS names itself.
    ip = MDNS.queryHost(config_.host.substr(0, config_.host.size() - 6).c_str(), 2000);
    if (ip == IPAddress()) {
      Serial.printf("net: cannot resolve %s\n", config_.host.c_str());
      return false;
    }
  } else if (!WiFi.hostByName(config_.host.c_str(), ip)) {
    Serial.printf("net: cannot resolve %s\n", config_.host.c_str());
    return false;
  }
  if (!client_.connect(ip, config_.port, 2000)) {
    Serial.printf("net: no answer from %s:%u\n", ip.toString().c_str(), config_.port);
    return false;
  }
  client_.setNoDelay(true);
  // A station that loses power or reboots sends no FIN, and in follow mode we
  // send nothing after the first <JC>, so connected() would stay true forever.
  // Keepalive probes find the dead peer in about 25 s (10 s idle, then three
  // probes 5 s apart), and connected() then turns false.
  int on = 1, idle = 10, interval = 5, count = 3;
  client_.setSocketOption(SOL_SOCKET, SO_KEEPALIVE, &on, sizeof on);
  client_.setSocketOption(IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof idle);
  client_.setSocketOption(IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof interval);
  client_.setSocketOption(IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof count);
  return true;
}

void Net::loop(uint32_t ms) {
  if (!wifiUp()) {
    dropLink();
    return;
  }
  if (!mdnsStarted_) {
    mdnsStarted_ = MDNS.begin(config_.hostname.c_str());
    Serial.printf("net: WiFi up, %s.local at %s\n", config_.hostname.c_str(), WiFi.localIP().toString().c_str());
  }

  if (linked_) {
    if (!client_.connected()) {
      dropLink();
      nextAttemptMs_ = ms + backoffMs_;
      return;
    }
    char buf[128];
    while (client_.available()) {
      int n = client_.read(reinterpret_cast<uint8_t*>(buf), sizeof buf);
      if (n <= 0) break;
      splitter_.feed(buf, n, [this](const std::string& f) {
        if (onFrame_) onFrame_(f);
      });
    }
    return;
  }

  if (static_cast<int32_t>(ms - nextAttemptMs_) < 0) return;
  if (tryConnect()) {
    linked_ = true;
    backoffMs_ = kMinBackoffMs;
    splitter_ = FrameSplitter();
    if (onConnect_) onConnect_();
  } else {
    nextAttemptMs_ = ms + backoffMs_;
    backoffMs_ = backoffMs_ * 2 > kMaxBackoffMs ? kMaxBackoffMs : backoffMs_ * 2;
  }
}

bool Net::send(const std::string& s) {
  if (!linked_) return false;
  return client_.write(reinterpret_cast<const uint8_t*>(s.data()), s.size()) == s.size();
}

bool Net::timeValid() const {
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  return t.tm_year + 1900 >= 2024;
}

double Net::localSeconds() const {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  time_t secs = tv.tv_sec;
  struct tm t;
  localtime_r(&secs, &t);
  return t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec + tv.tv_usec / 1e6;
}
