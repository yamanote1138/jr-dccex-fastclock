// Throwaway spike: the JR-style clock face running on the CYD.
//
// The static face is a pre-rendered image in flash (face_image.h). Each frame
// is drawn in horizontal bands: copy the band from the image, draw the hands
// into it, push it to the screen. No full-screen buffer, no flicker.
// Time starts from the compile time. Tap the screen to change the rate.

#include <Arduino.h>
#include <LovyanGFX.hpp>
#include <math.h>

#include "face_image.h"

class LGFX : public lgfx::LGFX_Device {
#ifdef PANEL_ST7789
  lgfx::Panel_ST7789 _panel;
#else
  lgfx::Panel_ILI9341 _panel;
#endif
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
  lgfx::Touch_XPT2046 _touch;

public:
  LGFX() {
    auto b = _bus.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = 40000000;
    b.freq_read = 8000000;
    b.spi_3wire = false;
    b.use_lock = true;
    b.dma_channel = SPI_DMA_CH_AUTO;
    b.pin_sclk = 14;
    b.pin_mosi = 13;
    b.pin_miso = 12;
    b.pin_dc = 2;
    _bus.config(b);
    _panel.setBus(&_bus);

    // Proven on the owner's board: clone controller, landscape native, BGR.
    auto p = _panel.config();
    p.pin_cs = 15;
    p.pin_rst = -1;
    p.pin_busy = -1;
    p.panel_width = 320;
    p.panel_height = 240;
    p.memory_width = 320;
    p.memory_height = 240;
    p.readable = true;
    p.invert = false;
    p.rgb_order = true;
    p.bus_shared = false;
    _panel.config(p);

    auto l = _light.config();
    l.pin_bl = 21;
    l.invert = false;
    l.freq = 44100;
    l.pwm_channel = 7;
    _light.config(l);
    _panel.setLight(&_light);

    // Touch on its own SPI bus. Uncalibrated: this spike only needs "a tap".
    auto t = _touch.config();
    t.spi_host = SPI3_HOST;
    t.freq = 1000000;
    t.pin_sclk = 25;
    t.pin_mosi = 32;
    t.pin_miso = 39;
    t.pin_cs = 33;
    t.pin_int = 36;
    t.bus_shared = false;
    t.x_min = 300;
    t.x_max = 3900;
    t.y_min = 200;
    t.y_max = 3800;
    _touch.config(t);
    _panel.setTouch(&_touch);

    setPanel(&_panel);
  }
};

static LGFX lcd;
static LGFX_Sprite band(&lcd);

static constexpr int BAND_H = 40;
static constexpr uint16_t INK = 0x10A2;  // #161614
static const int RATES[] = {1, 4, 12, 60};
static int rateIndex = 0;

static double clockSec = 0;  // seconds since midnight, fast time
static uint32_t lastMs = 0;
static bool wasTouched = false;

// Live tuning over serial: b <0-255> backlight, s <x> saturation, g <x> gain,
// cb / cs / cg / cl / cz = cycle backlight / saturation / gain / logo / bezel,
// l <n> logo color, z <x> bezel gain, x = stop cycling.
static int backlight = 200;
static float saturation = 1.0f;
static float gain = 1.0f;
enum CycleMode { CYCLE_NONE, CYCLE_BACKLIGHT, CYCLE_SATURATION, CYCLE_GAIN, CYCLE_LOGO, CYCLE_BEZEL, CYCLE_PANEL };
static CycleMode cycle = CYCLE_NONE;
static const int BL_STEPS[] = {255, 200, 150, 110, 80, 55};
static const float SAT_STEPS[] = {1.0f, 0.9f, 0.8f, 0.7f, 0.6f};
static const float GAIN_STEPS[] = {1.0f, 0.92f, 0.85f, 0.78f, 0.7f};

