#include <TFT_eSPI.h>

#define ENC_CLK 15
#define ENC_DT  16
#define ENC_SW  17

TFT_eSPI tft = TFT_eSPI();

int count = 0;
uint8_t prevState = 0;
int8_t acc = 0;
bool pressed = false;

// Quadrature transition table: index = (prev << 2) | curr
const int8_t table[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

void draw() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(3);
  tft.setCursor(10, 40);
  tft.print("Sayac: ");
  tft.print(count);
  tft.setCursor(10, 100);
  tft.setTextColor(pressed ? TFT_GREEN : TFT_RED, TFT_BLACK);
  tft.print(pressed ? "BASILI" : "birakildi");
}

void setup() {
  Serial.begin(115200);
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);
  tft.init();
  tft.setRotation(1);
  prevState = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  draw();
}

void loop() {
  uint8_t curr = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  if (curr != prevState) {
    acc += table[(prevState << 2) | curr];
    prevState = curr;
    if (acc >= 4 || acc <= -4) {
      count += acc / 4;
      acc = 0;
      Serial.println(count);
      draw();
    }
  }
  bool p = digitalRead(ENC_SW) == LOW;
  if (p != pressed) {
    pressed = p;
    Serial.println(p ? "basili" : "birakildi");
    draw();
    delay(20);
  }
}
