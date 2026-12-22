// Throwaway spike: read the CYD display controller ID and show test colors.
//
// ILI9341: 0xD3 reads back 00 93 41; 0x04 reads 00 00 00 on many clones.
// ST7789:  0x04 reads 85 85 52; 0xD3 is not supported.

#include <Arduino.h>
#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 _panel;
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;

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

    auto p = _panel.config();
    p.pin_cs = 15;
    p.pin_rst = -1;
    p.pin_busy = -1;
    // The photo showed this panel scans natively in landscape.
    p.panel_width = 320;
    p.panel_height = 240;
    p.memory_width = 320;
    p.memory_height = 240;
    p.readable = true;
    p.invert = false;
    p.rgb_order = true;  // photo showed red and blue swapped
    p.bus_shared = false;
    _panel.config(p);

    auto l = _light.config();
    l.pin_bl = 21;
    l.invert = false;
    l.freq = 44100;
    l.pwm_channel = 7;
    _light.config(l);
    _panel.setLight(&_light);

    setPanel(&_panel);
  }
};

static LGFX lcd;

static void dump(uint8_t cmd, uint8_t len) {
  Serial.printf("cmd 0x%02X:", cmd);
  lcd.startWrite();
  for (uint8_t i = 0; i < len; i++) {
    Serial.printf(" %02X", (unsigned)(lcd.getPanel()->readCommand(cmd, i, 1) & 0xFF));
  }
  lcd.endWrite();
  Serial.println();
}

static void report() {
  Serial.println();
  Serial.println("=== display ID ===");
  dump(0x04, 4);  // RDDID
  dump(0x09, 5);  // RDDST
  dump(0xD3, 4);  // ILI9341 ID4
  dump(0xDA, 2);  // ID1
  dump(0xDB, 2);  // ID2
  dump(0xDC, 2);  // ID3
}

static void band(int y, int h, uint16_t color, const char *name) {
  lcd.fillRect(0, y, lcd.width(), h, color);
  lcd.setTextColor(TFT_BLACK, color);
  lcd.setTextSize(2);
  lcd.drawString(name, 10, y + h / 2 - 8);
}

static const uint8_t ROTATIONS[] = {0, 2, 4, 6};

static void showRotation(uint8_t r) {
  lcd.setRotation(r);
  int h = lcd.height() / 4;
  band(0, h, TFT_RED, "RED");
  band(h, h, TFT_GREEN, "GREEN");
  band(2 * h, h, TFT_BLUE, "BLUE");
  band(3 * h, lcd.height() - 3 * h, TFT_WHITE, "WHITE");

  // Marker in the top-left corner and a big rotation number.
  lcd.fillTriangle(0, 0, 40, 0, 0, 40, TFT_BLACK);
  lcd.setTextColor(TFT_BLACK, TFT_RED);
  lcd.setTextSize(2);
  lcd.drawString("TOP LEFT", 46, 4);
  lcd.setTextSize(8);
  lcd.setTextColor(TFT_BLACK, TFT_WHITE);
  lcd.drawNumber(r, lcd.width() - 60, 3 * h + 2);
  Serial.printf("rotation %u: %d x %d\n", r, lcd.width(), lcd.height());
}

void setup() {
  Serial.begin(115200);
  delay(500);
  lcd.init();
  lcd.setBrightness(200);
  report();
}

void loop() {
  for (uint8_t r : ROTATIONS) {
    showRotation(r);
    delay(5000);
  }
}
