#include <SPI.h>

#define NRF_CE   4
#define NRF_CSN  41
#define SCK_PIN  38
#define MOSI_PIN 39
#define MISO_PIN 40

SPIClass nrfSPI(HSPI);

uint8_t readReg(uint8_t reg) {
  nrfSPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(NRF_CSN, LOW);
  nrfSPI.transfer(reg & 0x1F);
  uint8_t v = nrfSPI.transfer(0xFF);
  digitalWrite(NRF_CSN, HIGH);
  nrfSPI.endTransaction();
  return v;
}

void setup() {
  Serial.begin(115200);
  pinMode(42, OUTPUT);
  digitalWrite(42, HIGH);  // CC1101 CSN yuksek tut
  pinMode(NRF_CE, OUTPUT);
  digitalWrite(NRF_CE, LOW);
  pinMode(NRF_CSN, OUTPUT);
  digitalWrite(NRF_CSN, HIGH);
  nrfSPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN, -1);
  delay(200);
}

void loop() {
  uint8_t config  = readReg(0x00);
  uint8_t setupAw = readReg(0x03);
  uint8_t rfSetup = readReg(0x06);
  uint8_t status  = readReg(0x07);
  Serial.printf("CONFIG=0x%02X SETUP_AW=0x%02X RF_SETUP=0x%02X STATUS=0x%02X\n", config, setupAw, rfSetup, status);
  if (setupAw == 0x03 && status == 0x0E) Serial.println("NRF24 BULUNDU");
  else Serial.println("NRF24 YOK (kablo/guc sorunu)");
  delay(1000);
}
