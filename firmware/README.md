# Task companion firmware

Firmware for the Waveshare ESP32-S3-Touch-LCD-1.28 in a polyhedral case. The
screen layout, what each face does, and the alarm challenge all come from one
JSON config file. The design is in
[docs/superpowers/specs/2026-12-15-task-companion-design.md](../docs/superpowers/specs/2026-12-15-task-companion-design.md),
and the board's hardware in [docs/hardware.md](../docs/hardware.md).

## Toolchain

ESP-IDF v6.1.1, target `esp32s3`.

**Windows:** install ESP-IDF v6.1.1 with Espressif's Windows installer, as the
[Windows setup guide](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32s3/get-started/windows-setup.html)
describes, and run the commands below from the ESP-IDF PowerShell or Command
Prompt it adds. Skip the macOS/Linux steps.

**macOS and Linux:** install it once:

```bash
mkdir -p ~/esp && git clone -b v6.1.1 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
```

```bash
~/esp/esp-idf/install.sh esp32s3
```

Every new shell needs the environment before `idf.py` works:

```bash
. ~/esp/esp-idf/export.sh
```

Registry components (LVGL 9.6, the LVGL port, the GC9A01 display and CST816S
touch drivers, LittleFS) are pinned in `main/idf_component.yml`,
`components/board/idf_component.yml` and `components/ui/idf_component.yml`, and
resolved in `dependencies.lock`. yyjson 0.13.0 is vendored in
`components/yyjson/` (see its README).

## Build and flash

```bash
cd firmware && idf.py set-target esp32s3 && idf.py build
```

Find the board's serial port, then flash and open the serial monitor:

| OS | Where the port shows up | Example |
|---|---|---|
| Windows | Device Manager → Ports (COM & LPT) | `COM5` |
| Linux | `ls /dev/ttyACM* /dev/ttyUSB*` | `/dev/ttyACM0` |
| macOS | `ls /dev/cu.*` | `/dev/cu.wchusbserial<ID>` |

```bash
cd firmware && idf.py -p <PORT> flash monitor
```

To flash prebuilt images without the build tree, `idf.py build` prints the
`esptool` command and the offsets (`build/flash_args`). Run that command with
the four images: bootloader at `0x0`, partition table at `0x8000`, app at
`0x10000` and `storage.bin` at `0x410000`.

**Known issue on macOS:** with Apple's built-in driver (port `cu.usbmodem…`),
the board's CH343P USB chip can fail every upload at
`Uploading stub flasher...` with `Failed to write to target RAM (result was
0107: Checksum error)`, on any cable, port or baud rate. Reading from the board
still works. Flash from Windows or Linux instead, or install WCH's macOS driver
(port `cu.wchusbserial…`). A failed attempt with `--no-stub` can erase the
bootloader; the ROM loader stays reachable, so the next good flash recovers it.

`flash` also writes the `storage` partition from `data/`, so the device boots
with `data/config/active.json`.

## Layout

| Path | What it holds | Runs on |
|---|---|---|
| `components/core` | vectors, face detection, tilt sectors, face view, stillness, calibration mapping, text bindings | host and device |
| `components/config` | config model, JSON parsing and validation | host and device |
| `components/assets` | content-addressed asset files, quota, garbage collection | host and device |
| `components/config_store` | apply a config atomically, roll back, clean up assets | host and device |
| `components/board` | display, touch, IMU, I2C bus, BOOT button, NVS calibration, SHA-256 | device |
| `components/ui` | screens built from the config, sector ring, calibration and bring-up screens | device |
| `main` | boot, the 50 Hz engine loop, the value provider, the self-test | device |

## Host tests and coverage

The pure-logic components build and run on a desktop machine with Unity from
ESP-IDF (set `IDF_PATH`, or install ESP-IDF in `~/esp/esp-idf`):

```bash
cmake -S firmware/test_host -B build/host && cmake --build build/host && ctest --test-dir build/host --output-on-failure
```