// Logo green candidates, from the current emerald to Yamanote yellow-greens.
struct Rgb { uint8_t r, g, b; };
static const Rgb LOGO_STEPS[] = {
    {0x00, 0x9A, 0x44},  // 0: current emerald
    {0x3B, 0xA9, 0x35},  // 1
    {0x5D, 0xB5, 0x31},  // 2
    {0x80, 0xC2, 0x41},  // 3: Yamanote green, as often cited
    {0x9A, 0xCD, 0x32},  // 4: lighter Yamanote green
};
static const float BEZEL_STEPS[] = {1.0f, 0.85f, 0.7f, 0.55f, 0.4f};
static int logoIndex = 0;  // emerald: the Yamanote greens look gray on this panel

// Panel power/VCOM and gamma, from LovyanGFX's ILI9341 init and from
// TFT_eSPI's alternative "ILI9341_2" init (TFT_eSPI issue 1172).
struct PowerSet { uint8_t c0, c1, c5a, c5b, c7; };
static const PowerSet POWER_LGFX = {0x23, 0x10, 0x3E, 0x28, 0x86};
static const PowerSet POWER_ALT2 = {0x10, 0x00, 0x30, 0x30, 0xB7};
static const uint8_t GAMMA_LGFX_P[15] = {0x0F,0x31,0x2B,0x0C,0x0E,0x08,0x4E,0xF1,0x37,0x07,0x10,0x03,0x0E,0x09,0x00};
static const uint8_t GAMMA_LGFX_N[15] = {0x00,0x0E,0x14,0x03,0x11,0x07,0x31,0xC1,0x48,0x08,0x0F,0x0C,0x31,0x36,0x0F};
static const uint8_t GAMMA_ALT2_P[15] = {0x0F,0x2A,0x28,0x08,0x0E,0x08,0x54,0xA9,0x43,0x0A,0x0F,0x00,0x00,0x00,0x00};
static const uint8_t GAMMA_ALT2_N[15] = {0x00,0x15,0x17,0x07,0x11,0x06,0x2B,0x56,0x3C,0x05,0x10,0x0F,0x3F,0x3F,0x0F};
struct PanelPreset { const PowerSet *power; const uint8_t *gp; const uint8_t *gn; };
static const PanelPreset PANEL_STEPS[] = {
    {&POWER_LGFX, GAMMA_LGFX_P, GAMMA_LGFX_N},  // 0: LovyanGFX as is
    {&POWER_ALT2, GAMMA_ALT2_P, GAMMA_ALT2_N},  // 1: ILI9341_2
    {&POWER_LGFX, GAMMA_ALT2_P, GAMMA_ALT2_N},  // 2: LovyanGFX power, ILI9341_2 gamma
    {&POWER_ALT2, GAMMA_LGFX_P, GAMMA_LGFX_N},  // 3: ILI9341_2 power, LovyanGFX gamma
};
static int panelIndex = 0;

static void sendCmd(uint8_t cmd, const uint8_t *data, int len) {
  lcd.writeCommand(cmd);
  for (int i = 0; i < len; i++) lcd.writeData(data[i]);
}

static void applyPanel(int i) {
  const PanelPreset &pp = PANEL_STEPS[i];
  const uint8_t c5[2] = {pp.power->c5a, pp.power->c5b};
  lcd.startWrite();
  sendCmd(0xC0, &pp.power->c0, 1);
  sendCmd(0xC1, &pp.power->c1, 1);
  sendCmd(0xC5, c5, 2);
  sendCmd(0xC7, &pp.power->c7, 1);
  sendCmd(0xE0, pp.gp, 15);
  sendCmd(0xE1, pp.gn, 15);
  lcd.endWrite();
}
static float bezelGain = 1.0f;  // owner's 0.40 is now baked into face_image.h
static int cycleStep = 0;
static uint32_t cycleMs = 0;
static String serialLine;

