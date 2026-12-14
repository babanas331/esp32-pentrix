#include <SPI.h>

// NRF24
#define NRF_CE 4
#define NRF_CSN 41
#define NRF_SCK 39
#define NRF_MOSI 38
#define NRF_MISO 40
// CC1101
#define CC_SCK 3
#define CC_MOSI 46
#define CC_MISO 8
#define CC_CSN 9
#define CC_GDO0 18

SPIClass nrfSPI(HSPI);
SPIClass ccSPI(FSPI);

uint8_t nrfRead(uint8_t reg) {
  nrfSPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(NRF_CSN, LOW);
  nrfSPI.transfer(reg & 0x1F);
  uint8_t v = nrfSPI.transfer(0xFF);
  digitalWrite(NRF_CSN, HIGH);
  nrfSPI.endTransaction();
  return v;
}

bool waitMiso() {
  uint32_t t = millis();
  while (digitalRead(CC_MISO) == HIGH) if (millis() - t > 50) return false;
  return true;
}

uint8_t ccStatus(uint8_t addr) {
  ccSPI.beginTransaction(SPISettings(500000, MSBFIRST, SPI_MODE0));
  digitalWrite(CC_CSN, LOW);
  waitMiso();
  ccSPI.transfer(addr | 0xC0);
  uint8_t v = ccSPI.transfer(0x00);
  digitalWrite(CC_CSN, HIGH);
  ccSPI.endTransaction();
  return v;
}

void ccReset() {
  ccSPI.beginTransaction(SPISettings(500000, MSBFIRST, SPI_MODE0));
  digitalWrite(CC_CSN, HIGH); delayMicroseconds(10);
  digitalWrite(CC_CSN, LOW);  delayMicroseconds(10);
  digitalWrite(CC_CSN, HIGH); delayMicroseconds(50);
  digitalWrite(CC_CSN, LOW);
  waitMiso();
  ccSPI.transfer(0x30);
  waitMiso();
  digitalWrite(CC_CSN, HIGH);
  ccSPI.endTransaction();
}

void setup() {
  Serial.begin(115200);
  pinMode(NRF_CE, OUTPUT);  digitalWrite(NRF_CE, LOW);
  pinMode(NRF_CSN, OUTPUT); digitalWrite(NRF_CSN, HIGH);
  pinMode(CC_CSN, OUTPUT);  digitalWrite(CC_CSN, HIGH);
  pinMode(CC_MISO, INPUT);
  pinMode(CC_GDO0, INPUT);
  nrfSPI.begin(NRF_SCK, NRF_MISO, NRF_MOSI, -1);
  ccSPI.begin(CC_SCK, CC_MISO, CC_MOSI, -1);
  delay(300);
  ccReset();
}

void loop() {
  uint8_t aw = nrfRead(0x03), st = nrfRead(0x07), cf = nrfRead(0x00);
  Serial.printf("NRF24: CONFIG=0x%02X SETUP_AW=0x%02X STATUS=0x%02X -> %s\n", cf, aw, st,
                (aw == 0x03 && st == 0x0E) ? "BULUNDU" : "YOK");
  uint8_t part = ccStatus(0x30), ver = ccStatus(0x31);
  Serial.printf("CC1101: PARTNUM=0x%02X VERSION=0x%02X -> %s\n", part, ver,
                (part == 0x00 && ver != 0x00 && ver != 0xFF) ? "BULUNDU" : "YOK");
  Serial.println();
  delay(1500);
}

