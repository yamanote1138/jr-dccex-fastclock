# CYD Fast Clock for DCC-EX: Design

Date: 2026-12-22
Status: draft, waiting for approval (no open questions)

## Intent

Build a fast clock display and controller for a DCC-EX command station on an
ESP32-2432S028R ("Cheap Yellow Display", or CYD). The face looks like a JR
East station clock (`jr-east-station-clock.png`). The clock shows layout fast
time from the command station, or real time when no fast time is available.
In one mode it can also be the layout's master clock and control fast time.

The owner develops JMRI's DCC-EX fast clock support (see
`dcc_ex_fast_clock_timeprovider_handoff.md`). The clock must work alongside
JMRI, both as a follower and as an alternative master.

## Goals

- A full-screen analog clock face drawn in code, matching the approved
  preview (see "Face").
- A WiFi network client of the command station, using the native DCC-EX
  protocol on its TCP port.
- Two modes, selected in the config:
  - **follow**: JMRI (or anything else) is the master. The clock displays
    what the command station broadcasts.
  - **lead**: the clock is the master. It keeps fast time and sends it to the
    command station, which broadcasts it to JMRI and throttles.
- Controls that appear only when the screen is tapped.
- A config file on the board for WiFi, mDNS hostname, command station host
  and the mode settings.
- Real time from NTP when there is no fast time.

## Non-goals

- Connecting as an I2C device on the command station's bus
  (`IO_EXFastclock`). That path is one-way (clock to station only).
- Changes to CommandStation-EX or JMRI.
- WiThrottle protocol support.
- A web page for configuration, and OTA updates. Possible later.
- Coordination between more than one CYD clock.

## Anti-goals

- Two masters that fight without anyone noticing.
- A clock that shows a stale or wrong time with nothing on the face to say so.
- Visible flicker when the hands move.

## Constraints

### Hardware: ESP32-2432S028R

Probed on the owner's board (one of a 2-pack) on 2026-12-22:

- ESP32-D0WD-V3 rev 3.1, 240 MHz, 40 MHz crystal, **no PSRAM**, 4 MB flash
  (maker ID `0xC4`).
- USB serial is a CH340. Uploads fail at 460800 baud and above; use
  **230400**. On the owner's Mac the board needs a USB-A to USB-C adapter: a
  USB-C to USB-C cable gives it no power.
- Factory flash is backed up in `backup/cyd-factory-flash-4MB.bin`
  (verified against the chip).
- Display SPI: SCLK 14, MOSI 13, MISO 12, CS 15, DC 2, backlight 21.
  Proven with LovyanGFX.
- **Display controller is a clone.** It is not a genuine ILI9341 (`0xD3`
  reads zeros) and not a standard ST7789. ID reads `0xDA/DB/DC` give
  `20 03 67`. These LovyanGFX settings are **proven on the board**:
  `Panel_ILI9341`, `panel_width = 320`, `panel_height = 240`,
  `memory_width = 320`, `memory_height = 240`, `rgb_order = true` (BGR),
  `invert = false`, **`setRotation(6)`**, SPI write 40 MHz, read 8 MHz,
  **backlight 200** of 255 (chosen on the board). Use LovyanGFX's standard
  ILI9341 power, VCOM and gamma values. Tested and rejected: the ST7789
  setup, and the power/VCOM values of TFT_eSPI's "ILI9341_2" setup (both
  give a broken picture); its gamma tables change nothing visible.
- Medium, mixed colors look grayish on this panel. Strong colors look right.
  That is why the logo stays emerald (see "Face").
- Test programs: `spike/display-id/` (ID read, rotation) and `spike/teaser/`
  (the face running, with live tuning over serial).
- Opening the serial port on the Mac resets the board (the CH340 toggles
  its control lines).
- Keep the display settings in one place in the code. The second board of
  the 2-pack may have a different clone.
- XPT2046 resistive touch on a **separate** SPI bus: CLK 25, MOSI 32,
  MISO 39, CS 33, IRQ 36. Not yet tested.

### Command station protocol (from CommandStation-EX source)

Read from `DCCEXParser.cpp` and `CommandDistributor.cpp`:

- `<JC mmmm rr>` sets the time (minutes since midnight, 0 to 1439) and the
  rate (an `int8`, whole numbers only).
- `<JC>` returns `<jC mmmm>`: the time only, **no rate**.
- When the time changes, the station broadcasts `<jC mmmm rr>` to all
  native-protocol clients. The sender probably receives it too.
- **The station drops a set if the minute did not change.** A rate-only
  change (for example, stop = same minute, rate 0) is not stored and not
  broadcast.
- **The station does not tick.** It only stores and relays. A master must
  send a new minute each fast minute.
- Default TCP port 2560. Frames are `<...>` and can arrive split across
  reads or several in one read. Other broadcasts (power, throttles, turnouts)
  arrive on the same connection and must be ignored.

### Tooling

- PlatformIO for build, flash and the filesystem image.
- uv for all Python helpers (inline-script dependencies, `uv run`).

## Approaches considered

| | Approach | Trade-off |
|---|---|---|
| **A (chosen)** | Arduino framework + LovyanGFX | One library drives the display and the touch controller on its separate bus, with anti-aliased drawing. Arduino core gives WiFi, mDNS, NTP, LittleFS. |
| B | Arduino + TFT_eSPI + separate touch library | Common in CYD tutorials, but pins live in build flags or headers, touch needs a second library, and maintenance has slowed. |
| C | ESP-IDF + LVGL | More structure and ready widgets, but the face is custom drawing anyway, LVGL is heavy without PSRAM, and builds are slower. |

