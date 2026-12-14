# ESP32 Pentrix: a DIY multi-radio handheld

**English** | [Türkçe](README.tr.md)

<p align="center"><img src="docs/pentrix-front.jpg" height="420"> <img src="docs/pentrix-wiring.jpg" height="420"></p>
<p align="center"><i>The finished device (left) and the first bench test with loose wires (right).</i></p>

<p align="center"><img src="docs/wiring.png" width="760"></p>

<p align="center"><b>A Flipper-style multi-radio gadget you can build from cheap, easy-to-find modules, with every pin and every pitfall documented.</b></p>

## Why build this?

- 💰 **Cheap.** All parts are common hobby modules (ESP32-S3, CC1101, nRF24, PN532, ST7789), a fraction of the price of commercial devices.
- 📡 **Many radios in one box**: Wi-Fi, BLE, NFC, 433 MHz, 2.4 GHz and IR.
- 🧭 **Two firmware choices.** Use a simple, readable menu firmware written from scratch, or the full **Bruce** firmware with a ready board profile.
- 🛡️ **A network ad blocker in your pocket.** The menu firmware can act as a DNS sinkhole for your home network, with Turkish blocklists included.
- 🪛 **Honest bring-up notes.** Real problems and how they were solved: shared SPI strips, a CC1101 that stops in RX, PSRAM flags, the FastLED macro clash.

A home-built, Pentrix-style handheld on an ESP32-S3 with a colour screen, a rotary encoder and several radio modules: Wi-Fi, BLE, NFC, IR, 2.4 GHz and sub-GHz. It runs either my own menu firmware (`sketchler/pentrix_menu`) or the open-source **Bruce** firmware with a custom board profile (`bruce-kart-profili`). The case is 3D printed.

**Scope:** passive and legitimate use only (scanning, reading, receiving, testing your own devices). No jamming, no deauth, no attacking other people's networks. Check your local radio laws before transmitting on any band.

## Hardware

| Part | Exact module | Bus / pins (ESP32-S3 GPIO) |
|---|---|---|
| MCU | **ESP32-S3-N16R8** dev board (16 MB flash, 8 MB octal PSRAM, CH343 UART port + native USB) | — |
| Display | **2.0" ST7789V** 240×320 SPI TFT | CS 10, DC 11, RST 12, SDA 13, SCL 14 (backlight always on) |
| Input | **KY-040** rotary encoder with push button | CLK 15, DT 16, SW 17 |
| NFC | **NXP PN532** module in I2C mode | SDA 7, SCL 6 |
| 2.4 GHz | **nRF24L01+** | SCK 39, MOSI 38, MISO 40, CSN 41, CE 4 |
| Sub-GHz | **TI CC1101** 433 MHz module | SCK 3, MOSI 46, MISO 8, CSN 9, GDO0 18 |
| Storage | microSD SPI module (on **3.3 V**; the board's "5V" pin is input-only) | SCK 1, MOSI 2, MISO 5, CS 42 |
| IR | **VS1838B** receiver + 940 nm IR LED | RX 21, TX 47 |
| 125 kHz RFID | **RDM6300** (planned, not fitted) | RX 48 |
| Power | 1S LiPo + **TP4056** charger + **MT3608** boost, or a 10,000 mAh power bank in a printed holder | 5 V pin |

Every module has its **own direct wires**. Only 3V3 and GND are shared. An early attempt with shared SPI "hub" strips on perfboard failed (a shorted MISO strip held the line low), so shared buses were dropped. A **HopeRF RFM69HCW** was also dropped: its bare 2 mm-pitch module is too hard to wire by hand.

## Firmware option 1: own menu (`sketchler/pentrix_menu`)

Arduino-ESP32 **core 2.0.17**, **TFT_eSPI** (with `USE_FSPI_PORT` and `TFT_RGB_ORDER TFT_BGR`), FQBN `esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi`. Turn the encoder to move, press to select, long-press to go back. Features:

- Module self-test (shows OK / missing for each module)
- Wi-Fi scanner and BLE scanner
- NFC card reader (PN532 driven with raw frames)
- Sub-GHz RSSI meter and a simple signal analyser (CC1101)
- nRF24 2.4 GHz channel activity scan
- **Network ad blocker**: the ESP32 joins your router and runs a DNS server on port 53. It answers ad and tracker domains with `0.0.0.0` and forwards everything else to 1.1.1.1. The blocklists are a general list plus two Turkish lists (Turkish-Ad-Hosts, Turk-AdFilter), stored as a sorted array of 64-bit hashes in PSRAM. Wi-Fi setup works three ways: on-device keyboard, WPS button, or a captive setup portal (`Pentrix-Kurulum` access point). **Change the setup portal password in the code before you use it.**

The other folders in `sketchler/` are the step-by-step bring-up and diagnostic sketches used to verify each module: pin diagnostics, CSN toggle tests, raw SD access, IR TX/RX, and more.

## Firmware option 2: Bruce with a custom board

[Bruce](https://github.com/pr3y/Bruce) 1.16.1 is built with PlatformIO using the board profile in `bruce-kart-profili/boards/`. Copy `pentrix-diy/` and `_boards_json/pentrix-diy.json` into a Bruce source tree, then build `env:pentrix-diy`.

What was needed to make it work:
- `-DBOARD_HAS_PSRAM=1`: without it, PSRAM is not detected.
- `USE_HSPI_PORT` instead of `USE_FSPI_PORT`: with FSPI, `tft.init()` hung forever in Bruce's TFT_eSPI fork on core 3.x.
- `-DARDUINO_USB_CDC_ON_BOOT=0`, so boot logs appear on the CH343 UART port.
- `lib_ignore = FastLED`: FastLED's `FP` type name collides with Bruce's `#define FP 1`, and this board has no RGB LED anyway.
- `interface.cpp`: encoder-only input. Rotate for previous/next, short press (under 600 ms) to select, long press for Esc/Back.
- Custom boot animation: put `/boot.gif` on the SD card or LittleFS. No code change is needed.

**Known issue:** the CC1101 answers fine in idle, but stops responding about 2 ms after the RX strobe (`SRX`). This happens even in a minimal stand-alone sketch, so it is most likely a power or decoupling problem on this module, not a Bruce bug. A small patch to the SmartRC driver's `Reset()` (wait for the chip to be ready after `SRES`) fixed re-initialisation, but not this RX problem.

## Case (`kutu/`)

![case parts](docs/case-parts.png)


Parametric Python scripts generate the STL files: a 70 × 160 × 60 mm body with a front plate, a screen bezel, an encoder knob and lever, and a power-bank holder that hooks over the back wall. They were printed in PLA on an **Anycubic Kobra X**. The PNG files are previews.

## License

My own code (sketches, case scripts) is MIT, see [LICENSE](LICENSE). The files in `bruce-kart-profili/` are derived from Bruce and are licensed under **AGPL-3.0** like Bruce itself (see `bruce-kart-profili/LICENSE-AGPL-NOTE.md`).
