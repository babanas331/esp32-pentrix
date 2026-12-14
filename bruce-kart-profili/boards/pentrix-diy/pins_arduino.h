#ifndef Pins_Arduino_h
#define Pins_Arduino_h

#include "soc/soc_caps.h"
#include <stdint.h>

#define USB_VID 0x303a
#define USB_PID 0x1001

static const uint8_t TX = 43;
static const uint8_t RX = 44;

// Default/global SPI object -> points at the SD card bus.
// TFT, CC1101 and NRF24 each run on their own fully separate wires below
// (not shared strips - see project notes: a shared MISO strip caused problems before).
#define SPI_SCK_PIN  1
#define SPI_MOSI_PIN 2
#define SPI_MISO_PIN 5
#define SPI_SS_PIN   42
static const uint8_t SCK  = SPI_SCK_PIN;
static const uint8_t MOSI = SPI_MOSI_PIN;
static const uint8_t MISO = SPI_MISO_PIN;
static const uint8_t SS   = SPI_SS_PIN;

// PN532 NFC - I2C bus
#define GROVE_SDA 7
#define GROVE_SCL 6
static const uint8_t SDA = GROVE_SDA;
static const uint8_t SCL = GROVE_SCL;

// ---- TFT_eSPI: 2.0" ST7789V, 240x320 ----
// Matches the working User_Setup.h from the TFT_eSPI library setup used by the sketches
#define USER_SETUP_LOADED 1
#define ST7789_DRIVER     1
#define USE_HSPI_PORT
#define TFT_RGB_ORDER TFT_BGR
#define TFT_INVERSION_ON
#define SMOOTH_FONT 1
#define TFT_WIDTH  240
#define TFT_HEIGHT 320
#define TFT_MISO -1
#define TFT_MOSI 13 // SDA
#define TFT_SCLK 14 // SCL
#define TFT_CS   10
#define TFT_DC   11
#define TFT_RST  12
#define TFT_BL   -1 // no backlight control pin wired, backlight is tied on
#define TOUCH_CS -1
// Kept at the same 5 MHz that your own working User_Setup.h used - these are
// breadboard jumper wires, not a clean PCB trace, and the default template's
// 40 MHz is too fast for that and will likely show garbage or a blank screen.
#define SPI_FREQUENCY      5000000
#define SPI_READ_FREQUENCY 5000000
#define SPI_TOUCH_FREQUENCY 2500000

#define HAS_SCREEN
#define ROTATION 1
#define MINBRIGHT (uint8_t)1

#define FP 1
#define FM 2
#define FG 3

// ---- SD card (wired, not yet tested - no card on hand) ----
#define SDCARD_CS   42
#define SDCARD_SCK  1
#define SDCARD_MISO 5
#define SDCARD_MOSI 2

// ---- NRF24 - direct wires, own SPI ----
#define USE_NRF24_VIA_SPI
#define NRF24_CE_PIN   4
#define NRF24_SS_PIN   41
#define NRF24_MOSI_PIN 38
#define NRF24_SCK_PIN  39
#define NRF24_MISO_PIN 40

// ---- CC1101 - direct wires, own SPI ----
#define USE_CC1101_VIA_SPI
#define CC1101_GDO0_PIN 18
#define CC1101_SS_PIN   9
#define CC1101_MOSI_PIN 46
#define CC1101_SCK_PIN  3
#define CC1101_MISO_PIN 8
#define CC1101_GDO2_PIN -1 // not wired

// ---- IR ----
// NOTE: hardware currently broken (VS1838B receiver OUT leg broke;
// TX LED wired with reversed polarity) - pins are wired for when it's fixed.
#define TXLED 47
#define RXLED 21
#define LED_ON  HIGH
#define LED_OFF LOW

// ---- Rotary encoder (KY-040): CLK15 DT16 SW17 ----
#define HAS_ENCODER
#define ENCODER_INA 15 // CLK
#define ENCODER_INB 16 // DT
#define ENCODER_KEY 17 // SW
#define HAS_BTN 1
#define BTN_ALIAS "\"OK\""
#define SEL_BTN ENCODER_KEY
#define UP_BTN -1
#define DW_BTN -1
#define BTN_ACT LOW

#endif /* Pins_Arduino_h */