// Adjust the band's face pixels toward gray (saturation) and darker (gain).
// Sprite memory holds byte-swapped RGB565.
static void tuneBand() {
  if (saturation == 1.0f && gain == 1.0f) return;
  uint16_t *px = (uint16_t *)band.getBuffer();
  int n = band.width() * band.height();
  for (int i = 0; i < n; i++) {
    uint16_t v = __builtin_bswap16(px[i]);
    float r = ((v >> 11) & 0x1F) * (255.0f / 31);
    float g = ((v >> 5) & 0x3F) * (255.0f / 63);
    float b = (v & 0x1F) * (255.0f / 31);
    float y = 0.299f * r + 0.587f * g + 0.114f * b;
    r = (y + (r - y) * saturation) * gain;
    g = (y + (g - y) * saturation) * gain;
    b = (y + (b - y) * saturation) * gain;
    uint16_t ri = constrain((int)(r * 31 / 255 + 0.5f), 0, 31);
    uint16_t gi = constrain((int)(g * 63 / 255 + 0.5f), 0, 63);
    uint16_t bi = constrain((int)(b * 31 / 255 + 0.5f), 0, 31);
    px[i] = __builtin_bswap16((ri << 11) | (gi << 5) | bi);
  }
}

static inline void unpack(uint16_t sw, float &r, float &g, float &b) {
  uint16_t v = __builtin_bswap16(sw);
  r = ((v >> 11) & 0x1F) * (255.0f / 31);
  g = ((v >> 5) & 0x3F) * (255.0f / 63);
  b = (v & 0x1F) * (255.0f / 31);
}

static inline uint16_t pack(float r, float g, float b) {
  uint16_t ri = constrain((int)(r * 31 / 255 + 0.5f), 0, 31);
  uint16_t gi = constrain((int)(g * 63 / 255 + 0.5f), 0, 63);
  uint16_t bi = constrain((int)(b * 31 / 255 + 0.5f), 0, 31);
  return __builtin_bswap16((ri << 11) | (gi << 5) | bi);
}

// Darken the bezel only, weighted by how much of each pixel is bezel.
static void darkenBezel(int y0) {
  if (bezelGain == 1.0f) return;
  uint16_t *px = (uint16_t *)band.getBuffer();
  for (int row = 0; row < BAND_H; row++) {
    const uint8_t *w = BEZEL_WEIGHT + (y0 + row) * FACE_W;
    uint16_t *line = px + row * FACE_W;
    for (int x = 0; x < FACE_W; x++) {
      if (!w[x]) continue;
      float k = 1.0f - (w[x] / 255.0f) * (1.0f - bezelGain);
      float r, g, b;
      unpack(line[x], r, g, b);
      line[x] = pack(r * k, g * k, b * k);
    }
  }
}

// Paint the JR logo in the chosen green, blended by its alpha mask.
static void paintLogo(int y0) {
  const Rgb &c = LOGO_STEPS[logoIndex];
  uint16_t *px = (uint16_t *)band.getBuffer();
  for (int ly = 0; ly < LOGO_H; ly++) {
    int row = LOGO_Y + ly - y0;
    if (row < 0 || row >= BAND_H) continue;
    for (int lx = 0; lx < LOGO_W; lx++) {
      uint8_t a = LOGO_ALPHA[ly * LOGO_W + lx];
      if (!a) continue;
      float t = a / 255.0f;
      uint16_t *p = px + row * FACE_W + LOGO_X + lx;
      float r, g, b;
      unpack(*p, r, g, b);
      *p = pack(r + (c.r - r) * t, g + (c.g - g) * t, b + (c.b - b) * t);
    }
  }
}

static void printState() {
  const Rgb &c = LOGO_STEPS[logoIndex];
  Serial.printf("backlight %d  saturation %.2f  gain %.2f  logo %d #%02X%02X%02X  bezel %.2f  panel %d\n",
                backlight, saturation, gain, logoIndex, c.r, c.g, c.b, bezelGain, panelIndex);
}

