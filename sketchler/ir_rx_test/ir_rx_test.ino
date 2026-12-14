#include <TFT_eSPI.h>
#define IR_RX 21
TFT_eSPI tft = TFT_eSPI();
volatile uint32_t edges = 0;
void IRAM_ATTR onEdge() { edges++; }
uint32_t total = 0;
void setup() {
  Serial.begin(115200);
  pinMode(IR_RX, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(IR_RX), onEdge, CHANGE);
  tft.init(); tft.setRotation(1); tft.fillScreen(TFT_BLACK); tft.setTextSize(3);
}
void loop() {
  static uint32_t last = 0;
  uint32_t e = edges;
  if (e != last) {
    total += (e - last);
    last = e;
    delay(120);  // bir tus basisi bitsin
    uint32_t e2 = edges;
    total += (e2 - last);
    last = e2;
    Serial.printf("IR sinyal geldi, toplam kenar=%lu\n", (unsigned long)total);
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.setCursor(10, 40);  tft.print("IR SINYAL!");
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(10, 90);  tft.print(total);
  }
  delay(10);
}
