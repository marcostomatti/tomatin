# Task companion: design

Date: 2026-12-15. Status: approved 2026-12-15.
Hardware facts: [docs/hardware.md](../../hardware.md).

## Intent

A small round-screen device in a 3D-printed polyhedral case (a dodecahedron
or similar) that keeps track of timers, reminders and ad-hoc tasks. It is
moved around the house or desk on battery.

What makes it different is that **the alarm is disruptive on purpose**. Once
an alarm fires, the sound does not stop until the person solves a small
challenge. Knocking the device, pressing a button by accident or losing a
network connection must not silence it. The screen shows how long the alarm
has been going.

The device is set by its physical position. Laying it on a face shows that
face's preset (for example "25 min timer"), and standing it back up starts it.

It will later connect to TESSA, a separate personal-assistant app. For now it
is a standalone project, but everything the user sees and does is driven by
a config, so an app can reshape it later. **A config-driven engine is a hard
requirement.** If the screens, faces and alarm behaviour could not be changed
from outside the firmware, the project fails.

## Goals

1. Firmware for the Waveshare ESP32-S3-Touch-LCD-1.28 that runs a
   config-driven engine. The config holds three things:
   - the **screen layout** (which widgets appear, where);
   - the **face presets** (what each face of the case does);
   - the **alarm behaviour** (which challenge silences it, with its settings).
2. Timers set by orientation: lay on a face to pick a preset, stand up to start.
3. A latched, disruptive alarm with a count-up of time since it fired.
4. Three challenges to silence an alarm: safe combination, Simon, multiple
   choice.
5. Two modes behind one interface: **standalone** (the device runs its own
   timers) and **tethered** (a host service runs timers and reminders, and
   the device shows alarms and reports interactions).

## Non-goals (for now)

- Battery choice, charging limits and deep sleep. The battery stage comes
  later; until then the device runs on USB or stays awake.
- The phone or TESSA app that edits the config. The config is a static file
  in flash for the first iterations.
- Physical buttons and WS2812B LEDs on the case faces. The firmware is
  designed for them (see "Inputs and outputs"), but the first iterations use
  the screen and tilt instead.
- Bluetooth transport for tethered mode. Wi-Fi MQTT comes first.
- Voice or recorded sound.

## Anti-goals

These would make the project a failure even if everything else works:

- **The alarm stops without a solved challenge.** That includes a dropped
  host connection, a knock, a press on the face the device rests on, a
  config push, or a reboot.
- **A bad config bricks the device or silences an alarm.** An invalid config
  is rejected and the last good one stays in use.
- **Memory or storage leaks across layouts and assets.** After many screen
  changes and config pushes the device would run out of RAM or flash and
  fail, possibly mid-alarm.
- **The layout is hard-coded.** A screen that can only be changed by editing
  C code defeats the config-driven goal.

## Constraints

From the hardware inventory:

- **No sound output on the board.** A passive buzzer driven by a transistor
  from a free GPIO is added. Until it is wired, the alarm is visual only
  (flashing screen, full backlight).
- **Six free GPIOs** on the 12-pin connector: 15, 16, 17, 18, 21, 33.
- **2 MB PSRAM, 512 KB SRAM, 16 MB flash.** Enough for LVGL, a filesystem
  partition for config and assets, and an OTA layout later.
- **No 32 kHz crystal.** Time is accurate while awake. Standalone timers are
  only guaranteed while the device is awake, which matches the user's own
  description of standalone mode ("works only when active").
- **Touch and IMU share one I2C bus** (GPIO6/7).

## Approaches

Three ways to build the firmware were compared on 2026-12-15, with live
health reads (activity, releases, security advisories):

| | A. ESP-IDF + LVGL 9 | B. Arduino core + LVGL 9 | C. MicroPython + LVGL |
|---|---|---|---|
| Latest release | v6.1.1 (2026-11) | 4.0.0 (2026-11) | 1.29.0 (2026-08); LVGL binding has no release |
| Trade-off | Full control of sleep, BLE, MQTT; slowest to iterate | Easier start; an extra layer between code and hardware | Fastest to iterate; LVGL binding stalled (0 PRs merged in 90 days) |

**Picked: A, ESP-IDF v6.1.x with LVGL 9.6.** The user chose it. The
device's defining features (latched alarm, wake on motion, BLE and Wi-Fi to
a host) sit close to the hardware, and ESP-IDF ships its BLE stack in the
SDK. (Correction, 2026-12-15: in v6.1.1 the MQTT client is no longer
in-tree; it is the registry component `espressif/mqtt`, vetted at step 5.)
Waveshare's
own demos pin Arduino core 2.0.12 and LVGL 8.3, which predate fixes for
high and critical advisories in the Arduino core; they are read as a pin
reference only.

