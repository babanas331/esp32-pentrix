#include <Wire.h>

#define I2C_SDA 7
#define I2C_SCL 6
#define PN532_ADDR 0x24

bool waitReady(uint8_t n, uint8_t *buf, uint32_t timeoutMs) {
  uint32_t t = millis();
  while (millis() - t < timeoutMs) {
    if (Wire.requestFrom((uint8_t)PN532_ADDR, n) == n) {
      for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
      if (buf[0] & 0x01) return true;
    }
    delay(10);
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(100000);
  delay(500);
}

void loop() {
  Serial.print("I2C tarama:");
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf(" 0x%02X", a);
      found++;
    }
  }
  if (!found) Serial.print(" hicbir cihaz yok");
  Serial.println();

  // GetFirmwareVersion
  const uint8_t cmd[] = {0x00, 0x00, 0xFF, 0x02, 0xFE, 0xD4, 0x02, 0x2A, 0x00};
  Wire.beginTransmission(PN532_ADDR);
  Wire.write(cmd, sizeof(cmd));
  if (Wire.endTransmission() != 0) {
    Serial.println("PN532 YOK (komut gonderilemedi)");
    delay(1500);
    return;
  }
  uint8_t buf[20];
  if (!waitReady(7, buf, 500)) {
    Serial.println("PN532 ACK yok");
    delay(1500);
    return;
  }
  if (!waitReady(13, buf, 500)) {
    Serial.println("PN532 cevap yok");
    delay(1500);
    return;
  }
  Serial.print("Cevap:");
  for (int i = 0; i < 13; i++) Serial.printf(" %02X", buf[i]);
  Serial.println();
  if (buf[6] == 0xD5 && buf[7] == 0x03) {
    Serial.printf("PN532 BULUNDU (IC=0x%02X, surum %d.%d)\n", buf[8], buf[9], buf[10]);
  } else {
    Serial.println("PN532 cevap beklenmedik");
  }
  delay(1500);
}
