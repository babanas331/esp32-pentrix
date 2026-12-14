#include <SPI.h>
#include <Wire.h>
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
// PN532 I2C
#define I2C_SDA 7
#define I2C_SCL 6
#define PN532_ADDR 0x24
// Encoder
#define ENC_CLK 15
#define ENC_DT 16
#define ENC_SW 17
// IR verici
#define IR_TX 47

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
bool nrfOk() { return nrfRead(0x03) == 0x03 && nrfRead(0x07) == 0x0E; }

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
bool ccOk() {
  ccReset();
  uint8_t part = ccStatus(0x30), ver = ccStatus(0x31);
  return part == 0x00 && ver != 0x00 && ver != 0xFF;
}

bool pnReady(uint8_t n, uint8_t *buf, uint32_t timeoutMs) {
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
bool pnOk() {
  const uint8_t cmd[] = {0x00, 0x00, 0xFF, 0x02, 0xFE, 0xD4, 0x02, 0x2A, 0x00};
  Wire.beginTransmission(PN532_ADDR);
  Wire.write(cmd, sizeof(cmd));
  if (Wire.endTransmission() != 0) return false;
  uint8_t buf[20];
  if (!pnReady(7, buf, 500)) return false;
  if (!pnReady(13, buf, 500)) return false;
  return buf[6] == 0xD5 && buf[7] == 0x03;
}

int line = 0;
void result(const char *name, bool ok, const char *extra = nullptr) {
  int y = 34 + line * 24;
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(10, y);
  tft.print(name);
  tft.setCursor(150, y);
  if (extra) { tft.setTextColor(TFT_YELLOW, TFT_BLACK); tft.print(extra); }
  else { tft.setTextColor(ok ? TFT_GREEN : TFT_RED, TFT_BLACK); tft.print(ok ? "OK" : "YOK"); }
  Serial.printf("%s: %s\n", name, extra ? extra : (ok ? "OK" : "YOK"));
  line++;
}

void setup() {
  Serial.begin(115200);
  pinMode(NRF_CE, OUTPUT);  digitalWrite(NRF_CE, LOW);
  pinMode(NRF_CSN, OUTPUT); digitalWrite(NRF_CSN, HIGH);
  pinMode(CC_CSN, OUTPUT);  digitalWrite(CC_CSN, HIGH);
  pinMode(CC_SCK, OUTPUT);  digitalWrite(CC_SCK, LOW);
  pinMode(CC_MOSI, OUTPUT); digitalWrite(CC_MOSI, LOW);
  pinMode(CC_MISO, INPUT);
  pinMode(ENC_CLK, INPUT_PULLUP); pinMode(ENC_DT, INPUT_PULLUP); pinMode(ENC_SW, INPUT_PULLUP);
  pinMode(IR_TX, OUTPUT); digitalWrite(IR_TX, LOW);
  nrfSPI.begin(NRF_SCK, NRF_MISO, NRF_MOSI, -1);
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(100000);

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setCursor(10, 8);
  tft.print("ACILIS TESTI");
  delay(300);

  result("Ekran", true);
  result("NRF24", nrfOk());
  result("CC1101", ccOk());
  result("PN532", pnOk());
  result("SD kart", false, "test yok");
  result("IR", false, "test yok");
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(10, 34 + line * 24 + 6);
  tft.print("Encoder: cevir/bas");
}

int cnt = 0;
uint8_t prev = 0;
const int8_t tbl[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
void loop() {
  static bool first = true;
  uint8_t cur = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  if (first) { prev = cur; first = false; }
  static int8_t acc = 0;
  acc += tbl[(prev << 2) | cur];
  prev = cur;
  bool changed = false;
  if (acc >= 4) { cnt++; acc = 0; changed = true; }
  if (acc <= -4) { cnt--; acc = 0; changed = true; }
  static bool lastPress = false;
  bool pressed = digitalRead(ENC_SW) == LOW;
  if (changed || pressed != lastPress) {
    lastPress = pressed;
    int y = 34 + line * 24 + 32;
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(10, y);
    tft.printf("Sayac:%4d %s   ", cnt, pressed ? "BASILI" : "      ");
  }
}
