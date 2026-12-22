# Hardware: Waveshare ESP32-S3-Touch-LCD-1.28

What the board has, what it lacks, and what that means for the task companion.

Sources, read 2026-12-15:

- Product docs: https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.28
- Wiki: https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.28
- Schematic **Rev3**: https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.28/ESP32-S3-Touch-LCD-1.28-Sch.pdf

The board in hand is silk-marked `VER2`. Where the docs and the wiki disagree,
the Rev3 schematic wins, and the board itself should be checked (see "To verify").

## What it has

| Feature | Part | Notes |
|---|---|---|
| MCU | ESP32-S3R2 | Dual-core LX7, 240 MHz, 512 KB SRAM, **2 MB PSRAM** (in package) |
| Flash | XM25QH128 | 16 MB, room for firmware + a filesystem for config and assets |
| Radio | in the S3 | Wi-Fi 2.4 GHz b/g/n, Bluetooth 5 LE |
| Display | GC9A01A | 1.28" round IPS, 240×240, 65K colours (RGB565), SPI up to 80 MHz |
| Backlight | DMG1012T MOSFET on GPIO2 | PWM-dimmable, can be switched fully off |
| Touch | CST816S | Capacitive, single touch, I2C, interrupt on GPIO5 |
| Motion | QMI8658A | 6-axis (accel ±2..16 g, gyro ±16..2048 °/s), I2C, INT1 GPIO4, INT2 GPIO3 |
| Charger | ETA6098 | Charges a 1-cell Li-ion/LiPo from USB-C |
| Power path | AO3401 | Battery is cut off from the system while USB is plugged in |
| 3.3 V rail | MP1605 buck | 2 A capable; enable tied high (always on when powered) |
| Battery sense | GPIO1 ADC | 200k/100k divider: `V_bat = raw × 3.3 / 4096 × 3` |
| USB | CH343P | USB-to-UART for flashing and logs, auto-reset into download mode |
| Buttons | BOOT (GPIO0), RESET | BOOT can be read as a user button after start-up |
| Expansion | 12-pin SH1.0 (P2) | GND, VSYS, RUN, BOOT, GND, 3V3, **GPIO15, 16, 17, 18, 21, 33** |

Touch and motion share one I2C bus: SDA GPIO6, SCL GPIO7.

## What it does not have

| Missing | Consequence |
|---|---|
| **Any sound output** (no buzzer, speaker, amplifier or I2S) | The alarm needs an added part. Not in any of the three sources. |
| Microphone | No voice input without an added part |
| Vibration motor | Footprints exist (Q3/Q4, P4/P5) but are marked NC, not fitted. Their gates sit on GPIO5 (touch INT) and GPIO4 (IMU INT1), so fitting them conflicts with those interrupts. |
| Power switch or soft-power latch | With a battery connected the board is always powered. Off means deep sleep, or a switch in the case. |
| 32 kHz RTC crystal | Clock is accurate while awake (40 MHz crystal). In deep sleep it runs on an internal RC oscillator, which drifts by a few percent. GPIO15/16 are the crystal pins, both on P2. |
| Status / RGB LED, SD card | Not on the board |

## Facts that shape the design

- **Sound must be added.** The free GPIOs on P2 can drive it. Candidates: a
  passive buzzer through a transistor (one GPIO, loud, tones only), or an I2S
  amplifier such as MAX98357A with a small speaker (three GPIOs, plays recorded
  sound, more space and current).
- **Face detection on a dodecahedron is a gravity reading.** The accelerometer
  reports which way is down; adjacent dodecahedron faces are about 63° apart,
  so 12 faces are easy to tell apart. The QMI8658A can also raise an interrupt
  on motion (per its datasheet, not the Waveshare docs), which can wake the
  ESP32-S3 from deep sleep through GPIO4 or GPIO3.
- **Touch gestures come from the chip.** The CST816S reports tap, long press
  and four swipe directions in its gesture register, double tap when enabled
  (per the chip's register map; Waveshare demos only read coordinates).
- **Memory budget for the GUI.** One full 240×240 RGB565 frame is 115 KB. A
  partial draw buffer in SRAM plus PSRAM for assets fits comfortably.
- **Charge current defaults to 1 A** (ISET resistor R15 = 160 kΩ). A small
  battery should not take 1 A: either pick a cell rated for it, or change R15.
  The ETA6098 is a switch-mode charger, so 1 A charging wastes little heat.
- **Battery choice: EEMB 103450, 3.7 V 1850 mAh LiPo.** Its datasheet allows
  1850 mA charge (1C) and 1 A continuous discharge (2 A peak), so the 1 A
  default (about 0.54C) stays and R15 is not changed. Before connecting it,
  match the cell's red and black wires to the + and − marks on the BAT pads,
  and confirm the cell has its own protection board, because the charger does
  not cut off a deeply discharged cell. With a battery connected the board is
  always on, so a real off needs a switch on the battery's + wire.

## GPIO map

| GPIO | Use |
|---|---|
| 0 | BOOT button (strapping pin) |
| 1 | Battery voltage ADC |
| 2 | Backlight PWM |
| 3 | IMU INT2 |
| 4 | IMU INT1 (and NC vibration footprint Q4) |
| 5 | Touch INT (and NC vibration footprint Q3) |
| 6 / 7 | I2C SDA / SCL (touch + IMU) |
| 8 / 9 / 10 / 11 / 12 | LCD DC / CS / CLK / MOSI / MISO |
| 13 | Touch reset |
| 14 | LCD reset |
| 15, 16, 17, 18, 21, 33 | **Free**, on P2 |
| 43 / 44 | UART TX / RX (CH343P) |

## Software support from Waveshare

Arduino (esp32 core 2.0.12, LVGL 8.3.10, TFT_eSPI 2.5.34) and MicroPython
(custom firmware). ESP-IDF is not documented, but every part above has an
ESP-IDF driver or is simple I2C/SPI.

## To verify on the board in hand

1. The 3.3 V regulator: the wiki names an ME6217 LDO, Rev3 an MP1605 buck.
   Look for the MP1605 and its inductor near the USB-C connector.
2. ~~The charger marking and the value of R15.~~ Checked on a VER2 board,
   2026-12-22: the chip reads ETA6098, and the resistor on its pin 8 (ISET)
   measures 157 kΩ in circuit, which matches 160 kΩ, so the default is 1 A.
3. Deep-sleep current, measured with a battery once one is chosen.
