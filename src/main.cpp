// CYD fast clock for DCC-EX: wiring between the board, the network and the
// clock logic in lib/clockcore.
#include <Arduino.h>

#include <optional>

#include "Board.h"
#include "ClockView.h"
#include "Config.h"
#include "FaceRenderer.h"
#include "FollowClock.h"
#include "Frames.h"
#include "LeadClock.h"
#include "Net.h"
#include "Overlay.h"
#include "Storage.h"

LGFX lcd;
static FaceRenderer face;
static Net net;
static Config config;
static FollowClock follow;
static std::optional<LeadClock> lead;
static OverlayTimer overlayTimer;
static bool wasTouched = false;

static void setupTouch() {
  uint16_t cal[8];
  lgfx::touch_point_t tp;
  bool forced = lcd.getTouch(&tp) > 0;  // hold the screen during boot to recalibrate
  if (!forced && Storage::loadTouchCal(cal)) {
    lcd.setTouchCalibrate(cal);
    return;
  }
  face.showMessage("TOUCH SETUP", "Touch each arrow as it appears.");
  delay(1500);
  lcd.calibrateTouch(cal, TFT_WHITE, TFT_BLACK, 20);
  Storage::saveTouchCal(cal);
}

[[noreturn]] static void configError(const std::string& error) {
  face.showMessage("CONFIG ERROR", error + "\n\nUpload data/config.json with:\npio run -t uploadfs");
  Serial.printf("config error: %s\n", error.c_str());
  for (;;) delay(1000);
}

static void loadConfig() {
  std::string text;
  if (!Storage::loadConfigText(text)) configError("config.json is missing");
  ConfigResult r = parseConfig(text);
  if (!r.ok) configError(r.error);
  config = r.config;
}

static void setupNet() {
  net.onConnect([] {
    uint32_t ms = millis();
    Serial.println("link up");
    if (lead) {
      lead->onConnected(ms);
    } else {
      follow.onConnected(ms);
      net.send(formatQueryClock());
    }
  });
  net.onDisconnect([] {
    Serial.println("link down");
    follow.onDisconnected(millis());
  });
  net.onFrame([](const std::string& frame) {
    auto f = parseClockFrame(frame);
    if (!f) return;
    Serial.printf("frame <%s>\n", frame.c_str());
    if (lead) lead->onClockFrame(*f, millis());
    else follow.onClockFrame(*f, millis());
  });
  net.begin(config);
}

static ClockView currentView(uint32_t ms) {
  ClockView v = lead ? lead->view(ms) : follow.view(ms);
  if (v.mode == FaceMode::Real) {
    if (net.timeValid()) v.seconds = net.localSeconds();
    else v.mode = FaceMode::NoTime;
  }
  return v;
}

static NetStatus netStatus() {
  return {net.wifiUp(), net.linkUp(), config.host, config.port, follow.hasFrame(), follow.lastFrameMs()};
}

static OverlayModel overlayFor(const ClockView& v, uint32_t ms) {
  if (lead) return leadOverlay(v, lead->startMinute(), lead->conflict(ms), netStatus());
  return followOverlay(v, netStatus(), ms);
}

static void apply(Action a, uint32_t ms) {
  switch (a) {
    case Action::StartStop: lead->toggleRunning(ms); break;
    case Action::NextRate: lead->nextRate(ms); break;
    case Action::HourDown: lead->addMinutes(-60, ms); break;
    case Action::HourUp: lead->addMinutes(60, ms); break;
    case Action::MinDown: lead->addMinutes(-1, ms); break;
    case Action::MinUp: lead->addMinutes(1, ms); break;
    case Action::Reset: lead->reset(ms); break;
    case Action::None: break;
  }
}

// A tap while hidden shows the overlay. A tap on a button acts and keeps it
// open; a tap anywhere else hides it.
static void handleTouch(const ClockView& v, uint32_t ms) {
  int x = 0, y = 0;
  bool touched = readTouch(x, y);
  bool pressed = touched && !wasTouched;
  wasTouched = touched;
  if (!pressed) return;

  if (!overlayTimer.visible(ms)) {
    overlayTimer.show(ms);
    return;
  }
  Action a = hitTest(overlayFor(v, ms), x, y);
  Serial.printf("tap at %d,%d -> action %d\n", x, y, static_cast<int>(a));
  if (a == Action::None) {
    overlayTimer.hide();
  } else {
    apply(a, ms);
    overlayTimer.show(ms);
  }
}

void setup() {
  Serial.begin(115200);
  lcd.init();
  lcd.setRotation(kRotation);
  lcd.setBrightness(kBacklight);
  face.begin();
  setupTouch();
  loadConfig();

  if (config.mode == Mode::Lead) {
    lead.emplace(config.rates, config.startMinute, config.defaultRate);
    LeadState saved;
    if (Storage::loadLeadState(saved)) lead->restore(saved, millis());
  }
  setupNet();
  Serial.printf("fast clock running (%s mode), free heap %u\n",
                config.mode == Mode::Lead ? "lead" : "follow", ESP.getFreeHeap());
}

void loop() {
  uint32_t ms = millis();
  net.loop(ms);

  if (lead) {
    if (net.linkUp()) {
      if (auto msg = lead->poll(ms)) {
        net.send(*msg);
        Serial.printf("sent %s\n", msg->c_str());
      }
    }
    if (lead->takeSaveRequest(ms)) Storage::saveLeadState(lead->state(ms));
  }

  ClockView v = currentView(ms);
  handleTouch(v, ms);
  if (overlayTimer.visible(ms)) {
    v = currentView(ms);  // a button may have changed the time
    OverlayModel m = overlayFor(v, ms);
    face.draw(handAngles(v), faceLabel(v), &m);
  } else {
    face.draw(handAngles(v), faceLabel(v), nullptr);
  }
}
