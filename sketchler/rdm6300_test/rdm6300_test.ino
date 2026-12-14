#include <TFT_eSPI.h>
#define RDM_RX 48
TFT_eSPI tft = TFT_eSPI();
uint8_t buf[14];
int n = 0;
uint32_t bytesSeen = 0;

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600, SERIAL_8N1, RDM_RX, -1);
  tft.init(); tft.setRotation(1); tft.fillScreen(TFT_BLACK); tft.setTextSize(2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(10, 20); tft.print("RDM6300: kart tut");
  Serial.println("RDM6300 bekliyor, 125 kHz kart yaklastir");
}

void loop() {
  while (Serial1.available()) {
    uint8_t c = Serial1.read();
    bytesSeen++;
    if (c == 0x02) n = 0;
    if (n < 14) buf[n++] = c;
    if (n == 14 && buf[13] == 0x03) {
      char id[11]; memcpy(id, buf + 1, 10); id[10] = 0;
      Serial.printf("KART OKUNDU: %s\n", id);
      tft.fillScreen(TFT_BLACK);
      tft.setTextColor(TFT_GREEN, TFT_BLACK);
      tft.setCursor(10, 20); tft.print("KART OKUNDU");
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.setCursor(10, 60); tft.print(id);
      n = 0;
    }
  }
}
