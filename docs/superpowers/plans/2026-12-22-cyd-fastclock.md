# CYD Fast Clock Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Firmware for the ESP32-2432S028R that shows a JR East–style analog clock and, over WiFi, follows or leads the DCC-EX command station's fast clock.

**Architecture:** All clock logic (fast-time model, protocol frames, follow and lead state machines, config parsing, overlay layout) lives in a pure C++17 library, `lib/clockcore`, with no Arduino headers, unit-tested on the Mac in a PlatformIO `native` environment. A thin Arduino layer in `src/` does display, touch, WiFi, NTP, TCP and storage. The static face is a pre-rendered RGB565 image generated at build time by a uv Python tool; the board draws hands, label and overlay over it in 320x40 bands, as proven in `spike/teaser/`.

**Tech Stack:** PlatformIO (`espressif32@6.7.0`, Arduino-ESP32 2.0.16), LovyanGFX 1.x, ArduinoJson 7, Unity (native tests), Python via uv (Pillow, pytest).

**Spec:** `docs/superpowers/specs/2026-12-22-cyd-fastclock-design.md`

## Global Constraints

- Display: `Panel_ILI9341`, `panel_width = 320`, `panel_height = 240`, `memory_width = 320`, `memory_height = 240`, `rgb_order = true`, `invert = false`, `setRotation(6)`, SPI write 40 MHz, read 8 MHz, backlight 200. Pins: SCLK 14, MOSI 13, MISO 12, CS 15, DC 2, backlight 21. Copy the LGFX class from `spike/teaser/src/main.cpp`.
- Touch: XPT2046 on `SPI3_HOST`: CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36.
- Upload speed 230400. Opening the serial port resets the board.
- Face colors and geometry come from `spike/render_face.py` (bezel `#2B3032`→`#171A1D`, face `#D0EB01`, rim `#9CB200`, ink `#161614`, logo `#009A44`, center `(160, 121)`).
- Image data pushed from a `uint16_t` array needs `setSwapBytes(true)` on the sprite.
- Hands are drawn with LovyanGFX `drawWedgeLine`, as in the teaser (the owner approved that look on the board). Hour: length 60, tail 23, radius 6.0→4.5. Minute: 92, 29, 4.75→2.75. Second: 94, 14, 0.8→0.6, counterweight 33 back at radius 1.6. Cap: smooth circles r 5.5 `#707478` and r 4.5 `#C8CCD0`.
- Protocol: send `<JC>` and `<JC mmmm rr>`; receive `<jC mmmm>` and `<jC mmmm rr>`. Minutes 0–1439. Default port 2560. The station drops a set whose minute did not change, and does not tick.
- `lib/clockcore` must not include `Arduino.h`. C++17: the `cyd` env uses `build_unflags = -std=gnu++11` and `build_flags = -std=gnu++17`.
- Commit messages are one line, no body.
- `data/config.json`, `src/generated/` and `.pio/` are never committed.

## Review Focus

1. **Midnight wrap**: lead mode at 00:00 with Hour − goes to 23:00; fast time crossing 23:59→00:00 shows 00:00, not a jump. Tested in Tasks 1 and 5.
2. **Messy TCP input**: frames split across reads, several frames in one read, other broadcasts (`<p1>`, `<l 3 0 0 0>`), junk between frames, an endless frame. Tested in Task 2.
3. **Odd values from the station**: minute 1500 or −5, rate 0 or −1, missing rate. Must not crash; minute taken mod 1440, negative ignored, rate ≤ 0 means stopped. Tested in Tasks 2 and 4.
4. **Bad config file**: wrong types, missing fields, rates out of range, default rate not in the list. A clear message on screen, never a crash. Tested in Task 3.
5. **`millis()` rollover after 49.7 days**: elapsed time uses unsigned subtraction. Tested in Task 1.

---

## File Structure

```
platformio.ini                     envs: cyd (board), native (tests)
data/config.example.json           committed example config
lib/clockcore/src/
  FastTime.h/.cpp                  fast-time model (anchor + rate)
  Frames.h/.cpp                    frame splitter, <jC> parser, <JC> formatter
  Config.h/.cpp                    JSON config → Config struct or error text
  ClockView.h/.cpp                 ClockView, labels, hand angles, HH:MM
  FollowClock.h/.cpp               follow-mode state machine
  LeadClock.h/.cpp                 lead-mode state machine
  Overlay.h/.cpp                   overlay layout, status text, hit test, timer
test/test_<name>/test_main.cpp     one Unity suite per clockcore file
tools/
  face_render.py                   face drawing (moved from spike/render_face.py)
  export_face.py                   writes src/generated/face_image.h
  pio_generate_face.py             PlatformIO pre-build hook
  fake_cs.py, test_fake_cs.py      fake command station + its tests
  fonts/xcharter/                  XCharter Bold + license
src/
  Board.h                          LGFX class (display + touch), one place
  FaceRenderer.h/.cpp              band rendering: face, hands, label, overlay
  Storage.h/.cpp                   LittleFS config, Preferences (lead state, touch cal)
  Net.h/.cpp                       WiFi, mDNS, NTP, TCP with backoff
  main.cpp                         wiring and mode routing
README.md                          setup and use
```