Line coverage (target 80% or more; the script uses `xcrun`, so macOS only):

```bash
bash firmware/test_host/coverage.sh
```

On a Mac whose Command Line Tools linker is older than the default SDK, the
host build picks `MacOSX.sdk` automatically. Updating Command Line Tools also
fixes it.

## Build options

`idf.py menuconfig` → **Task companion**:

- **Bring-up screen** (`TC_BRINGUP`, off by default): raw accelerometer, screen
  angle, tilt sector and a touch log, instead of the engine. Use it to check a
  new board or to find `sector_offset_deg` and `sector_mirror`.
- **Run the self-test at boot** (`TC_SELFTEST`, off by default): runs four
  resource tests instead of the engine and prints `SELFTEST PASS`/`FAIL` lines,
  then `SELFTEST DONE pass=<n> fail=<n>`. A fail line shows the measured and
  baseline values. A leak is fixed at its cause, never by widening the
  tolerance (RAM 1024 bytes, storage 8192 bytes).
  1. Screen soak: every screen 500 times, with a 240×240 image on idle.
  2. Config soak: 50 alternating config applies, each with its own image.
  3. Asset removal: an image goes away once no kept config refers to it.
  4. Quota: the 2 MiB asset quota refuses the next image and writes nothing.

## Face calibration

The device learns which way gravity points on each face. The vectors live in
NVS (namespace `tc_calib`), keyed by face id, so a new config never overwrites
them.

- On boot, calibration starts by itself when a config face has no vector.
- On the home face, hold BOOT for 3 s to calibrate every face again.
- The screen asks for each face in turn ("Next: face 25"). Put the device on
  that face and keep it still for 1 s; the screen flashes white when it is
  recorded. Each face is saved as soon as it is recorded, so an interrupted run
  resumes where it stopped.

## The config file

The active config is `/storage/config/active.json` on the device, and the copy
flashed with the firmware is `data/config/active.json`. When no stored config
loads, the device uses `main/default_config.json`, built into the firmware.

Applying a new config validates all of it first. It writes `active.tmp`, keeps
the old config as `last_good.json`, and renames the new one into place. A
config that fails to load falls back to `last_good.json`. Images are stored as
`/storage/assets/<sha256>.bin` and deleted once neither config refers to them.

Schema summary (version 1; the full rules are in the spec):

| Key | Values | Default |
|---|---|---|
| `schema_version` | `1` | required |
| `mode` | `standalone`, `tethered` | `standalone` |
| `faces` | 1 to 20 of `{ id, label, action }`; `action` is `{ "type": "timer", "duration_s": 1..86400 }` | required |
| `home_face` | a face `id` | required |
| `input` | `tilt_threshold_deg` 5–35 (15), `tilt_dwell_ms` 100–5000 (500), `sector_offset_deg` 0–359 (0), `sector_mirror` (false), `arming_ms` 500–10000 (2000), `long_press_ms` 300–5000 (1000), `face_window_deg` 10–30 (25), `face_settle_ms` 100–2000 (300) | all optional |
| `alarm` | `idle_timeout_s` 5–600 (20), `challenge: { type: safe \| simon \| choice, rounds: 1..10 }` | `simon`, 3 rounds |
| `assets` | up to 16 of `{ id, sha256, size ≤ 131072 }` | none |
| `screens` | `idle`, `preset`, `running`, `ringing`, `challenge`: up to 24 widgets each | empty |

A widget is `{ widget, x, y, w, h, font, color, text, asset }`. `widget` is
`label`, `clock`, `image`, `arc`, `sector_ring` or `challenge`. `x` and `y`
are the centre on the 240×240 screen. `font` is `small`, `medium` or `large`,
and `color` is `#RRGGBB`. `text` can hold bindings such as `{alarm.since}`.
The keys are `time.hm`, `face.label`, `preset.label`, `preset.duration`,
`timer.remaining`, `timer.count`, `alarm.since` and `alarm.count`. A config
with an unknown key or an unclosed brace is rejected, and the error names the
field.
