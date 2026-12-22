#include "FaceRenderer.h"

#include <math.h>

#include "Board.h"
#include "generated/face_image.h"

static LGFX_Sprite band(&lcd);

static constexpr int kBandH = 40;
static const uint16_t kInk = lgfx::color565(0x16, 0x16, 0x14);
static const uint16_t kCapEdge = lgfx::color565(0x70, 0x74, 0x78);
static const uint16_t kCap = lgfx::color565(0xC8, 0xCC, 0xD0);
static const uint16_t kPanel = lgfx::color565(0x17, 0x1A, 0x1D);
static const uint16_t kButton = lgfx::color565(0x2B, 0x30, 0x32);
static const uint16_t kButtonText = lgfx::color565(0xD0, 0xEB, 0x01);
static const uint16_t kText = lgfx::color565(0xC8, 0xCC, 0xD0);

void FaceRenderer::begin() {
  band.setColorDepth(16);
  band.createSprite(FACE_W, kBandH);
  // face_image.h holds plain RGB565; LovyanGFX assumes byte-swapped uint16 data otherwise.
  band.setSwapBytes(true);
  band.setFont(&fonts::FreeSansBold9pt7b);
  band.setTextSize(0.8f);
}

// Tapered hand from the tail (behind the center) to the tip.
static void hand(int y0, float deg, float len, float tail, float baseR, float tipR) {
  float a = deg * DEG_TO_RAD;
  float dx = sinf(a), dy = -cosf(a);
  band.drawWedgeLine(FACE_CX - dx * tail, FACE_CY - dy * tail - y0, FACE_CX + dx * len,
                     FACE_CY + dy * len - y0, baseR, tipR, kInk);
}

static void drawClock(int y0, const HandAngles& h, const std::string& label) {
  band.pushImage(0, -y0, FACE_W, FACE_H, FACE_RGB565);
  band.setTextColor(kInk);
  band.setTextDatum(textdatum_t::middle_center);
  band.drawString(label.c_str(), FACE_CX, FACE_CY + 36 - y0);

  hand(y0, h.hourDeg, 60, 23, 6.0f, 4.5f);
  hand(y0, h.minuteDeg, 92, 29, 4.75f, 2.75f);
  if (h.showSecond) {
    hand(y0, h.secondDeg, 94, 14, 0.8f, 0.6f);
    hand(y0, h.secondDeg + 180, 33, -14, 1.6f, 1.6f);  // counterweight
  }
  band.fillSmoothCircle(FACE_CX, FACE_CY - y0, 5.5f, kCapEdge);
  band.fillSmoothCircle(FACE_CX, FACE_CY - y0, 4.5f, kCap);
}

static void drawOverlay(int y0, const OverlayModel& m) {
  band.fillSprite(kPanel);
  band.setTextDatum(textdatum_t::middle_center);
  band.setTextColor(kButtonText);
  for (const Button& b : m.buttons) {
    band.fillRoundRect(b.x, b.y - y0, b.w, b.h, 8, kButton);
    band.drawString(b.text.c_str(), b.x + b.w / 2, b.y + b.h / 2 - y0);
  }

  band.setTextDatum(textdatum_t::middle_left);
  band.setTextColor(kText);
  // Lead mode: status beside RESET. Follow mode (no buttons): a list from the top.
  bool lead = !m.buttons.empty();
  int x = lead ? 164 : 16;
  int y = lead ? 153 : 28;
  int step = lead ? 26 : 30;
  for (const std::string& line : m.status) {
    band.drawString(line.c_str(), x, y - y0);
    y += step;
  }
  if (!m.warning.empty()) {
    band.setTextColor(kButtonText);
    band.drawString(m.warning.c_str(), 12, 216 - y0);
  }
}

void FaceRenderer::draw(const HandAngles& h, const std::string& label, const OverlayModel* overlay) {
  for (int y0 = 0; y0 < FACE_H; y0 += kBandH) {
    if (overlay) drawOverlay(y0, *overlay);
    else drawClock(y0, h, label);
    band.pushSprite(0, y0);
  }
}

void FaceRenderer::showMessage(const char* title, const std::string& body) {
  lcd.fillScreen(kPanel);
  lcd.setTextWrap(true);
  lcd.setFont(&fonts::FreeSansBold9pt7b);
  lcd.setTextSize(1);
  lcd.setTextColor(kButtonText);
  lcd.setCursor(12, 16);
  lcd.println(title);
  lcd.setTextColor(kText);
  lcd.setCursor(12, 48);
  lcd.print(body.c_str());
}