**Config format: our own JSON schema, not LVGL XML.** LVGL's XML UI format
can be loaded at runtime, but only for components built from C widgets, and
the licence of its runtime loader could not be confirmed (the LVGL Pro tools
around it are paid for commercial use). Our config also holds faces and
alarm behaviour, which no UI format covers. So the engine reads one JSON
document and builds LVGL widgets from a fixed set of widget types written in
C. LVGL XML can be revisited later for the layout part alone.

## Design

### Layers

```
Config (JSON in flash, later pushed by the host)
→ Engine: config loader, screen builder, face actions, alarm state machine, challenges
   → Brain interface: standalone (local timers) | tethered (host over MQTT)
   → Input layer: tilt, touch, face changes, buttons (later) → abstract events
   → Output layer: screen sectors, buzzer, LEDs (later)
→ Drivers: GC9A01 display, CST816S touch, QMI8658A IMU, backlight, battery ADC, buzzer
```

The engine, state machine, challenges, face detector and config parser are
plain C with no ESP-IDF or LVGL calls, so they can be unit-tested on the
development machine. Drivers and LVGL code sit behind small interfaces.

### Faces and orientation

- The case has N faces (12 for a dodecahedron). Each face has an id, a short
  label printed or engraved on the case, and a **calibrated gravity vector**:
  the accelerometer reading when the device rests on that face. Vectors are
  recorded in a calibration mode, so the same code works on a cardboard cube
  during prototyping and on the final case.