---

### Task 1: Project scaffold and fast-time model

**Files:**
- Create: `platformio.ini`, `lib/clockcore/src/FastTime.h`, `lib/clockcore/src/FastTime.cpp`, `test/test_fast_time/test_main.cpp`, `src/main.cpp` (empty `setup`/`loop` for now)
- Modify: `.gitignore` (add `src/generated/`)

**Interfaces:**
- Produces:
  - `constexpr double kDaySeconds = 86400.0;`
  - `class FastTime { public: void set(double fastSec, uint32_t ms); void setRate(int rate, uint32_t ms); void setRunning(bool running, uint32_t ms); double now(uint32_t ms) const; int rate() const; bool running() const; int minute(uint32_t ms) const; };` `now` is seconds of day in [0, 86400). Setting rate or running re-anchors at the current fast time first.

- [ ] **Step 1: Write `platformio.ini`** with `[env:cyd]` (`platform = espressif32@6.7.0`, `board = esp32dev`, `framework = arduino`, `board_build.filesystem = littlefs`, `upload_speed = 230400`, `monitor_speed = 115200`, `lib_deps = lovyan03/LovyanGFX@^1.1.16, bblanchon/ArduinoJson@^7`, the C++17 flags from Global Constraints) and `[env:native]` (`platform = native`, `test_framework = unity`, `build_flags = -std=gnu++17 -DUNITY_INCLUDE_DOUBLE`, `lib_deps = bblanchon/ArduinoJson@^7`).

- [ ] **Step 2: Write the failing tests** in `test/test_fast_time/test_main.cpp`

```cpp
void test_runs_at_rate() {  // 06:15:00 at x4, 5 s later = 06:15:20
  FastTime t; t.set(22500, 1000); t.setRate(4, 1000); t.setRunning(true, 1000);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 22520.0, t.now(6000));
  TEST_ASSERT_EQUAL_INT(375, t.minute(6000));
}
void test_stopped_does_not_move() {
  FastTime t; t.set(22500, 1000); t.setRate(4, 1000);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 22500.0, t.now(60000));
}
void test_rate_change_keeps_time() {  // x4 for 5 s, then x12 for 5 s
  FastTime t; t.set(0, 0); t.setRate(4, 0); t.setRunning(true, 0);
  t.setRate(12, 5000);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 80.0, t.now(10000));
}
void test_wraps_at_midnight() {  // 23:59:50 at x1, 15 s later = 00:00:05
  FastTime t; t.set(86390, 0); t.setRate(1, 0); t.setRunning(true, 0);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 5.0, t.now(15000));
  TEST_ASSERT_EQUAL_INT(0, t.minute(15000));
}
void test_millis_rollover() {  // anchor 10 ms before uint32 wraps
  FastTime t; t.set(100, 0xFFFFFFF6u); t.setRate(1, 0xFFFFFFF6u); t.setRunning(true, 0xFFFFFFF6u);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 101.0, t.now(990));  // 1000 ms elapsed
}
```

- [ ] **Step 3: Run** `pio test -e native -f test_fast_time`. Expected: build FAIL, `FastTime.h` not found.

- [ ] **Step 4: Implement `FastTime`.** Elapsed time is `uint32_t(ms - anchorMs)`. `set` and `now` normalize with `fmod` into [0, 86400).

- [ ] **Step 5: Run** `pio test -e native -f test_fast_time` → 5 PASS. Then `pio run -e cyd` → SUCCESS.

- [ ] **Step 6: Commit** `git commit -m "Add PlatformIO project and fast-time model"`

---

### Task 2: Protocol frames

**Files:**
- Create: `lib/clockcore/src/Frames.h`, `lib/clockcore/src/Frames.cpp`, `test/test_frames/test_main.cpp`

**Interfaces:**
- Produces:
  - `class FrameSplitter { public: void feed(const char* data, size_t len, const std::function<void(const std::string&)>& onFrame); };` Emits the text between `<` and `>`, without brackets, trimmed. Text outside brackets is ignored. A new `<` inside a frame restarts it. A frame longer than 128 characters is dropped.
  - `struct ClockFrame { int minutes; std::optional<int> rate; };`
  - `std::optional<ClockFrame> parseClockFrame(const std::string& frame);` Accepts `jC m` and `jC m r` with any whitespace. Minutes taken mod 1440; negative minutes or non-numbers → `nullopt`. Rate ≤ 0 → 0.
  - `std::string formatSetClock(int minutes, int rate);` → `"<JC 375 4>"`. `std::string formatQueryClock();` → `"<JC>"`.