static void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') {
      serialLine += c;
      continue;
    }
    serialLine.trim();
    if (serialLine.length() == 0) continue;
    char cmd = serialLine[0];
    float val = serialLine.substring(1).toFloat();
    if (serialLine == "cb") { cycle = CYCLE_BACKLIGHT; cycleStep = -1; cycleMs = 0; }
    else if (serialLine == "cs") { cycle = CYCLE_SATURATION; cycleStep = -1; cycleMs = 0; }
    else if (serialLine == "cg") { cycle = CYCLE_GAIN; cycleStep = -1; cycleMs = 0; }
    else if (serialLine == "cl") { cycle = CYCLE_LOGO; cycleStep = -1; cycleMs = 0; }
    else if (serialLine == "cz") { cycle = CYCLE_BEZEL; cycleStep = -1; cycleMs = 0; }
    else if (serialLine == "cp") { cycle = CYCLE_PANEL; cycleStep = -1; cycleMs = 0; }
    else if (cmd == 'p') { panelIndex = constrain((int)val, 0, 3); applyPanel(panelIndex); }
    else if (cmd == 'l') { logoIndex = constrain((int)val, 0, (int)(sizeof LOGO_STEPS / sizeof LOGO_STEPS[0]) - 1); }
    else if (cmd == 'z') { bezelGain = val; }
    else if (cmd == 'x') { cycle = CYCLE_NONE; }
    else if (cmd == 'b') { backlight = constrain((int)val, 0, 255); lcd.setBrightness(backlight); }
    else if (cmd == 's') { saturation = val; }
    else if (cmd == 'g') { gain = val; }
    printState();
    serialLine = "";
  }
}

static void stepCycle() {
  if (cycle == CYCLE_NONE || millis() - cycleMs < 6000) return;
  cycleMs = millis();
  if (cycle == CYCLE_BACKLIGHT) {
    cycleStep = (cycleStep + 1) % (int)(sizeof BL_STEPS / sizeof BL_STEPS[0]);
    backlight = BL_STEPS[cycleStep];
    lcd.setBrightness(backlight);
  } else if (cycle == CYCLE_SATURATION) {
    cycleStep = (cycleStep + 1) % (int)(sizeof SAT_STEPS / sizeof SAT_STEPS[0]);
    saturation = SAT_STEPS[cycleStep];
  } else if (cycle == CYCLE_GAIN) {
    cycleStep = (cycleStep + 1) % (int)(sizeof GAIN_STEPS / sizeof GAIN_STEPS[0]);
    gain = GAIN_STEPS[cycleStep];
  } else if (cycle == CYCLE_LOGO) {
    cycleStep = (cycleStep + 1) % (int)(sizeof LOGO_STEPS / sizeof LOGO_STEPS[0]);
    logoIndex = cycleStep;
  } else if (cycle == CYCLE_BEZEL) {
    cycleStep = (cycleStep + 1) % (int)(sizeof BEZEL_STEPS / sizeof BEZEL_STEPS[0]);
    bezelGain = BEZEL_STEPS[cycleStep];
  } else {
    cycleStep = (cycleStep + 1) % (int)(sizeof PANEL_STEPS / sizeof PANEL_STEPS[0]);
    panelIndex = cycleStep;
    applyPanel(panelIndex);
  }
  printState();
}

static int parse2(const char *s) { return (s[0] - '0') * 10 + (s[1] - '0'); }

// Tapered hand from the tail (behind the center) to the tip.
static void hand(int y0, float deg, float len, float tail, float baseR, float tipR, uint16_t color) {
  float a = deg * DEG_TO_RAD;
  float dx = sinf(a), dy = -cosf(a);
  band.drawWedgeLine(FACE_CX - dx * tail, FACE_CY - dy * tail - y0,
                     FACE_CX + dx * len, FACE_CY + dy * len - y0,
                     baseR, tipR, color);
}

