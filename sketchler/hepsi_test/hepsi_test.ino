#include <SPI.h>
#include <TFT_eSPI.h>

// NRF24 (donanim SPI, HSPI)
#define NRF_CE 4
#define NRF_CSN 41
#define NRF_SCK 39
#define NRF_MOSI 38
#define NRF_MISO 40
// CC1101 (yazilim SPI)
#define CC_SCK 3
#define CC_MOSI 46
#define CC_MISO 8
#define CC_CSN 9

TFT_eSPI tft = TFT_eSPI();
SPIClass nrfSPI(HSPI);

uint8_t nrfRead(uint8_t reg) {
  nrfSPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(NRF_CSN, LOW);
  nrfSPI.transfer(reg & 0x1F);
  uint8_t v = nrfSPI.transfer(0xFF);
  digitalWrite(NRF_CSN, HIGH);
  nrfSPI.endTransaction();
  return v;
}

uint8_t ccXfer(uint8_t b) {
  uint8_t r = 0;
  for (int i = 7; i >= 0; i--) {
    digitalWrite(CC_MOSI, (b >> i) & 1);
    delayMicroseconds(2);
    digitalWrite(CC_SCK, HIGH);
    delayMicroseconds(2);
    r = (r << 1) | digitalRead(CC_MISO);
    digitalWrite(CC_SCK, LOW);
  }
  return r;
}

bool waitMiso() {
  uint32_t t = millis();
  while (digitalRead(CC_MISO) == HIGH) if (millis() - t > 50) return false;
  return true;
}

uint8_t ccStatus(uint8_t addr) {
  digitalWrite(CC_CSN, LOW);
  waitMiso();
  ccXfer(addr | 0xC0);
  uint8_t v = ccXfer(0x00);
  digitalWrite(CC_CSN, HIGH);
  return v;
}

void ccReset() {
  digitalWrite(CC_CSN, HIGH); delayMicroseconds(10);
  digitalWrite(CC_CSN, LOW);  delayMicroseconds(10);
  digitalWrite(CC_CSN, HIGH); delayMicroseconds(50);
  digitalWrite(CC_CSN, LOW);
  waitMiso();
  ccXfer(0x30);
  waitMiso();
  digitalWrite(CC_CSN, HIGH);
}

void setup() {
  Serial.begin(115200);
  pinMode(NRF_CE, OUTPUT);  digitalWrite(NRF_CE, LOW);
  pinMode(NRF_CSN, OUTPUT); digitalWrite(NRF_CSN, HIGH);
  pinMode(CC_CSN, OUTPUT);  digitalWrite(CC_CSN, HIGH);
  pinMode(CC_SCK, OUTPUT);  digitalWrite(CC_SCK, LOW);
  pinMode(CC_MOSI, OUTPUT); digitalWrite(CC_MOSI, LOW);
  pinMode(CC_MISO, INPUT);
  nrfSPI.begin(NRF_SCK, NRF_MISO, NRF_MOSI, -1);
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextSize(2);
  delay(300);
  ccReset();
}

void loop() {
  bool nrfOk = (nrfRead(0x03) == 0x03 && nrfRead(0x07) == 0x0E);
  uint8_t part = ccStatus(0x30), ver = ccStatus(0x31);
  bool ccOk = (part == 0x00 && ver != 0x00 && ver != 0xFF);
  Serial.printf("NRF24 %s | CC1101 %s\n", nrfOk ? "OK" : "YOK", ccOk ? "OK" : "YOK");

  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(10, 10);  tft.print("MODUL TESTI");
  tft.setCursor(10, 60);  tft.setTextColor(nrfOk ? TFT_GREEN : TFT_RED, TFT_BLACK);
  tft.print(nrfOk ? "NRF24  : OK     " : "NRF24  : YOK    ");
  tft.setCursor(10, 100); tft.setTextColor(ccOk ? TFT_GREEN : TFT_RED, TFT_BLACK);
  tft.print(ccOk ? "CC1101 : OK     " : "CC1101 : YOK    ");
  delay(1000);
}