- [ ] **Step 1: Write the failing tests**

```cpp
// helper: collect(splitter, "...") feeds the string and returns the frames as a vector
test_split_across_reads:   feed "<jC 3" then "75 4>" → {"jC 375 4"}
test_two_frames_one_read:  "<p1><jC 375 4>\n" → {"p1", "jC 375 4"}
test_junk_between_frames:  "abc<jC 1 2>xyz" → {"jC 1 2"}
test_restart_on_open:      "<jC 1<jC 2 3>" → {"jC 2 3"}
test_overlong_dropped:     "<" + 200 x 'a' + "><jC 5 1>" → {"jC 5 1"}
test_parse_with_rate:      parseClockFrame("jC 375 4") → minutes 375, rate 4
test_parse_without_rate:   parseClockFrame("jC  375") → minutes 375, rate nullopt
test_parse_wraps_minutes:  "jC 1500 1" → minutes 60
test_parse_rejects:        "jC -5 1", "jC abc", "jC", "p1", "l 3 0 0 0" → nullopt
test_parse_rate_zero:      "jC 10 -1" → rate 0
test_format:               formatSetClock(375, 4) == "<JC 375 4>"; formatQueryClock() == "<JC>"
```

- [ ] **Step 2: Run** `pio test -e native -f test_frames` → build FAIL.
- [ ] **Step 3: Implement** the three functions and the class in `Frames.cpp`. Parse tokens with `std::istringstream`; reject a token that has characters left after `std::stoi`.
- [ ] **Step 4: Run** `pio test -e native -f test_frames` → 11 PASS.
- [ ] **Step 5: Commit** `git commit -m "Add DCC-EX frame splitter and clock frame parser"`

---

### Task 3: Config

**Files:**
- Create: `lib/clockcore/src/Config.h`, `lib/clockcore/src/Config.cpp`, `test/test_config/test_main.cpp`, `data/config.example.json`

**Interfaces:**
- Produces:
  - `enum class Mode { Follow, Lead };`
  - `struct Config { std::string ssid, password, hostname = "fastclock", host; uint16_t port = 2560; Mode mode = Mode::Follow; std::string timezone = "UTC0"; int startMinute = 360; std::vector<int> rates{1,2,3,4,6,8,10,12}; int defaultRate = 4; };`
  - `struct ConfigResult { bool ok; Config config; std::string error; };`
  - `ConfigResult parseConfig(const std::string& json);`

