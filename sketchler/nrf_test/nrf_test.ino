#include <SPI.h>

#define NRF_CE   4
#define NRF_CSN  5
#define NRF_SCK  6
#define NRF_MOSI 7
#define NRF_MISO 8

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
  pinMode(NRF_CE, OUTPUT);
  digitalWrite(NRF_CE, LOW);
  pinMode(NRF_CSN, OUTPUT);
  digitalWrite(NRF_CSN, HIGH);
  nrfSPI.begin(NRF_SCK, NRF_MISO, NRF_MOSI, -1);
  delay(200);
}

void loop() {
  uint8_t config  = readReg(0x00);
  uint8_t setupAw = readReg(0x03);
  uint8_t rfCh    = readReg(0x05);
  uint8_t rfSetup = readReg(0x06);
  uint8_t status  = readReg(0x07);
  Serial.printf("CONFIG=0x%02X SETUP_AW=0x%02X RF_CH=0x%02X RF_SETUP=0x%02X STATUS=0x%02X\n",
                config, setupAw, rfCh, rfSetup, status);
  if (setupAw == 0x03 && status == 0x0E) {
    Serial.println("NRF24 BULUNDU");
  } else {
    Serial.println("NRF24 YOK (kablo/guc sorunu)");
  }
  delay(1000);
}
