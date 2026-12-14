#include <SPI.h>
#define SD_SCK 1
#define SD_MOSI 2
#define SD_MISO 5
#define SD_CS 42
SPIClass sp(HSPI);
SPISettings st(400000, MSBFIRST, SPI_MODE0);

uint8_t cmd(uint8_t c, uint32_t arg, uint8_t crc, uint8_t *extra = nullptr) {
  sp.transfer(0xFF);
  sp.transfer(0x40 | c);
  sp.transfer(arg >> 24); sp.transfer(arg >> 16); sp.transfer(arg >> 8); sp.transfer(arg);
  sp.transfer(crc);
  uint8_t r = 0xFF;
  for (int i = 0; i < 16; i++) { r = sp.transfer(0xFF); if (r != 0xFF) break; }
  if (extra) for (int i = 0; i < 4; i++) extra[i] = sp.transfer(0xFF);
  return r;
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  sp.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
}

void loop() {
  sp.beginTransaction(st);
  digitalWrite(SD_CS, HIGH);
  for (int i = 0; i < 20; i++) sp.transfer(0xFF);
  digitalWrite(SD_CS, LOW);
  uint8_t r0 = cmd(0, 0, 0x95);
  Serial.printf("CMD0 cevap: 0x%02X (0x01 beklenir, 0xFF=hic cevap yok)\n", r0);
  if (r0 == 0x01) {
    uint8_t e[4];
    uint8_t r8 = cmd(8, 0x1AA, 0x87, e);
    Serial.printf("CMD8 cevap: 0x%02X  echo=%02X%02X%02X%02X (000001AA beklenir)\n", r8, e[0], e[1], e[2], e[3]);
    uint8_t r = 0xFF;
    for (int i = 0; i < 200; i++) {
      cmd(55, 0, 0x65);
      r = cmd(41, 0x40000000, 0x77);
      if (r == 0x00) break;
      delay(10);
    }
    Serial.printf("ACMD41 cevap: 0x%02X (0x00 = kart hazir)\n", r);
    if (r == 0x00) {
      uint8_t o[4];
      cmd(58, 0, 0xFD, o);
      Serial.printf("OCR: %02X%02X%02X%02X  (SDHC/SDXC ise ilk bit 1: %s)\n", o[0], o[1], o[2], o[3], (o[0] & 0x40) ? "evet" : "hayir");
      Serial.println("SONUC: KART CEVAP VERIYOR, kablolama dogru. Sorun sadece biçim (exFAT).");
    }
  } else {
    Serial.println("SONUC: kart hic cevap vermiyor -> kablo/guc/yuva sorunu");
  }
  digitalWrite(SD_CS, HIGH);
  sp.endTransaction();
  Serial.println("---");
  delay(3000);
}