Rules (plan's calls where the spec is silent): `mode` defaults to follow; `default_rate` defaults to 4 if 4 is in `rates`, else `rates[0]`; rates must be whole numbers 1–127, non-empty.

- [ ] **Step 1: Write `data/config.example.json`**

```json
{
  "wifi": { "ssid": "your-network", "password": "your-password" },
  "hostname": "fastclock",
  "dccex": { "host": "dccex-bench.local", "port": 2560 },
  "mode": "follow",
  "timezone": "PST8PDT,M3.2.0,M11.1.0",
  "lead": { "start_time": "06:00", "rates": [1, 2, 3, 4, 6, 8, 10, 12], "default_rate": 4 }
}
```

- [ ] **Step 2: Write the failing tests.** The example file's text is embedded in the test as a raw string.

```cpp
test_example_parses:   ok; ssid "your-network"; host "dccex-bench.local"; port 2560; mode Follow;
                       timezone "PST8PDT,M3.2.0,M11.1.0"; startMinute 360; rates size 8; defaultRate 4
test_defaults:         {"wifi":{"ssid":"n"},"dccex":{"host":"h"}} → ok; port 2560; hostname "fastclock";
                       timezone "UTC0"; mode Follow; startMinute 360; defaultRate 4
test_lead_mode:        ..."mode":"lead" → mode Lead
test_default_rate_fallback: rates [2,3] and no default_rate → defaultRate 2
// each error test asserts ok == false and the exact error text:
test_not_json:         "{nope"                         → "config is not valid JSON"
test_missing_ssid:     no wifi.ssid                    → "wifi.ssid is missing"
test_missing_host:     no dccex.host                   → "dccex.host is missing"
test_bad_mode:         "mode":"boss"                   → "mode must be \"follow\" or \"lead\""
test_bad_start:        "start_time":"25:00" and "6am"  → "lead.start_time must be HH:MM"
test_bad_rates:        [], [0], [128], [1.5], ["4"]    → "lead.rates must be whole numbers from 1 to 127"
test_default_not_in:   rates [1,2], default_rate 4     → "lead.default_rate must be one of lead.rates"
test_port_type:        "port":"2560"                   → "dccex.port must be a number from 1 to 65535"
```

- [ ] **Step 3: Run** `pio test -e native -f test_config` → build FAIL.
- [ ] **Step 4: Implement `parseConfig`** with ArduinoJson `JsonDocument` and `is<T>()` checks before every read.
- [ ] **Step 5: Run** `pio test -e native -f test_config` → all PASS.
- [ ] **Step 6: Commit** `git commit -m "Add config parsing with clear error messages"`

---

### Task 4: Clock view helpers and follow mode

**Files:**
- Create: `lib/clockcore/src/ClockView.h/.cpp`, `lib/clockcore/src/FollowClock.h/.cpp`, `test/test_clock_view/test_main.cpp`, `test/test_follow/test_main.cpp`

**Interfaces:**
- Consumes: `FastTime` (Task 1), `ClockFrame` (Task 2).
- Produces:
  - `enum class FaceMode { NoTime, Real, Fast, Stopped };`
  - `struct ClockView { FaceMode mode; double seconds; int rate; };` (`rate` 0 = unknown)
  - `std::string faceLabel(const ClockView&);` → `"NO TIME"`, `"REAL"`, `"FAST x4"` (`"FAST"` if rate 0), `"STOPPED"`. ASCII `x`: the label font has no `×`.
  - `struct HandAngles { float hourDeg, minuteDeg, secondDeg; bool showSecond; };`
  - `HandAngles handAngles(const ClockView&);` Degrees clockwise from 12. `showSecond` only for Real and Fast with rate > 0.
  - `std::string formatHHMM(int minute);` → `"06:05"`.
  - `class FollowClock { public: void onConnected(uint32_t ms); void onDisconnected(uint32_t ms); void onClockFrame(const ClockFrame& f, uint32_t ms); ClockView view(uint32_t ms) const; bool hasFrame() const; uint32_t lastFrameMs() const; int rate() const; };` For `FaceMode::Real` the caller fills `seconds` from NTP.

Behavior (from the spec, plus plan's calls marked *):
- Not connected, or connected with no frame yet → Real.
- A frame sets fast time to `minutes * 60` and the rate. A frame without a rate keeps the last known rate (0 if none).
- Between frames, time runs at the rate but is **capped at `minutes * 60 + 59.9`** (*: never runs into a minute the master has not sent).
- Rate 0 → Stopped at `minutes * 60`.
- No frame for 3 fast minutes (`180000 / rate` ms, or 180000 ms if rate unknown) → Stopped at the last minute, no second hand.
- Disconnect → Real. After reconnect → Real until the next frame.

- [ ] **Step 1: Write the failing tests**

```cpp
// test_clock_view
test_labels:        NoTime "NO TIME"; Real "REAL"; Fast rate 4 "FAST x4"; Fast rate 0 "FAST"; Stopped "STOPPED"
test_angles_noon:   seconds 0 → 0, 0, 0
test_angles_1253:   seconds 12*3600+53*60+23 (=46403) → hour 26.69±0.01, minute 320.3±0.01, second 138±0.01
test_second_hidden: Stopped → showSecond false; Fast rate 0 → false; Real → true
test_hhmm:          formatHHMM(365) "06:05"; formatHHMM(0) "00:00"; formatHHMM(1439) "23:59"

// test_follow (f = FollowClock)
test_real_before_connect:   view(0).mode == Real
test_real_until_frame:      onConnected(0); view(5000).mode == Real
test_frame_runs:            onConnected(0); frame{375,4} at 1000 → view(6000): Fast, seconds 22520±0.01, rate 4
test_capped_at_minute_end:  same, view(20000) seconds 22559.9±0.01
test_stalls_to_stopped:     same, view(1000+45000) Fast; view(1000+45001) Stopped, seconds 22500
test_no_rate_keeps_last:    frame{375,4} at 0, then frame{376,nullopt} at 15000 → rate 4
test_no_rate_unknown:       first frame{375,nullopt} → Fast, rate 0, seconds stays 22500 at 30000
test_rate_zero_stops:       frame{375,0} → Stopped
test_disconnect_real:       frame then onDisconnected(2000) → view(2001).mode == Real
test_reconnect_waits:       ...then onConnected(3000) → view(4000).mode == Real
test_midnight:              frame{1439,60} at 0 → view(1000).seconds 86399.9±0.01; frame{0,60} at 1000 → view(1000).seconds 0
```

- [ ] **Step 2: Run** `pio test -e native -f test_clock_view -f test_follow` → build FAIL.
- [ ] **Step 3: Implement** `ClockView.cpp` and `FollowClock.cpp`.
- [ ] **Step 4: Run** the same command → all PASS.
- [ ] **Step 5: Commit** `git commit -m "Add clock view helpers and follow-mode state machine"`

---

### Task 5: Lead mode

**Files:**
- Create: `lib/clockcore/src/LeadClock.h/.cpp`, `test/test_lead/test_main.cpp`

**Interfaces:**
- Consumes: `FastTime`, `ClockFrame`, `formatSetClock`, `ClockView`.
- Produces:
  - `struct LeadState { int minute; int rate; bool running; };`
  - `class LeadClock { public: LeadClock(std::vector<int> rates, int startMinute, int defaultRate); void restore(const LeadState& s, uint32_t ms); LeadState state(uint32_t ms) const; void toggleRunning(uint32_t ms); void nextRate(uint32_t ms); void addMinutes(int delta, uint32_t ms); void reset(uint32_t ms); void onConnected(uint32_t ms); std::optional<std::string> poll(uint32_t ms); void onClockFrame(const ClockFrame& f, uint32_t ms); bool conflict(uint32_t ms) const; bool takeSaveRequest(uint32_t ms); ClockView view(uint32_t ms) const; int startMinute() const; };`

Behavior (spec, plus plan's calls marked *):
- Starts at `startMinute`, `defaultRate`, stopped. `restore` always comes back **stopped**; a rate not in the list becomes `defaultRate`.
- `addMinutes` (±1 minute, ±60 hour) wraps mod 1440 and zeroes the seconds; the running state is kept.
- `reset` → `startMinute`, stopped.
- `nextRate` steps through the list and wraps; if the current rate is not in the list, it goes to the first.
- `poll` returns `<JC m r>` (1) once after `onConnected`, `addMinutes`, `reset`, `toggleRunning`, `nextRate`, and (2) while running, once each time the minute changes. Otherwise `nullopt`. *The rate sent is 0 while stopped, so JMRI can see the stop when the minute next changes.
- `onClockFrame` with a minute different from the last minute sent → `conflict` is true for 60 s (*). The station's echo of our own send is not a conflict.
- `takeSaveRequest` is true after any user action, and while running at most once per 60 s of real time when the minute changed (*: limits flash wear).

- [ ] **Step 1: Write the failing tests**

```cpp
// lc = LeadClock({1,2,3,4,6,8,10,12}, 360, 4)
test_initial:            state(0) == {360, 4, false}; view(0).mode == Stopped
test_connect_sends:      onConnected(0); poll(0) == "<JC 360 0>"; poll(1) == nullopt
test_running_sends_each_minute:
                         onConnected(0); poll(0); toggleRunning(0); poll(0) == "<JC 360 4>";
                         poll(14999) == nullopt; poll(15000) == "<JC 361 4>"   // x4: 15 s per minute
test_stopped_sends_nothing: onConnected(0); poll(0); poll(600000) == nullopt
test_add_minutes_wrap:   addMinutes(-60, 0) from 00:00 (restore {0,4,false}) → minute 1380; addMinutes(+1) from 1439 → 0
test_add_zeroes_seconds: running x4 for 10 s, addMinutes(1, 10000) → view(10000).seconds == 361*60
test_reset:              running at 500 → reset(0) → state {360, 4, false}; poll → "<JC 360 0>"
test_next_rate:          4 → 6 → ... → 12 → 1; restore with rate 5 → state rate 4, nextRate → 6
test_restore_stopped:    restore({700, 8, true}, 0) → running false, minute 700, rate 8
test_conflict:           onConnected(0); poll(0); onClockFrame({360,0}, 10) → conflict false;
                         onClockFrame({100,2}, 20) → conflict(20) true, conflict(60020) false
test_save_requests:      nextRate(0) → takeSaveRequest(0) true, then false;
                         lc2 = LeadClock({60}, 360, 60); lc2.toggleRunning(0); lc2.takeSaveRequest(0) true;
                         lc2.takeSaveRequest(30000) false; lc2.takeSaveRequest(60000) true
```

- [ ] **Step 2: Run** `pio test -e native -f test_lead` → build FAIL.
- [ ] **Step 3: Implement `LeadClock`** on top of `FastTime`.
- [ ] **Step 4: Run** `pio test -e native` (all suites) → all PASS.
- [ ] **Step 5: Commit** `git commit -m "Add lead-mode state machine"`

---

### Task 6: Overlay layout

**Files:**
- Create: `lib/clockcore/src/Overlay.h/.cpp`, `test/test_overlay/test_main.cpp`

**Interfaces:**
- Consumes: `ClockView`, `formatHHMM`.
- Produces:
  - `enum class Action { None, StartStop, NextRate, HourDown, HourUp, MinDown, MinUp, Reset };`
  - `struct Button { int16_t x, y, w, h; Action action; std::string text; };`
  - `struct NetStatus { bool wifiUp; bool linkUp; std::string host; uint16_t port; bool hasFrame; uint32_t lastFrameMs; };`
  - `struct OverlayModel { std::vector<Button> buttons; std::vector<std::string> status; std::string warning; };`
  - `OverlayModel leadOverlay(const ClockView& v, int startMinute, bool conflict, const NetStatus& n);`
  - `OverlayModel followOverlay(const ClockView& v, const NetStatus& n, uint32_t ms);`
  - `Action hitTest(const OverlayModel& m, int x, int y);`
  - `class OverlayTimer { public: void show(uint32_t ms); void hide(); bool visible(uint32_t ms) const; };` Hides 10 000 ms after the last `show`.

Lead layout (approved sketch, as rectangles on the 320x240 screen):

| Button | x, y, w, h | Text |
|---|---|---|
| StartStop | 12, 12, 144, 52 | `START` when stopped, `STOP` when running |
| NextRate | 164, 12, 144, 52 | `RATE x4` |
| HourDown / HourUp | 12, 76, 70, 52 / 86, 76, 70, 52 | `H -` / `H +` |
| MinDown / MinUp | 164, 76, 70, 52 / 238, 76, 70, 52 | `M -` / `M +` |
| Reset | 12, 140, 144, 52 | `RESET 06:00` |

Lead status (drawn at x 164, from y 140): `"06:15 x4"` or `"06:15 stopped"`, then `"<host>: OK"` or `"<host>: offline"`. Warning (bottom row, y 204): `"Another master is sending time"` if conflict, else `"WiFi not connected"` if WiFi is down, else empty.

Follow status lines: `"FOLLOW MODE"`, `"Station: <host>:<port>"`, `"Link: connected"` / `"Link: offline"` / `"WiFi: not connected"`, `"Rate: x4"` / `"Rate: unknown"`, `"Last update: 12 s ago"` / `"Last update: none"`. No buttons.

Tap rules for `main.cpp` (Task 10): tap while hidden → `show`. Tap while visible → `hitTest`; `None` → `hide`; any action → apply it and `show` again.

- [ ] **Step 1: Write the failing tests**

```cpp
test_lead_texts_stopped:   Stopped view at 375, rate 4 → button texts "START", "RATE x4", "H -", "H +", "M -", "M +", "RESET 06:00";
                           status {"06:15 stopped", "dccex-bench.local: OK"}; warning ""
test_lead_texts_running:   Fast view → first button "STOP"; status[0] "06:15 x4"
test_lead_warnings:        conflict → "Another master is sending time"; wifiUp false, no conflict → "WiFi not connected"
test_follow_lines:         linkUp, hasFrame, lastFrameMs 3000, ms 15000, rate 4 →
                           {"FOLLOW MODE", "Station: dccex-bench.local:2560", "Link: connected", "Rate: x4", "Last update: 12 s ago"}
test_follow_no_frame:      → "Rate: unknown", "Last update: none"; wifiUp false → "WiFi: not connected"
test_hit_each_button:      the center of each table rectangle returns its Action
test_hit_outside:          (160, 230) → None; follow overlay, (160, 120) → None
test_timer:                show(1000) → visible(10999) true, visible(11000) false; hide() → visible(1001) false
```

- [ ] **Step 2: Run** `pio test -e native -f test_overlay` → build FAIL.
- [ ] **Step 3: Implement** `Overlay.cpp`.
- [ ] **Step 4: Run** `pio test -e native` → all PASS.
- [ ] **Step 5: Commit** `git commit -m "Add overlay layout, status text and hit testing"`

---

### Task 7: Fake command station

**Files:**
- Create: `tools/fake_cs.py`, `tools/test_fake_cs.py`

**Interfaces:**
- Produces: `uv run tools/fake_cs.py [--port 2560] [--start HH:MM] [--tick RATE]`. A uv inline script (no third-party runtime deps). `class ClockState` with `handle(frame: str) -> tuple[str | None, str | None]` returning `(reply_to_sender, broadcast_to_all)`.

Rules copied from CommandStation-EX: `<JC>` → reply `<jC m>` (no rate). `<JC m r>` → if `m` differs from the stored minute: store both, broadcast `<jC m r>`; else nothing. Any other frame → nothing. `--tick RATE` acts like JMRI: every `60 / RATE` real seconds it sets the next minute at that rate and broadcasts it. Every frame in or out is printed with a timestamp.

- [ ] **Step 1: Write the failing tests** (`tools/test_fake_cs.py`)

```python
def test_query_returns_time_only():  s = ClockState(375, 0); assert s.handle("JC") == ("<jC 375>", None)
def test_set_broadcasts():           assert ClockState(0, 0).handle("JC 375 4") == (None, "<jC 375 4>")
def test_same_minute_dropped():      s = ClockState(375, 4); assert s.handle("JC 375 0") == (None, None); assert s.rate == 4
def test_other_frames_ignored():     assert ClockState(0, 0).handle("s") == (None, None)
```

- [ ] **Step 2: Run** `uv run --with pytest pytest tools -q` → FAIL (import error).
- [ ] **Step 3: Implement `tools/fake_cs.py`** with `asyncio.start_server`, frames split on `<`…`>`, and `ClockState`.
- [ ] **Step 4: Run** `uv run --with pytest pytest tools -q` → 4 passed. Then run `uv run tools/fake_cs.py --tick 12` and, in another shell, `printf '<JC>' | nc localhost 2560` → prints `<jC …>`.
- [ ] **Step 5: Commit** `git commit -m "Add fake DCC-EX command station for testing"`

---

### Task 8: Face image pipeline

**Files:**
- Create: `tools/face_render.py` (moved drawing code), `tools/export_face.py`, `tools/pio_generate_face.py`, `tools/fonts/xcharter/` (font + license)
- Modify: `platformio.ini` (`extra_scripts = pre:tools/pio_generate_face.py` in `[env:cyd]`)

**Interfaces:**
- Produces: `src/generated/face_image.h` with `FACE_W`, `FACE_H`, `FACE_CX`, `FACE_CY`, `const uint16_t FACE_RGB565[]` (plain RGB565, logo and dark bezel baked in, no hands, no label). Same format as `spike/teaser/src/face_image.h` minus the logo and bezel masks.

- [ ] **Step 1: Get the numeral font.** **Ask the owner before downloading.** Source: CTAN package `xcharter` (XCharter, Michael Sharpe's extension of the free Bitstream Charter; Bitstream Charter license). Put `XCharter-Bold.otf` and its license file in `tools/fonts/xcharter/`.
- [ ] **Step 2: Move the drawing code** from `spike/render_face.py` into `tools/face_render.py`: constants, `ellipse_point`, `rounded_rect_points`, `draw_jr_logo`, and `draw_face(..., hands=False)`. `FONT_NUM` points to XCharter Bold. Leave the spike file as it is.
- [ ] **Step 3: Write `tools/export_face.py OUT_PATH`** (uv inline script, Pillow): imports `face_render`, writes the header as in the spike's `export_face_header`, without the logo and bezel arrays.
- [ ] **Step 4: Write `tools/pio_generate_face.py`**: a PlatformIO pre-script that runs `uv run tools/export_face.py src/generated/face_image.h` when the header is missing or older than `tools/face_render.py` or `tools/export_face.py`, and stops the build with the error if uv fails.
- [ ] **Step 5: Verify.** Delete `src/generated/`, run `pio run -e cyd` → header generated, SUCCESS. Then `uv run tools/export_face.py --png /tmp/claude-face.png` (add this option) and compare it by eye with `spike/out/photo_match.png` without hands: same face, XCharter numerals.
- [ ] **Step 6: Commit** `git commit -m "Generate the clock face image at build time"`

---

### Task 9: Board, face rendering and touch calibration

**Files:**
- Create: `src/Board.h`, `src/FaceRenderer.h/.cpp`, `src/Storage.h/.cpp`
- Modify: `src/main.cpp`

**Interfaces:**
- Consumes: `HandAngles`, `faceLabel`, `OverlayModel`, `face_image.h`.
- Produces:
  - `src/Board.h`: `class LGFX` (from the teaser, display + touch) and `extern LGFX lcd;`
  - `class FaceRenderer { public: void begin(); void draw(const HandAngles& h, const std::string& label, const OverlayModel* overlay); };` 320x40 bands, `setSwapBytes(true)`. Label: `FreeSansBold9pt7b`, size 0.8, centered at `(160, 157)`. Overlay (when not null) is drawn into each band on top: full-screen panel `#171A1D`, buttons filled `#2B3032` with radius 8 and text `#D0EB01`, status and warning text `#C8CCD0`, all `FreeSansBold9pt7b`.
  - `namespace Storage { bool loadConfigText(std::string& out); bool loadLeadState(LeadState& out); void saveLeadState(const LeadState&); bool loadTouchCal(uint16_t cal[8]); void saveTouchCal(const uint16_t cal[8]); }` LittleFS file `/config.json`; Preferences namespace `fastclock`, keys `lead_min`, `lead_rate`, `touch_cal`.
  - `void showMessage(const char* title, const std::string& body);` in `FaceRenderer`: plain screen for errors.

- [ ] **Step 1: Write `Board.h`** from the teaser's LGFX class.
- [ ] **Step 2: Write `FaceRenderer`** following `spike/teaser/src/main.cpp` `drawFrame`, using the hand values from Global Constraints.
- [ ] **Step 3: Write `Storage`** and touch calibration in `setup()`: if no stored calibration, or the screen is touched during boot, run `lcd.calibrateTouch(cal, TFT_WHITE, TFT_BLACK, 20)` and save; else `lcd.setTouchCalibrate(cal)`.
- [ ] **Step 4: Temporary `main.cpp`**: draws `ClockView{FaceMode::Real, seconds from compile time, 1}` moving at x1, and prints touch points over serial.
- [ ] **Step 5: Verify on the board** (owner looks): `pio run -e cyd -t upload`. Expected: calibration arrows on first boot; then the face with XCharter numerals, emerald logo, dark bezel, label `REAL`, smooth sweep. Taps print screen coordinates that match where the finger is (corners within about 10 px).
- [ ] **Step 6: Commit** `git commit -m "Add board setup, band face renderer and touch calibration"`

---

### Task 10: Network and mode wiring

**Files:**
- Create: `src/Net.h/.cpp`
- Modify: `src/main.cpp`

**Interfaces:**
- Consumes: everything in `clockcore`, `FaceRenderer`, `Storage`.
- Produces: `class Net { public: void begin(const Config& c); void loop(uint32_t ms); bool wifiUp() const; bool linkUp() const; bool send(const std::string& s); void onConnect(std::function<void()>); void onDisconnect(std::function<void()>); void onFrame(std::function<void(const std::string&)>); bool timeValid() const; double localSeconds() const; };`

Behavior:
- `begin`: `WiFi.setHostname`, `WiFi.begin`, `MDNS.begin(hostname)`, `configTzTime(timezone, "pool.ntp.org", "time.nist.gov")`.
- Host ending in `.local` → `MDNS.queryHost` (2 s timeout), else connect by name.
- Reconnect backoff 1 s, doubling to 30 s, reset to 1 s on success. TCP no-delay on.
- `timeValid()` is true once the year is ≥ 2024. `localSeconds()` is seconds of day from `localtime_r`.
- `main.cpp`: missing or bad config → `showMessage("CONFIG ERROR", error + "\nUpload data/config.json with: pio run -t uploadfs")` and stop. Follow: on connect send `formatQueryClock()`. Lead: restore from `Storage`, `onConnected` on connect, `poll` each loop while linked, save on `takeSaveRequest`. Frames → `parseClockFrame` → the active clock. A Real view gets `localSeconds()`, or `NoTime` if `!timeValid()`.

- [ ] **Step 1: Write `Net`** as above.
- [ ] **Step 2: Wire `main.cpp`** (no overlay yet).
- [ ] **Step 3: Verify follow mode** against the fake station: copy the example config to `data/config.json` with real WiFi details, `dccex.host` = this Mac's LAN IP, mode follow; `pio run -t uploadfs`, flash; run `uv run tools/fake_cs.py --tick 12`. Expected: `REAL` with NTP time, then `FAST x12` once the fake ticks, minute hand moving 12x. Stop the fake's ticking (restart without `--tick`) → after 15 s `STOPPED`, no second hand. Kill the fake → `REAL`.
- [ ] **Step 4: Verify lead mode**: mode lead, re-upload, run the fake without `--tick`. Expected: the fake prints `<JC 360 0>` on connect; face `STOPPED` at 06:00.
- [ ] **Step 5: Verify a bad config**: upload a config without `wifi.ssid` → screen shows `CONFIG ERROR` and `wifi.ssid is missing`.
- [ ] **Step 6: Commit** `git commit -m "Add WiFi, NTP and command station link with mode wiring"`

---

### Task 11: Overlay on the board

**Files:**
- Modify: `src/main.cpp`

- [ ] **Step 1: Wire touch to the overlay** with `OverlayTimer`, `hitTest` and the tap rules from Task 6. Map actions: StartStop → `toggleRunning`, NextRate → `nextRate`, HourDown/Up → `addMinutes(∓60)`, MinDown/Up → `addMinutes(∓1)`, Reset → `reset`. Pass `leadOverlay`/`followOverlay` to `FaceRenderer::draw` while visible.
- [ ] **Step 2: Verify lead mode on the board** with the fake station: tap → overlay; START → fake prints `<JC 360 4>` and the face runs at x4; RATE → `RATE x6`; H + → 07:00 sent; RESET → `<JC 360 0>`; no touch for 10 s → overlay hides. Power-cycle while running → comes back `STOPPED` at the saved minute. Send `<JC 100 2>` from `nc` → the overlay warns "Another master is sending time".
- [ ] **Step 3: Verify follow mode**: tap → status lines only; tap again → hides.
- [ ] **Step 4: Commit** `git commit -m "Add touch overlay controls and status"`

---

### Task 12: Bench test and README

**Files:**
- Create: `README.md`

- [ ] **Step 1: Follow mode with the real station and JMRI**: point `dccex.host` at `dccex-bench.local`, start JMRI's fast clock on `jmri-bench.local` (owner runs it). Expected: the face follows JMRI's time and rate; pausing JMRI → `STOPPED` after 3 fast minutes.
- [ ] **Step 2: Lead mode with the real station**: JMRI's clock not driving. Start at x4 → JMRI's clock display follows the CYD.
- [ ] **Step 3: Write `README.md`**: what it is; hardware (board, USB-A adapter note, CH340); build (`pio run -e cyd -t upload`, needs uv); config fields and `pio run -t uploadfs`; modes and the "only one master" warning; overlay controls; touch recalibration (hold the screen during boot); tests (`pio test -e native`, `uv run --with pytest pytest tools`); restoring the factory firmware from a backup.
- [ ] **Step 4: Commit** `git commit -m "Add README and bench-test the clock"`
