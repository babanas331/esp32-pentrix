#include <SPI.h>

#define NRF_CSN  41
#define CC_SCK   3
#define CC_MOSI  46
#define CC_MISO  8
#define CC_CSN   9
#define CC_GDO0  18

SPIClass ccSPI(HSPI);

bool waitMiso() {
  uint32_t t = millis();
  while (digitalRead(CC_MISO) == HIGH) {
    if (millis() - t > 50) return false;
  }
  return true;
}

uint8_t readStatus(uint8_t addr) {
  ccSPI.beginTransaction(SPISettings(500000, MSBFIRST, SPI_MODE0));
  digitalWrite(CC_CSN, LOW);
  waitMiso();
  ccSPI.transfer(addr | 0xC0);
  uint8_t v = ccSPI.transfer(0x00);
  digitalWrite(CC_CSN, HIGH);
  ccSPI.endTransaction();
  return v;
}

void reset() {
  ccSPI.beginTransaction(SPISettings(500000, MSBFIRST, SPI_MODE0));
  digitalWrite(CC_CSN, HIGH);
  delayMicroseconds(10);
  digitalWrite(CC_CSN, LOW);
  delayMicroseconds(10);
  digitalWrite(CC_CSN, HIGH);
  delayMicroseconds(50);
  digitalWrite(CC_CSN, LOW);
  waitMiso();
  ccSPI.transfer(0x30);  // SRES
  waitMiso();
  digitalWrite(CC_CSN, HIGH);
  ccSPI.endTransaction();
}

void setup() {
  Serial.begin(115200);
  pinMode(NRF_CSN, OUTPUT);
  digitalWrite(NRF_CSN, HIGH);
  pinMode(CC_CSN, OUTPUT);
  digitalWrite(CC_CSN, HIGH);
  pinMode(CC_MISO, INPUT);
  pinMode(CC_GDO0, INPUT);
  ccSPI.begin(CC_SCK, CC_MISO, CC_MOSI, -1);
  delay(200);
  reset();
}

void loop() {
  uint8_t part = readStatus(0x30);
  uint8_t ver  = readStatus(0x31);
  Serial.printf("PARTNUM=0x%02X VERSION=0x%02X\n", part, ver);
  if (part == 0x00 && ver != 0x00 && ver != 0xFF) {
    Serial.println("CC1101 BULUNDU");
  } else {
    Serial.println("CC1101 YOK (kablo/guc sorunu)");
  }
  delay(1000);
}
