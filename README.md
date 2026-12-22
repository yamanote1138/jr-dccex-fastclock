# JR East–style fast clock for DCC-EX

A model railroad fast clock on the ESP32-2432S028R ("Cheap Yellow Display",
CYD). It shows a JR East station clock face and talks to a
[DCC-EX](https://dcc-ex.com/) command station over WiFi, the same way JMRI
does.

![Clock face](assets/face.png)

It has two modes, chosen in the config file:

- **Follow**: JMRI (or another master) drives the fast clock. The clock shows
  the time the command station broadcasts.
- **Lead**: this clock is the master. It keeps fast time and sends it to the
  command station every fast minute, so JMRI and throttles follow it.

**Only one master at a time.** In lead mode, do not also run JMRI's fast clock
against the same command station. The clock warns you on screen ("Another
master is sending time") if it sees a time it did not send.

## Hardware

- ESP32-2432S028R. Tested on a board with a clone ILI9341-family display
  controller; see the notes in `src/Board.h`.
- A USB cable that carries data. On a Mac with only USB-C ports, use a USB-A
  to USB-C adapter or hub: with a USB-C to USB-C cable, this board gets no
  power.
- The board's USB serial chip is a CH340. Uploads work at 230400 baud; faster
  speeds fail. Opening the serial port resets the board.
- WiFi is 2.4 GHz only.

## Build and flash

You need [PlatformIO](https://platformio.org/) and
[uv](https://docs.astral.sh/uv/). The build uses uv to convert the face image.

```sh
pio run -e cyd -t upload
```

## Configure

Copy the example and edit it. `data/config.json` is in `.gitignore`, so your
WiFi password stays out of git.

```sh
cp data/config.example.json data/config.json
pio run -e cyd -t uploadfs
```

| Field | Meaning | Default |
|---|---|---|
| `wifi.ssid`, `wifi.password` | Your 2.4 GHz network | required |
| `hostname` | The clock's mDNS name (`<hostname>.local`) | `fastclock` |
| `dccex.host` | Command station host name or IP; `.local` names work | required |
| `dccex.port` | Command station port | `2560` |
| `mode` | `"follow"` or `"lead"` | `"follow"` |
| `timezone` | POSIX TZ string for real time, for example `MST7MDT,M3.2.0,M11.1.0` for Denver | `UTC0` |
| `lead.start_time` | Reset time, `"HH:MM"` | `"06:00"` |
| `lead.rates` | Rates the RATE button steps through, whole numbers 1–127 | `[1, 2, 3, 4, 6, 8, 10, 12]` |
| `lead.default_rate` | Starting rate; must be in `lead.rates` | `4`, or the first rate |

If the config is missing or wrong, the screen says what is wrong.

## Use

The label under the center shows what the clock is showing:

| Label | Meaning |
|---|---|
| `REAL` | Real time from NTP (no fast time yet, or no connection) |
| `FAST x4` | Fast time at rate 4 |
| `STOPPED` | Fast time is stopped or paused; no second hand |
| `NO TIME` | No real time yet (WiFi or NTP not available) |

**Follow mode.** When the master stops sending time (a paused JMRI clock sends
nothing), the clock runs to the end of the current minute, then shows
`STOPPED` after three fast minutes without an update. It goes back to `REAL`
only if the connection to the command station drops.

**Tap the screen** to show the overlay. It hides after 10 seconds without a
touch, or when you tap outside the buttons.

- Follow mode: status only (station, link, rate, last update).
- Lead mode: START/STOP, RATE, hour and minute −/+, and RESET to the start
  time. The clock saves its state to flash and always comes back stopped after
  a power cut, at the last saved time (saved on every button press and once a
  minute while running).

**Touch calibration** runs on first boot. To run it again, hold the screen
while the clock starts.

## Develop

```sh
pio test -e native                        # clock logic tests on your computer
uv run --with pytest pytest tools         # fake command station tests
uv run tools/fake_cs.py --tick 12         # fake command station, driving at x12
```

`tools/fake_cs.py` follows the command station's clock rules. `--tick RATE`
acts like JMRI driving the clock, and `--stop-after SECONDS` stops the ticking
while clients stay connected, like a JMRI pause.

The clock logic lives in `lib/clockcore` and has no Arduino code, so it is
tested on the host. `src/` holds the board side: display, touch, WiFi and
storage.

The face is `assets/face.png`, rendered by `tools/face_render.py` (needs macOS
for the Charter Bold font). After changing the face design:

```sh
uv run tools/export_face.py render assets/face.png
```

## Restore the factory firmware

If you backed up the board's flash before the first upload, you can put it
back:

```sh
esptool.py --port <port> --baud 230400 write_flash 0 cyd-factory-flash-4MB.bin
```
