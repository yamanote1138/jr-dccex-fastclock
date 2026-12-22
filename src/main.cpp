// Temporary bring-up: the face running at x1 from the compile time, with
// touch calibration and tap positions printed over serial.
#include <Arduino.h>

#include "Board.h"
#include "ClockView.h"
#include "FaceRenderer.h"
#include "Storage.h"

LGFX lcd;
static FaceRenderer face;
static double startSec = 0;
static bool wasTouched = false;

static int parse2(const char* s) { return (s[0] - '0') * 10 + (s[1] - '0'); }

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

void setup() {
  Serial.begin(115200);
  lcd.init();
  lcd.setRotation(kRotation);
  lcd.setBrightness(kBacklight);
  face.begin();
  setupTouch();
  const char* t = __TIME__;
  startSec = parse2(t) * 3600 + parse2(t + 3) * 60 + parse2(t + 6);
  Serial.printf("bring-up running, free heap %u\n", ESP.getFreeHeap());
}

void loop() {
  ClockView v{FaceMode::Real, fmod(startSec + millis() / 1000.0, 86400.0), 1};
  face.draw(handAngles(v), faceLabel(v), nullptr);

  lgfx::touch_point_t tp;
  bool touched = lcd.getTouch(&tp) > 0;
  if (touched && !wasTouched) Serial.printf("tap at %d,%d\n", tp.x, tp.y);
  wasTouched = touched;
}