The owner picked A.

## Decided behavior

### Config

A JSON file, `/config.json`, in LittleFS, uploaded with
`pio run -t uploadfs`. The repo holds `data/config.example.json`; the real
`data/config.json` is in `.gitignore`.

Fields:

- `wifi.ssid`, `wifi.password`
- `hostname`: the clock's mDNS name
- `dccex.host` (may be a `.local` name), `dccex.port` (default 2560)
- `mode`: `"follow"` or `"lead"`
- `timezone`: a POSIX TZ string, for real time from NTP
- `lead.start_time`: `"HH:MM"`, the reset time (default `"06:00"`)
- `lead.rates`: the list the rate button steps through
  (default `[1, 2, 3, 4, 6, 8, 10, 12]`)
- `lead.default_rate`

If the config is missing or invalid, the screen shows a plain message that
says what is wrong. It does not show a clock.

### Follow mode

- On connect, send `<JC>` to get the current minute.
- On each `<jC mmmm rr>`, set fast time to that minute and use that rate.
- Between updates, the clock calculates seconds from the rate, so the
  second hand moves.
- Until the first fast time arrives, show real time with the label `REAL`.
- **When updates stop**, the clock cannot tell "JMRI paused" from "JMRI is
  gone", because the station broadcasts nothing for a pause. After a few
  fast minutes with no update, the clock **freezes at the last fast
  minute**: no second hand, label `STOPPED`. A paused session stays on
  session time. It goes back to real time (`REAL`) only when the connection
  to the command station drops. (Owner's decision.)
- The overlay shows status only: connected or not, host, rate, time since
  the last update. No controls.

### Lead mode

- The clock keeps fast time itself.
- At each fast-minute change, send `<JC mmmm rr>`. After set or reset, send
  immediately. On connect, send the current time immediately to seed the
  station.
- While stopped, send nothing. The station would drop it anyway.
- Save the state (minute, rate, running or not) to flash. After power loss,
  restore it **stopped**.
- Overlay controls:
  - Start/Stop
  - Rate: steps through `lead.rates`
  - Hour −/+ and Minute −/+
  - Reset: go to `lead.start_time` and stop
- The time wraps at midnight (1440 → 0).
- JMRI must not drive its own clock at the same time. The user guide must
  say so.

### Overlay

- A tap shows the overlay. With no touch for 10 seconds, it hides.
- Approved layout (lead mode):

```
┌──────────────────────────────────────┐
│  [ ▶ START ]        RATE  [ ×4 ▸ ]   │
│                                      │
│     HOUR  [−] [+]    MIN  [−] [+]    │
│                                      │
│  [ RESET 06:00 ]     ● dccex-bench   │
└──────────────────────────────────────┘
```

### Face

The approved preview is `spike/render_face.py`, rendered on the preview
page. Port its geometry and colors. Main points:

- Dark gray bezel gradient (`#2B3032` to `#171A1D`, chosen on the board so
  the face stands out), face box inset 13 px
  left and right and 11 px top and bottom, corner radius 28, rim `#9CB200`,
  face `#D0EB01`.
- 60 ticks and 12 numerals on ellipses. Each mark is placed where a ray from
  the center at its true clock angle meets the ellipse. Hour ticks are
  squares; minute ticks are short radial lines.
- Numerals in **Charter Bold**. Use the free Bitstream Charter release
  (for example from the X11 or CTAN distributions), not the macOS copy.
- The JR logo is drawn from shapes traced off the photo, in emerald
  `#009A44`. The owner wanted Yamanote green (`#80C241`), but that and every
  lighter green looks gray on this panel, so emerald stays. The J
  and R share one stem, the R opens at the bottom left, and the R's leg
  reaches the bottom of the J. The small "JR東日本" text is left out.
- Tapered black hands. Hour and minute tips are slightly rounded. Thin
  second hand with a counterweight tail. Silver center cap.
- A status label under the center: `FAST ×4`, `STOPPED` or `REAL`. The hands
  may cover it. That is acceptable.
- When stopped, there is no second hand.

## Left to the builder

- Rendering without flicker inside the RAM limit. **Proven in
  `spike/teaser/`:** the static face is a pre-rendered RGB565 image in flash
  (generated by `spike/render_face.py --export-header`). Each frame is drawn
  in 320x40 bands: copy the band from the image, draw the hands, push it.
  Free heap stays at about 315 KB (no WiFi yet), and the sweep is smooth.
  Note: LovyanGFX reads `uint16_t` image data as byte-swapped unless
  `setSwapBytes(true)` is set; without it the face looks like a negative.
- The teaser draws hands with `drawWedgeLine`, which rounds both ends. The
  firmware needs only the tips slightly rounded, as in the preview.
- Frame rate for the second hand. Smooth sweep is preferred over a tick.
- Touch calibration for the XPT2046.
- Resolving `.local` hosts. The Arduino `WiFiClient` does not resolve mDNS
  names itself; use `MDNS.queryHost`.
- Reconnect timing and backoff.
- What to do with a `<jC>` that arrives in lead mode and does not match
  what the clock sent (another master). Suggested: show a warning in the
  overlay.
- Unit tests: the frame parser, the fast-time model (seconds between
  updates, wrap, rate changes), the lead-mode sender and config parsing run
  in a PlatformIO `native` environment on the Mac.
- A uv fake command station that copies the real station's `<JC>` rules
  (store, broadcast only when the minute changes, `<JC>` returns time only),
  with an optional JMRI-like ticker for testing follow mode.
