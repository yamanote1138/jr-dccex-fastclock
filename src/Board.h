#pragma once

// Display and touch setup for the ESP32-2432S028R ("CYD"). These settings
// were proven on the owner's board: a clone ILI9341-family controller driven
// as landscape native (320x240), BGR order, no inversion, rotation 6.

#include <LovyanGFX.hpp>

constexpr int kRotation = 6;
constexpr int kBacklight = 200;  // of 255, chosen on the board

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 _panel;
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

    // Touch on its own SPI bus. Raw limits only; calibration is stored in flash.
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

extern LGFX lcd;

// Reads one touch in screen coordinates. This clone panel answers the
// rotation commands differently from a real ILI9341 (only rotation 6 shows
// the picture upright), and LovyanGFX's touch mapping assumes the real chip,
// so calibrated touches come out rotated 180 degrees. Calibration cannot fix
// this, because LovyanGFX calibrates in its own model of the rotation.
inline bool readTouch(int& x, int& y) {
  lgfx::touch_point_t tp;
  if (lcd.getTouch(&tp) == 0) return false;
  x = lcd.width() - 1 - tp.x;
  y = lcd.height() - 1 - tp.y;
  return true;
}