static void drawFrame() {
  double sec = fmod(clockSec, 60.0);
  double minute = fmod(clockSec / 60.0, 60.0);
  double hour = fmod(clockSec / 3600.0, 12.0);
  int rate = RATES[rateIndex];

  char label[16];
  if (cycle == CYCLE_BACKLIGHT) {
    snprintf(label, sizeof label, "LIGHT %d", backlight);
  } else if (cycle == CYCLE_SATURATION) {
    snprintf(label, sizeof label, "SAT %.1f", saturation);
  } else if (cycle == CYCLE_GAIN) {
    snprintf(label, sizeof label, "GAIN %.2f", gain);
  } else if (cycle == CYCLE_LOGO) {
    snprintf(label, sizeof label, "LOGO %d", logoIndex);
  } else if (cycle == CYCLE_BEZEL) {
    snprintf(label, sizeof label, "BEZEL %.2f", bezelGain);
  } else if (cycle == CYCLE_PANEL) {
    snprintf(label, sizeof label, "PANEL %d", panelIndex);
  } else if (rate == 1) {
    snprintf(label, sizeof label, "DEMO");
  } else {
    snprintf(label, sizeof label, "FAST x%d", rate);
  }

  for (int y0 = 0; y0 < FACE_H; y0 += BAND_H) {
    band.pushImage(0, -y0, FACE_W, FACE_H, FACE_RGB565);
    tuneBand();
    darkenBezel(y0);
    paintLogo(y0);

    band.setTextColor(INK);
    band.drawString(label, FACE_CX, FACE_CY + 36 - y0);

    hand(y0, hour * 30, 60, 23, 6.0f, 4.5f, INK);
    hand(y0, minute * 6, 92, 29, 4.75f, 2.75f, INK);
    hand(y0, sec * 6, 94, 14, 0.8f, 0.6f, INK);       // second hand
    hand(y0, sec * 6 + 180, 33, -14, 1.6f, 1.6f, INK);  // counterweight

    band.fillSmoothCircle(FACE_CX, FACE_CY - y0, 5.5f, 0x73AF);  // cap edge
    band.fillSmoothCircle(FACE_CX, FACE_CY - y0, 4.5f, 0xCE79);  // cap

    band.pushSprite(0, y0);
  }
}

void setup() {
  Serial.begin(115200);
  lcd.init();
  lcd.setRotation(6);
  lcd.setBrightness(backlight);

  band.setColorDepth(16);
  band.createSprite(FACE_W, BAND_H);
  // face_image.h holds plain RGB565; LovyanGFX assumes byte-swapped uint16 data otherwise.
  band.setSwapBytes(true);
  band.setFont(&fonts::FreeSansBold9pt7b);
  band.setTextSize(0.8f);
  band.setTextDatum(textdatum_t::middle_center);

  const char *t = __TIME__;  // "HH:MM:SS"
  clockSec = parse2(t) * 3600 + parse2(t + 3) * 60 + parse2(t + 6);
  lastMs = millis();
#ifdef PANEL_ST7789
  Serial.printf("teaser running (ST7789 setup), free heap %u\n", ESP.getFreeHeap());
#else
  Serial.printf("teaser running (ILI9341 setup), free heap %u\n", ESP.getFreeHeap());
#endif
}

void loop() {
  handleSerial();
  stepCycle();

  uint32_t now = millis();
  clockSec += (now - lastMs) / 1000.0 * RATES[rateIndex];
  if (clockSec >= 86400) clockSec -= 86400;
  lastMs = now;

  lgfx::touch_point_t tp;
  bool touched = lcd.getTouch(&tp) > 0;
  if (touched && !wasTouched) {
    rateIndex = (rateIndex + 1) % (sizeof RATES / sizeof RATES[0]);
    Serial.printf("tap at %d,%d -> rate x%d\n", tp.x, tp.y, RATES[rateIndex]);
  }
  wasTouched = touched;

  drawFrame();
}