- **Decided 2026-12-15: calibration belongs to the device, not the config.**
  Vectors are stored in NVS (the ESP32's key-value flash storage); the config
  refers to faces by id only. A config pushed by the host would otherwise
  overwrite this device's mounting-specific vectors.
- The face down is the calibrated vector closest to the current gravity
  reading, within a maximum angle, held stable for a settle time. Adjacent
  dodecahedron faces are about 63° apart, so a 25° window is safe.
- One face is the **home face**: the one the device rests on in normal use,
  with the screen readable.
- **Decided 2026-12-15: the firmware does not assume a case shape.** From the
  calibration it derives, per face, whether the screen is visible (screen
  normal within about 75° of up) and the rotation that keeps screen content
  upright. Presets and safe-combination targets use visible faces only.
  On a dodecahedron with the screen opposite the home face, that is the home
  face plus the 5 around it.

### Inputs and outputs

Challenges and screens never read hardware directly. They receive abstract
events:

| Event | Source now | Source later |
|---|---|---|
| `face_down(id)` | IMU | IMU |
| `sector_chosen(k)` | Tilt toward screen sector k | Physical button k, screen tap |
| `tap`, `long_press`, `swipe(dir)` | CST816S gestures | same |

**Tilt selection.** On the home face, the screen edge is split into up to
5 sectors, one per face around the screen face. Tilting the device toward a
sector past a threshold angle, and holding it for a dwell time, emits
`sector_chosen(k)`. The device must return near level before the next
choice. Threshold, dwell and sector offset are config values.

Outputs are abstract the same way: `highlight(k, colour)` draws an arc on
the screen now and lights WS2812B LED k later; `tone(freq, ms)` drives the
buzzer.

**A face's own button is ignored while that face is down**, because the
device's weight presses it.

### Face presets

A face is bound to an **action with settings**. The first action type is
`timer` with a duration. New action types are added as modules later
without changing the engine.

Timer flow:

1. The device rests on its home face, idle.
2. The person lays it on face F. The screen shows F's preset ("25:00, stand
   up to start").
3. After F has been down for an **arming time** (default 2 s, config), the
   preset shows as armed. Laying it on another face shows that face's preset
   instead.
4. Returning it to the home face starts an armed preset. A face passed
   through while carrying the device never arms, so it starts nothing.

**Decided 2026-12-15: several timers can run at once** (the intent says
"timers"), capped at 4. A new preset adds a timer and never replaces one.
The running screen shows the timer that ends first, with a count of the
others. A long press on the running screen opens a cancel prompt for that
timer, confirmed with a tap.

**Decided 2026-12-15 (warm): after a power loss, a running timer fires.**
Deadlines are stored in NVS, but with no RTC crystal the device cannot know
how long it was off unless it gets network time. Without network time, a
timer that was running fires at boot as an alarm marked "interrupted". This
errs toward ringing, in line with the anti-goals.

### Alarm state machine

```
IDLE
→ timer or reminder fires → RINGING (sound on, screen counts up since fired)
   → long press on the screen → CHALLENGE (sound paused)
        → solved → IDLE, result reported
        → no input for idle_timeout → RINGING, challenge reset
```

- **Decided 2026-12-15: a long press on the screen starts the challenge**
  (default 1 s, config). If any challenge input started it, a knock or a
  face change during safe combination would pause the sound for the whole
  idle timeout. A long press cannot happen by accident.
- The count-up keeps running through CHALLENGE.
- **The alarm is latched against loss and accidents.** A lost host
  connection, a knock, a face press or a config push changes nothing. A
  ringing alarm is stored in NVS, so a reboot resumes ringing.
- **Decided 2026-12-15: an explicit "alarm off" from the host is honoured.**
  The user described the host pushing "the alarm status"; an off message is a
  deliberate act elsewhere (for example dismissed in TESSA), never an
  accident, so it does not conflict with the anti-goals.
- **Decided 2026-12-15: one solved challenge clears every ringing alarm.**
  The screen counts up from the oldest and shows how many are ringing. A
  challenge per alarm would mean solving several in a row for one walk to
  the device.

**Escape hatch. Decided 2026-12-15 (warm):**

- Development builds accept a serial command that clears the alarm.
- If the configured challenge's input is faulty (the IMU stops answering),
  the challenge falls back to multiple choice answered by screen taps, so a
  hardware fault cannot make the alarm unsolvable.
- All builds: holding BOOT for 10 s clears the alarm. BOOT sits inside the
  case, reachable only through a pin hole, so pressing it is never an
  accident.

### Challenges

Each challenge is a module behind one interface: `start(params)`,
`on_event(event)`, `tick(ms)`, and a result callback (progress, solved,
reset). The config names the challenge and its parameters.

1. **Safe combination.** The screen shows a sequence of face labels; the
   person turns the device so each face is down in order. Needs only the IMU.
2. **Simon.** Sectors light up with a tone each, in a sequence; the person
   repeats it with `sector_chosen`. Three correct rounds solve it.
3. **Multiple choice.** The screen shows a question, by default a generated
   math problem, and up to 5 answers, each drawn at the screen edge nearest
   its sector. Text area inside the round screen is roughly 170×170 px; font
   size and maximum text length are set after testing on the device.

### Modes

**Standalone.** The device runs its timers from its own clock. Timers are
guaranteed only while awake. Reminders in standalone mode are a list in the
config (time of day, repeat rule), using a clock set over Wi-Fi.
**Decided 2026-12-15: standalone reminders come with step 5**, together with
Wi-Fi, network time and credential storage, so steps 1–4 need no network.

**Tethered.** The device connects to a host over Wi-Fi MQTT. The host owns
timers and reminders.

**Decided 2026-12-15: face timers in tethered mode.** Laying the device on
a preset face sends a timer request; the host answers with the deadline,
and the device shows the countdown from it. The device also keeps that
deadline itself and fires locally if the host is unreachable when it
passes. The brain interface is shaped this way from step 1 (start a timer,
get back a deadline), so tethered mode slots in without changing screens.

Message shape:

| Direction | Message |
|---|---|
| host → device | alarm on/off (alarm id, challenge, params, fired-at time) |
| host → device | timer started (timer id, deadline), in answer to a request |
| device → host | timer requested (face preset) |
| host → device | full config push |
| device → host | interaction events (face changes, sector choices, gestures) |
| device → host | challenge progress and result |
| device → host | status: online/offline (MQTT last will), battery, mode, config version |

Both modes implement the same brain interface, so screens and challenges are
unaware of the mode. Bluetooth transport is a later option behind the same
interface.

### Config

One JSON document with a `schema_version`. It is validated in full before
use; an invalid document is rejected and the last good one stays active.
Sketch:

```json
{
  "schema_version": 1,
  "mode": "standalone",
  "faces": [
    { "id": "home", "label": "●" },
    { "id": "f1", "label": "1", "action": { "type": "timer", "duration_s": 1500 } }
  ],
  "home_face": "home",
  "input": { "tilt_threshold_deg": 15, "tilt_dwell_ms": 500, "sector_offset_deg": 0,
             "arming_ms": 2000, "long_press_ms": 1000 },
  "alarm": {
    "idle_timeout_s": 20,
    "challenge": { "type": "simon", "rounds": 3 }
  },
  "screens": {
    "idle": [
      { "widget": "clock", "x": 120, "y": 100 },
      { "widget": "label", "text": "Ready", "x": 120, "y": 150 }
    ],
    "ringing": [
      { "widget": "label", "text": "{alarm.since}", "font": "large", "x": 120, "y": 110 },
      { "widget": "label", "text": "hold to stop", "x": 120, "y": 160 }
    ],
    "challenge": [
      { "widget": "challenge", "x": 0, "y": 0, "w": 240, "h": 240 }
    ]
  }
}
```

Widget types are a fixed C set (label, clock, countdown, count-up, arc,
icon, sector ring, challenge area, and more as needed); the config picks,
places and parameterises them.

**Decided 2026-12-15: which screens the config defines.** The config defines
the named screens the engine shows: `idle`, `preset`, `running`, `ringing`
and `challenge`. Widgets show live values through bindings in text, such as
`{timer.remaining}`, `{alarm.since}`, `{alarm.count}` and `{preset.label}`;
the engine publishes a fixed list of these values. Inside the `challenge`
screen, a `challenge` widget gives the active challenge a frame to draw in,
with colours and fonts from the config. The challenge draws its own sectors,
because their positions follow the physical faces and cannot be laid out
freely anyway. Making challenges fully config-drawn would force every
challenge to publish its own layout schema; a fixed idle screen only would
break the anti-goal.

### Resource lifecycle

Requested by the user on approval, 2026-12-15: memory and storage used by a
layout or by an asset sent over the air must be released when it is no
longer in use, and this is tested from the first stages.

**Screens.** Each screen is built into its own LVGL screen object. Switching
screens deletes the old object and everything under it, then clears the
bindings that pointed at it. No widget outlives its screen.

**Assets.** Images (a low-res background, a challenge picture) arrive with
the config or alongside it.

- They are stored in a filesystem partition under a content hash, and the
  config refers to them by id and hash.
- Decided 2026-12-15 (warm): the host converts images to LVGL's binary
  format before sending, so the device needs no image decoder and its RAM.
- Decoded image data lives in PSRAM, and only while a screen that uses it is
  shown. Leaving the screen drops it from LVGL's image cache.
- When a new config becomes active, every stored asset that neither the
  active config nor the last good config refers to is deleted.
- Each asset has a size cap and all assets share a storage quota. A config
  whose assets exceed either is rejected, and the last good one stays.

**Tests, from step 2 on:**

- **Screen soak:** switch between all screens of a config many times (for
  example 500). Free internal RAM and free PSRAM must return to their
  starting values within a small tolerance. LVGL is set to allocate from
  the system heap, so these two figures include its memory.
- **Config soak:** alternate between two configs with different screens and
  assets. The same RAM check applies, and filesystem free space must return
  to its starting value.
- **Asset removal:** apply config A with image X, then config B without X,
  then config C without X. X's file is gone, and its storage and RAM are
  back.
- **Quota:** a config whose assets exceed the quota is rejected with nothing
  written.

### Added hardware, pin plan

| Part | GPIO | Stage |
|---|---|---|
| Passive buzzer via transistor | 21 | First iterations |
| WS2812B data | 33 | Buttons stage |
| I2C GPIO expander SDA / SCL | 17 / 18 | Buttons stage |
| Expander interrupt | 16 | Buttons stage |
| Spare | 15 | |

Using GPIO16 rules out adding a 32 kHz crystal later (it needs 15 and 16);
tethered mode keeps time on the host, so this was judged acceptable.
WS2812B data at 3.3 V is marginal when the LEDs run from 5 V; the buttons
stage checks this (level shifter, or power the LEDs below 5 V).

### Dependencies

Vetted on 2026-12-15 (health reads in the session; the user runs every
install):

| Need | Pick | Why |
|---|---|---|
| SDK | ESP-IDF v6.1.1 | Approach A |
| GUI | `lvgl/lvgl` 9.6.0 | Approach A |
| LVGL glue | `espressif/esp_lvgl_port` 2.9.3 | From `espressif/esp-bsp`: 247 commits by 32 people a year, no advisories |
| Display | `espressif/esp_lcd_gc9a01` 2.0.4 | Same repo |
| Touch | `espressif/esp_lcd_touch_cst816s` 1.1.2 | Same repo |
| Filesystem | `joltwallet/littlefs` 1.23.4 | MIT, 12 releases a year, no advisories; top person 81% |
| JSON | `yyjson` 0.13.0, vendored (2 files) | MIT, fuzzed, active; both advisories fixed or in the pool allocator, which is not used. A parsed document is one allocation, freed in one call |
| IMU | Own QMI8658 driver | A few I2C registers; no candidate needed |

Set aside: cJSON. Its latest release (1.7.19, Sep 2025) has open CVEs with
no fixed version, among them uncontrolled recursion on untrusted input,
which matters for configs pushed by a host; upstream merged 1 PR in 90
days. ESP-IDF v6.1.1 no longer carries it in-tree either.

### Testing

- Pure logic (state machine, challenges, face detector, tilt-to-sector,
  config validation) is unit-tested on the development machine, with 80%
  coverage of that code.
- Drivers and screens are checked on the device with a bring-up screen that
  shows the face down, the tilt vector and the chosen sector.

## Build order

1. **Bring-up:** toolchain, display, touch, IMU; a screen showing face down
   and tilt sector.
2. **Engine core:** config loader and validation, screen builder, asset
   store with cleanup, face calibration mode, and the screen and config
   soak tests.
3. **Timer + alarm:** face presets, alarm state machine, buzzer, safe
   combination challenge.
4. **More challenges:** Simon and multiple choice with tilt sectors.
5. **Tethered mode:** Wi-Fi MQTT, protocol, config push.
6. **Case hardware:** buttons through the expander, WS2812B LEDs.

Later: Bluetooth transport, deep sleep with wake on motion, battery.

## Left to the builder

- Exact MQTT topic names and payload fields, within the message table above.
- Sector colours, tones, animation details.
- Simon sequence length per round and what a wrong answer does (replay or
  new sequence), within "three correct rounds solve it".
- Settle times and angle windows, as config defaults.
- Host-side test setup (ESP-IDF linux target or a plain CMake build).

## Definition of done (first iterations, steps 1–4)

- The device boots into an idle screen built from the config file.
- Laying it on a calibrated face shows that face's timer preset; returning
  it to the home face starts the timer.
- Up to 4 timers run at once; a running timer can be cancelled with a long
  press and a tap.
- When a timer ends, the alarm rings (buzzer if fitted, otherwise visual)
  and counts up from the moment it fired.
- A long press starts the challenge. Each of the three challenges can be
  configured and silences the alarm only when solved; idle in a challenge
  resumes the alarm and resets it.
- A reboot during an alarm resumes the alarm; a timer running at power loss
  fires as "interrupted".
- Holding BOOT for 10 s clears an alarm; an IMU fault falls back to a
  tap-answered challenge.
- Changing the config file (screens, faces, challenge) changes behaviour with
  no C change.
- The screen soak, config soak, asset removal and quota tests pass on the
  device: RAM, PSRAM and storage return to their starting values.

## For the documentation writer

**Use cases, lightest first**

- *Focus timer at a desk:* lay the device on the "25" face, stand it up,
  work; when it rings, solve the challenge to stop it.
- *Kitchen timer moved around the house:* runs on battery, keeps ringing
  until someone deals with it, shows how long it has been ringing.
- *Reminder from the assistant (tethered):* the host decides a reminder is
  due, pushes an alarm; the device rings until the challenge is solved and
  reports back.

**Edge cases worth an example**

- Resting on a button face holds that button down; the firmware ignores it.
- The host connection drops mid-alarm; the alarm keeps ringing.
- The device is rebooted mid-alarm; it resumes ringing.
- The person starts a challenge, then walks away; after the idle timeout the
  sound returns and the challenge starts over.
- A config with an error is pushed; the device keeps the last good one.
- Carrying the device passes through several faces; none arms, so setting
  it down on the home face starts nothing.
- The power is cut while a timer runs; at boot the timer fires as
  "interrupted".
- Two timers end close together; one solved challenge clears both.
- A background image is replaced by a new config; the old image's file and
  memory are released.

**Config examples, in order**

1. Minimal: home face plus one timer face, default challenge.
2. Full face map with labels and several timer presets.
3. A custom idle screen layout.
4. Tethered mode with host settings.

**Analogies used**

- Simon (the memory game) for the light-and-sound sequence challenge.
- A safe's combination lock for the face-sequence challenge.
- An abstract "widget engine" set up from an external config.

**Rejected alternatives**

- Arduino core: an extra layer over ESP-IDF; Waveshare's pinned 2.0.12
  predates security fixes.
- MicroPython: its LVGL binding has stalled.
- LVGL XML as the config format: runtime loading covers components only,
  licence unconfirmed, and it cannot describe faces or alarm behaviour.
- Fitting the board's vibration footprints: they share GPIOs with the touch
  and IMU interrupts.
