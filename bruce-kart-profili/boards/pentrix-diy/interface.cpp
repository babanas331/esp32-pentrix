#include "core/powerSave.h"
#include <interface.h>
#include <Wire.h>

// Rotary encoder (KY-040)
#include <rotary_decoder.h>
extern RotaryDecoder *encoder;
RotaryDecoder *encoder = nullptr;
void pollEncoder(void) { encoder->poll(); }

/***************************************************************************************
** Function name: _setup_gpio()
** Description:   initial setup for the Pentrix DIY board
***************************************************************************************/
void _setup_gpio() {
    // PN532 I2C bus
    Wire.begin(SDA, SCL);
    bruceConfigPins.rfModule = CC1101_SPI_MODULE;
    bruceConfigPins.rfidModule = PN532_I2C_MODULE;
    bruceConfigPins.irRx = RXLED;
    bruceConfigPins.irTx = TXLED;

    pinMode(ENCODER_KEY, INPUT_PULLUP);
    pinMode(ENCODER_INA, INPUT_PULLUP);
    pinMode(ENCODER_INB, INPUT_PULLUP);
    encoder = new RotaryDecoder();
    encoder->begin(ENCODER_INA, ENCODER_INB, 4);
}

/***************************************************************************************
** Function name: getBattery()
** Description:   no fuel-gauge chip wired yet (TP4056/MT3608/LiPo, no bq27220)
***************************************************************************************/

int getBattery() { return 0; }
bool isCharging() { return false; }

/*********************************************************************
** Function: setBrightness
** No backlight control pin wired (TFT_BL = -1); backlight stays on.
**********************************************************************/
void _setBrightness(uint8_t brightval) {}

/*********************************************************************
** Function: InputHandler
** Encoder-only input: rotate = Prev/Next.
** No separate Esc/Back button, so the encoder button does both:
**   short press (released before 600 ms) = Select
**   long press  (held 600 ms)            = Esc / Back
**********************************************************************/
void InputHandler(void) {
    static unsigned long tm2 = millis(); // delay between select and encoder move
    static unsigned long lastEncoderMoveMs = 0;
    static unsigned long btnDownMs = 0; // 0 = button not held
    static bool escSent = false;
    static int posDifference = 0;
    static int lastPos = 0;
    const unsigned long LONG_PRESS_MS = 600;
    bool selEvent = false;
    bool escEvent = false;

    int newPos = encoder->getPosition();
    if (newPos != lastPos) {
        posDifference += (newPos - lastPos);
        RotaryNetSteps += (newPos - lastPos);
        lastPos = newPos;
        lastEncoderMoveMs = millis();
    } else if (posDifference != 0 && millis() - lastEncoderMoveMs > 30) {
        posDifference = 0;
    }

    // Encoder button: Select on a short press (fires on release), Esc once it has been held long enough.
    if (digitalRead(SEL_BTN) == BTN_ACT) {
        if (btnDownMs == 0) {
            btnDownMs = millis();
            escSent = false;
        } else if (!escSent && millis() - btnDownMs >= LONG_PRESS_MS) {
            escEvent = true;
            escSent = true;
        }
    } else if (btnDownMs != 0) {
        // ignore contact bounce (< 30 ms) and the release that ends a long press
        if (!escSent && millis() - btnDownMs >= 30 && millis() - tm2 > 200) selEvent = true;
        btnDownMs = 0;
    }

    if (posDifference != 0 || selEvent || escEvent) {
        if (!wakeUpScreen()) AnyKeyPress = true;
        else return;
    }
    if (posDifference > 0) {
        PrevPress = true;
        posDifference--;
        tm2 = millis();
    }
    if (posDifference < 0) {
        NextPress = true;
        posDifference++;
        tm2 = millis();
    }
    if (selEvent) {
        posDifference = 0;
        SelPress = true;
    }
    if (escEvent) {
        posDifference = 0;
        EscPress = true;
    }
}

void powerOff() {}
void checkReboot() {}
