// Pentrix menu: encoder ile gezinilen, pasif (sadece dinleme/okuma) araclar
// Cevir: sec | Bas: gir | Uzun bas: geri
#include <SPI.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "esp_wps.h"
#include "esp_wifi.h"
#include <WiFiUdp.h>
#include <Preferences.h>
#include <SPIFFS.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <string>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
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
#define IR_TX 47

TFT_eSPI tft = TFT_eSPI();
SPIClass nrfSPI(HSPI);

// ---------------- Girdi (encoder) ----------------
enum Ev { EV_NONE, EV_CW, EV_CCW, EV_CLICK, EV_LONG };
const int8_t tbl[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

Ev readEv() {
  static uint8_t prev = 3;
  static int8_t acc = 0;
  static bool init = false, down = false, longSent = false;
  static uint32_t t0 = 0;
  uint8_t cur = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  if (!init) { prev = cur; init = true; }
  acc += tbl[(prev << 2) | cur];
  prev = cur;
  if (acc >= 4) { acc = 0; return EV_CW; }
  if (acc <= -4) { acc = 0; return EV_CCW; }
  bool p = digitalRead(ENC_SW) == LOW;
  if (p && !down) { down = true; longSent = false; t0 = millis(); }
  else if (p && down && !longSent && millis() - t0 > 700) { longSent = true; return EV_LONG; }
  else if (!p && down) {
    down = false;
    if (!longSent && millis() - t0 > 30) return EV_CLICK;
  }
  return EV_NONE;
}

// ---------------- Ekran yardimcilari ----------------
void header(const char *t) {
  tft.fillScreen(TFT_BLACK);
  tft.fillRect(0, 0, 320, 24, TFT_NAVY);
  tft.setTextSize(2);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.setCursor(6, 4);
  tft.print(t);
}
void footer(const char *t) {
  tft.fillRect(0, 226, 320, 14, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.setCursor(4, 230);
  tft.print(t);
}
void msgLine(int y, const char *t, uint16_t col = TFT_WHITE) {
  tft.fillRect(0, y, 320, 16, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(col, TFT_BLACK);
  tft.setCursor(6, y + 4);
  tft.print(t);
}

// ---------------- NRF24 ----------------
void nrfWrite(uint8_t reg, uint8_t val) {
  nrfSPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  digitalWrite(NRF_CSN, LOW);
  nrfSPI.transfer(0x20 | (reg & 0x1F));
  nrfSPI.transfer(val);
  digitalWrite(NRF_CSN, HIGH);
  nrfSPI.endTransaction();
}
uint8_t nrfRead(uint8_t reg) {
  nrfSPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  digitalWrite(NRF_CSN, LOW);
  nrfSPI.transfer(reg & 0x1F);
  uint8_t v = nrfSPI.transfer(0xFF);
  digitalWrite(NRF_CSN, HIGH);
  nrfSPI.endTransaction();
  return v;
}
bool nrfOk() { return nrfRead(0x03) == 0x03 && nrfRead(0x07) == 0x0E; }

// ---------------- CC1101 (yazilim SPI) ----------------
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
void ccStrobe(uint8_t s) {
  digitalWrite(CC_CSN, LOW);
  waitMiso();
  ccXfer(s);
  digitalWrite(CC_CSN, HIGH);
}
void ccWrite(uint8_t a, uint8_t v) {
  digitalWrite(CC_CSN, LOW);
  waitMiso();
  ccXfer(a);
  ccXfer(v);
  digitalWrite(CC_CSN, HIGH);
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
void ccSetFreq(float mhz) {
  uint32_t f = (uint32_t)((double)mhz * 1e6 / (26e6 / 65536.0) + 0.5);
  ccWrite(0x0D, (f >> 16) & 0xFF);
  ccWrite(0x0E, (f >> 8) & 0xFF);
  ccWrite(0x0F, f & 0xFF);
}

// ---------------- PN532 (I2C) ----------------
bool pnReady(uint8_t n, uint8_t *buf, uint32_t timeoutMs) {
  uint32_t t = millis();
  while (millis() - t < timeoutMs) {
    if (Wire.requestFrom((uint8_t)PN532_ADDR, n) == n) {
      for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
      if (buf[0] & 0x01) return true;
    }
    delay(5);
  }
  return false;
}
// d: komut kodu + parametreler (TFI haric). rlen: beklenen cevap uzunlugu (durum baytiyla)
bool pnCmd(const uint8_t *d, uint8_t len, uint8_t *resp, uint8_t rlen, uint32_t to) {
  uint8_t fr[40];
  uint8_t l = len + 1;
  fr[0] = 0x00; fr[1] = 0x00; fr[2] = 0xFF;
  fr[3] = l;
  fr[4] = (uint8_t)(0x100 - l);
  fr[5] = 0xD4;
  uint8_t sum = 0xD4;
  for (uint8_t i = 0; i < len; i++) { fr[6 + i] = d[i]; sum += d[i]; }
  fr[6 + len] = (uint8_t)(0x100 - sum);
  fr[7 + len] = 0x00;
  Wire.beginTransmission(PN532_ADDR);
  Wire.write(fr, 8 + len);
  if (Wire.endTransmission() != 0) return false;
  uint8_t ack[8];
  if (!pnReady(7, ack, 100)) return false;
  if (rlen == 0) return true;
  return pnReady(rlen, resp, to);
}
bool pnOk() {
  const uint8_t cmd[] = {0x02};
  uint8_t buf[20];
  if (!pnCmd(cmd, 1, buf, 13, 500)) return false;
  return buf[6] == 0xD5 && buf[7] == 0x03;
}

// ---------------- Modul testi ----------------
int line = 0;
void result(const char *name, bool ok, const char *extra = nullptr) {
  int y = 34 + line * 24;
  tft.setTextSize(2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(10, y);
  tft.print(name);
  tft.setCursor(150, y);
  if (extra) { tft.setTextColor(TFT_YELLOW, TFT_BLACK); tft.print(extra); }
  else { tft.setTextColor(ok ? TFT_GREEN : TFT_RED, TFT_BLACK); tft.print(ok ? "OK" : "YOK"); }
  Serial.printf("%s: %s\n", name, extra ? extra : (ok ? "OK" : "YOK"));
  line++;
}

void modeTest() {
  while (true) {
    header("Modul testi");
    line = 0;
    result("Ekran", true);
    result("NRF24", nrfOk());
    result("CC1101", ccOk());
    result("PN532", pnOk());
    result("SD kart", false, "test yok");
    result("IR", false, "test yok");
    footer("bas: tekrar test   uzun bas: geri");
    Ev e;
    do { e = readEv(); delay(1); } while (e != EV_CLICK && e != EV_LONG);
    if (e == EV_LONG) return;
  }
}

// ---------------- Wi-Fi tarama ----------------
void drawWifi(int n, int top) {
  char b[48];
  tft.fillRect(0, 28, 320, 196, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setCursor(6, 30);
  snprintf(b, sizeof(b), "%d ag bulundu", n < 0 ? 0 : n);
  tft.print(b);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.setCursor(6, 42);
  tft.print("SSID                 dBm  kanal sifre");
  const int ROWS = 13;
  for (int r = 0; r < ROWS; r++) {
    int i = top + r;
    if (i >= n) break;
    String s = WiFi.SSID(i);
    if (s.length() == 0) s = "(gizli)";
    int rssi = WiFi.RSSI(i);
    uint16_t col = rssi > -60 ? TFT_GREEN : (rssi > -75 ? TFT_YELLOW : TFT_ORANGE);
    tft.setTextColor(col, TFT_BLACK);
    tft.setCursor(6, 56 + r * 13);
    snprintf(b, sizeof(b), "%-20.20s %4d  %3d   %s", s.c_str(), rssi, WiFi.channel(i),
             WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "acik" : "var");
    tft.print(b);
  }
}
void modeWifi() {
  header("Wi-Fi tarama");
  footer("cevir: kaydir  bas: yeniden tara  uzun bas: geri");
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  int n = 0, top = 0;
  bool need = true;
  while (true) {
    if (need) {
      msgLine(30, "Taraniyor...", TFT_YELLOW);
      n = WiFi.scanNetworks();
      if (n < 0) n = 0;
      top = 0;
      drawWifi(n, top);
      need = false;
    }
    Ev e = readEv();
    if (e == EV_LONG) { WiFi.scanDelete(); WiFi.mode(WIFI_OFF); return; }
    if (e == EV_CLICK) need = true;
    if (e == EV_CW && top < n - 13) { top++; drawWifi(n, top); }
    if (e == EV_CCW && top > 0) { top--; drawWifi(n, top); }
    delay(1);
  }
}

// ---------------- Bluetooth (BLE) tarama ----------------
struct BleDev { char addr[10]; char name[24]; int rssi; };
const int BLE_MAX = 40;
static BleDev bleList[BLE_MAX];

const char *bleVendor(uint16_t id) {
  switch (id) {
    case 0x004C: return "Apple";
    case 0x0075: return "Samsung";
    case 0x0006: return "Microsoft";
    case 0x00E0: return "Google";
    case 0x0087: return "Garmin";
    case 0x02E5: return "Xiaomi";
    case 0x0157: return "Huawei";
    case 0x0059: return "Nordic";
    case 0x00D2: return "Dialog";
    case 0x0499: return "Ruuvi";
  }
  return nullptr;
}

void drawBle(int n, int top) {
  char b[48];
  tft.fillRect(0, 28, 320, 196, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setCursor(6, 30);
  snprintf(b, sizeof(b), "%d cihaz bulundu", n);
  tft.print(b);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.setCursor(6, 42);
  tft.print("Ad / uretici        dBm  adres");
  for (int r = 0; r < 13; r++) {
    int i = top + r;
    if (i >= n) break;
    int rssi = bleList[i].rssi;
    uint16_t col = rssi > -60 ? TFT_GREEN : (rssi > -80 ? TFT_YELLOW : TFT_ORANGE);
    tft.setTextColor(col, TFT_BLACK);
    tft.setCursor(6, 56 + r * 13);
    snprintf(b, sizeof(b), "%-18.18s %4d  %s", bleList[i].name, rssi, bleList[i].addr);
    tft.print(b);
  }
}

void modeBle() {
  header("Bluetooth tarama");
  footer("cevir: kaydir  bas: yeniden tara  uzun bas: geri");
  static bool bleInit = false;
  if (!bleInit) { BLEDevice::init(""); bleInit = true; }
  BLEScan *sc = BLEDevice::getScan();
  sc->setActiveScan(true);
  sc->setInterval(100);
  sc->setWindow(99);
  int n = 0, top = 0;
  bool need = true;
  while (true) {
    if (need) {
      msgLine(30, "Taraniyor (4 sn)...", TFT_YELLOW);
      BLEScanResults found = sc->start(4, false);
      n = 0;
      for (int i = 0; i < found.getCount() && n < BLE_MAX; i++) {
        BLEAdvertisedDevice d = found.getDevice(i);
        BleDev &o = bleList[n];
        std::string a = d.getAddress().toString();
        size_t L = a.length();
        strncpy(o.addr, a.c_str() + (L > 8 ? L - 8 : 0), 9);
        o.addr[9] = 0;
        o.rssi = d.getRSSI();
        if (d.haveName() && d.getName().length() > 0) {
          strncpy(o.name, d.getName().c_str(), 23);
          o.name[23] = 0;
        } else {
          const char *v = nullptr;
          if (d.haveManufacturerData()) {
            std::string md = d.getManufacturerData();
            if (md.length() >= 2) v = bleVendor((uint8_t)md[0] | ((uint8_t)md[1] << 8));
          }
          if (v) snprintf(o.name, sizeof(o.name), "[%s]", v);
          else strcpy(o.name, "(isimsiz)");
        }
        n++;
      }
      sc->clearResults();
      // sinyale gore sirala (guclu uste)
      for (int i = 0; i < n - 1; i++)
        for (int j = 0; j < n - 1 - i; j++)
          if (bleList[j].rssi < bleList[j + 1].rssi) { BleDev t = bleList[j]; bleList[j] = bleList[j + 1]; bleList[j + 1] = t; }
      top = 0;
      drawBle(n, top);
      need = false;
    }
    Ev e = readEv();
    if (e == EV_LONG) return;
    if (e == EV_CLICK) need = true;
    if (e == EV_CW && top < n - 13) { top++; drawBle(n, top); }
    if (e == EV_CCW && top > 0) { top--; drawBle(n, top); }
    delay(1);
  }
}

// ---------------- NFC oku ----------------
void modeNfc() {
  header("NFC oku");
  footer("karti oku  |  uzun bas: geri");
  uint8_t buf[32];
  const uint8_t sam[] = {0x14, 0x01, 0x14, 0x01};
  const uint8_t cfg[] = {0x32, 0x05, 0x00, 0x01, 0x02};
  bool ok = pnCmd(sam, 4, buf, 10, 300) && pnCmd(cfg, 5, buf, 10, 300);
  if (!ok) {
    msgLine(40, "PN532 cevap vermiyor", TFT_RED);
    while (readEv() != EV_LONG) delay(1);
    return;
  }
  const uint8_t poll[] = {0x4A, 0x01, 0x00};
  String lastUid = "";
  int count = 0;
  msgLine(40, "Karti yaklastir...", TFT_YELLOW);
  while (true) {
    Ev e = readEv();
    if (e == EV_LONG) return;
    bool got = pnCmd(poll, 3, buf, 28, 400) && buf[7] == 0x4B && buf[8] >= 1;
    if (got) {
      uint8_t idlen = buf[13];
      if (idlen > 10) idlen = 10;
      char uid[40] = "";
      for (uint8_t i = 0; i < idlen; i++) snprintf(uid + strlen(uid), 4, "%02X ", buf[14 + i]);
      String cur = uid;
      if (cur != lastUid) {
        lastUid = cur;
        count++;
        const char *tip = "Bilinmeyen";
        switch (buf[12]) {
          case 0x08: tip = "Mifare Classic 1K"; break;
          case 0x18: tip = "Mifare Classic 4K"; break;
          case 0x00: tip = "Ultralight/NTAG"; break;
          case 0x20: tip = "DESFire/ISO-DEP"; break;
        }
        tft.fillRect(0, 28, 320, 196, TFT_BLACK);
        tft.setTextSize(2);
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.setCursor(8, 40);
        tft.print("KART BULUNDU");
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(8, 76);
        tft.print("UID:");
        tft.setCursor(8, 100);
        tft.print(uid);
        tft.setTextSize(1);
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.setCursor(8, 136);
        tft.printf("Tur: %s (SAK %02X)", tip, buf[12]);
        tft.setCursor(8, 152);
        tft.printf("UID uzunlugu: %d bayt   Okuma #%d", idlen, count);
        Serial.printf("NFC UID: %s\n", uid);
        footer("bas: yeniden ara   uzun bas: geri");
        // sonuc ekranda kalsin: kullanici basana kadar bekle
        Ev w;
        do { w = readEv(); delay(1); } while (w != EV_CLICK && w != EV_LONG);
        if (w == EV_LONG) return;
        lastUid = "";
        tft.fillRect(0, 28, 320, 196, TFT_BLACK);
        msgLine(40, "Karti yaklastir...", TFT_YELLOW);
        footer("karti oku  |  uzun bas: geri");
      }
    }
    delay(40);
  }
}

// ---------------- Sub-GHz RSSI (CC1101) ----------------
const float BANDS[] = {315.0, 433.92, 868.35, 915.0};
const int NB = 4;
const int NPT = 48;
const float STEP = 0.1;  // MHz

void modeSub() {
  header("Sub-GHz RSSI");
  footer("bas: bant degistir  uzun bas: geri");
  ccReset();
  int b = 1;
  int drawn[NPT];
  bool redraw = true;
  while (true) {
    float base = BANDS[b] - NPT * STEP / 2;
    if (redraw) {
      tft.fillRect(0, 28, 320, 196, TFT_BLACK);
      for (int i = 0; i < NPT; i++) drawn[i] = -1;
      tft.setTextSize(1);
      tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
      tft.setCursor(6, 196);
      tft.printf("%.1f", base);
      tft.setCursor(150, 196);
      tft.printf("%.2f", BANDS[b]);
      tft.setCursor(270, 196);
      tft.printf("%.1f MHz", base + NPT * STEP);
      redraw = false;
    }
    int best = -200, bi = 0;
    for (int i = 0; i < NPT; i++) {
      ccStrobe(0x36);
      ccSetFreq(base + i * STEP);
      ccStrobe(0x33);
      delay(1);
      ccStrobe(0x34);
      delay(2);
      uint8_t r = ccStatus(0x34);
      int dbm = (r >= 128) ? ((int)r - 256) / 2 - 74 : r / 2 - 74;
      int h = constrain((dbm + 110) * 2, 0, 140);
      if (h != drawn[i]) {
        int x = 16 + i * 6;
        tft.fillRect(x, 50, 5, 140, TFT_BLACK);
        uint16_t col = dbm > -70 ? TFT_RED : (dbm > -90 ? TFT_YELLOW : TFT_GREEN);
        if (h > 0) tft.fillRect(x, 190 - h, 5, h, col);
        drawn[i] = h;
      }
      if (dbm > best) { best = dbm; bi = i; }
      Ev e = readEv();
      if (e == EV_LONG) { ccStrobe(0x36); return; }
      if (e == EV_CLICK) { b = (b + 1) % NB; redraw = true; break; }
    }
    if (!redraw) {
      char t[64];
      tft.setTextSize(1);
      tft.setTextColor(TFT_CYAN, TFT_BLACK);
      tft.setCursor(6, 32);
      snprintf(t, sizeof(t), "Bant %.2f MHz   en guclu: %d dBm @ %.2f MHz     ", BANDS[b], best, base + bi * STEP);
      tft.print(t);
    }
  }
}

// ---------------- NRF24 kanal tarama ----------------
void modeNrf() {
  header("NRF24 tarama");
  footer("2.4 GHz aktivitesi  |  uzun bas: geri");
  digitalWrite(NRF_CE, LOW);
  nrfWrite(0x00, 0x03);  // PWR_UP + PRX
  nrfWrite(0x01, 0x00);  // auto-ack kapali
  nrfWrite(0x02, 0x00);
  nrfWrite(0x06, 0x0F);  // 2 Mbps, 0 dBm
  delay(5);
  uint8_t c[126];
  int8_t drawn[126];
  for (int i = 0; i < 126; i++) { c[i] = 0; drawn[i] = -1; }
  // Wi-Fi kanal isaretleri (kanal 1,6,11 = NRF 12,37,62)
  tft.setTextSize(1);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  const int wch[] = {1, 6, 11, 13};
  for (int k = 0; k < 4; k++) {
    int x = 34 + (2412 + 5 * (wch[k] - 1) - 2400) * 2;
    tft.drawFastVLine(x, 200, 6, TFT_DARKGREY);
    tft.setCursor(x - 3, 208);
    tft.printf("%d", wch[k]);
  }
  tft.setCursor(4, 208);
  tft.print("Wi-Fi:");
  while (true) {
    for (int ch = 0; ch < 126; ch++) {
      nrfWrite(0x05, ch);
      digitalWrite(NRF_CE, HIGH);
      delayMicroseconds(170);
      digitalWrite(NRF_CE, LOW);
      bool rpd = nrfRead(0x09) & 1;
      if (rpd) c[ch] = min(c[ch] + 4, 15);
      else if (c[ch] > 0) c[ch]--;
      Ev e = readEv();
      if (e == EV_LONG) {
        digitalWrite(NRF_CE, LOW);
        nrfWrite(0x00, 0x08);
        nrfWrite(0x01, 0x3F);
        nrfWrite(0x02, 0x03);
        nrfWrite(0x06, 0x0E);
        nrfWrite(0x05, 0x02);
        return;
      }
    }
    for (int ch = 0; ch < 126; ch++) {
      if (c[ch] != drawn[ch]) {
        int x = 34 + ch * 2;
        tft.fillRect(x, 52, 2, 148, TFT_BLACK);
        int h = c[ch] * 9;
        if (h > 0) tft.fillRect(x, 200 - h, 2, h, c[ch] > 8 ? TFT_RED : (c[ch] > 3 ? TFT_YELLOW : TFT_GREEN));
        drawn[ch] = c[ch];
      }
    }
    // en yogun kanali bul ve anlamini yaz
    int top = 0, busy = 0;
    for (int ch = 0; ch < 126; ch++) {
      if (c[ch] > c[top]) top = ch;
      if (c[ch] >= 4) busy++;
    }
    char l1[56], l2[64];
    if (c[top] < 3) {
      snprintf(l1, sizeof(l1), "Sessiz: belirgin aktivite yok");
      snprintf(l2, sizeof(l2), " ");
    } else {
      int f = 2400 + top;
      snprintf(l1, sizeof(l1), "En yogun: NRF kanal %d = %d MHz", top, f);
      if (busy >= 40) {
        snprintf(l2, sizeof(l2), "Cok genis: Bluetooth/Wi-Fi yogun ya da parazit");
      } else if (abs(f - 2402) <= 1) {
        snprintf(l2, sizeof(l2), "Bluetooth LE yayin kanali (37)");
      } else if (abs(f - 2426) <= 1) {
        snprintf(l2, sizeof(l2), "Bluetooth LE yayin kanali (38)");
      } else if (abs(f - 2480) <= 1) {
        snprintf(l2, sizeof(l2), "Bluetooth LE yayin kanali (39)");
      } else if (f >= 2412 && f <= 2484) {
        int wc = (f >= 2484) ? 14 : (f - 2412 + 2) / 5 + 1;
        snprintf(l2, sizeof(l2), "Wi-Fi kanal %d civari (modem/telefon olabilir)", wc);
      } else {
        snprintf(l2, sizeof(l2), "Wi-Fi kanal 1 kenari ya da bos bolge");
      }
    }
    static char p1[56] = "", p2[64] = "";
    if (strcmp(l1, p1) || strcmp(l2, p2)) {
      strcpy(p1, l1); strcpy(p2, l2);
      tft.fillRect(0, 28, 320, 22, TFT_BLACK);
      tft.setTextSize(1);
      tft.setTextColor(TFT_CYAN, TFT_BLACK);
      tft.setCursor(6, 29);
      tft.print(l1);
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.setCursor(6, 40);
      tft.print(l2);
    }
  }
}

// ---------------- Sub-GHz sinyal analizi (tahmin) ----------------
const int WIN = 30;  // bir analiz penceresi = 30 tarama
static int8_t samp[WIN * NPT];

int ccDbm() {
  uint8_t r = ccStatus(0x34);
  return (r >= 128) ? ((int)r - 256) / 2 - 74 : r / 2 - 74;
}
int cmpI8(const void *a, const void *b) { return (int)(*(const int8_t *)a) - (int)(*(const int8_t *)b); }

const char *bandHint(float f) {
  if (f > 433.0 && f < 434.8) return "433 MHz: kumanda, anahtarlik, hava istasyonu";
  if (f > 314.0 && f < 316.0) return "315 MHz: ithal arac anahtari, garaj kumandasi";
  if (f > 868.0 && f < 869.0) return "868 MHz: alarm, sayac, sensor (Avrupa)";
  if (f > 902.0 && f < 928.0) return "915 MHz: ABD/Asya ISM cihazlari";
  return "";
}

void modeAnaliz() {
  header("Sinyal analizi");
  footer("bas: bant degistir  uzun bas: geri");
  ccReset();
  int b = 1;
  while (true) {
    float base = BANDS[b] - NPT * STEP / 2;
    tft.fillRect(0, 28, 320, 196, TFT_BLACK);
    tft.setTextSize(1);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setCursor(6, 32);
    tft.printf("Bant: %.2f MHz  (kumandaya basili tut)", BANDS[b]);
    bool changed = false;
    for (int w = 0; w < WIN && !changed; w++) {
      for (int i = 0; i < NPT; i++) {
        ccStrobe(0x36);
        ccSetFreq(base + i * STEP);
        ccStrobe(0x33);
        delay(1);
        ccStrobe(0x34);
        delay(2);
        samp[w * NPT + i] = constrain(ccDbm(), -127, 0);
        Ev e = readEv();
        if (e == EV_LONG) { ccStrobe(0x36); return; }
        if (e == EV_CLICK) { b = (b + 1) % NB; changed = true; break; }
      }
      char t[40];
      snprintf(t, sizeof(t), "Analiz ediyor... %d/%d", w + 1, WIN);
      msgLine(46, t, TFT_YELLOW);
    }
    if (changed) continue;

    // taban gurultu = medyan
    static int8_t sorted[WIN * NPT];
    memcpy(sorted, samp, sizeof(samp));
    qsort(sorted, WIN * NPT, 1, cmpI8);
    int floorDb = sorted[WIN * NPT / 2];
    int thr = floorDb + 8;

    int hits[NPT];
    int mx[NPT];
    for (int i = 0; i < NPT; i++) { hits[i] = 0; mx[i] = -127; }
    for (int w = 0; w < WIN; w++)
      for (int i = 0; i < NPT; i++) {
        int v = samp[w * NPT + i];
        if (v > mx[i]) mx[i] = v;
        if (v > thr) hits[i]++;
      }
    int activePts = 0;
    for (int i = 0; i < NPT; i++) if (hits[i] >= WIN / 3) activePts++;
    // en guclu nokta ve etrafindaki parca
    int pk = 0;
    for (int i = 1; i < NPT; i++) if (mx[i] > mx[pk]) pk = i;
    int lo = pk, hi = pk;
    while (lo > 0 && hits[lo - 1] > 0) lo--;
    while (hi < NPT - 1 && hits[hi + 1] > 0) hi++;
    float widthKhz = (hi - lo + 1) * STEP * 1000.0;
    float duty = (float)hits[pk] / WIN;
    float freq = base + pk * STEP;

    const char *guess;
    const char *detail = "";
    uint16_t col = TFT_GREEN;
    if (mx[pk] < thr) {
      guess = "SINYAL YOK";
      detail = "Sadece gurultu var";
    } else if (activePts >= NPT * 6 / 10) {
      guess = "TUM BANT YUKSEK";
      detail = "Genis parazit: adaptor, LED, ekran ya da modul gurultusu";
      col = TFT_YELLOW;
    } else if (widthKhz >= 1000) {
      guess = "GENIS PARAZIT";
      detail = "Dijital cihaz ya da guc kaynagi gurultusu olabilir";
      col = TFT_YELLOW;
    } else if (duty < 0.25) {
      guess = "KISA DARBE";
      detail = "Kumanda, anahtarlik ya da sensor gibi";
      col = TFT_RED;
    } else if (duty < 0.7) {
      guess = "ARALIKLI SINYAL";
      detail = "Hava istasyonu, sensor, kablosuz zil gibi";
      col = TFT_ORANGE;
    } else {
      guess = "SUREKLI SINYAL";
      detail = "Sabit verici ya da parazit tasiyici";
      col = TFT_ORANGE;
    }

    tft.fillRect(0, 28, 320, 196, TFT_BLACK);
    tft.setTextSize(1);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setCursor(6, 32);
    tft.printf("Bant: %.2f MHz", BANDS[b]);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(6, 52);
    tft.printf("Taban gurultu: %d dBm", floorDb);
    tft.setCursor(6, 66);
    tft.printf("En guclu: %d dBm @ %.2f MHz", mx[pk], freq);
    tft.setCursor(6, 80);
    tft.printf("Genislik: ~%.0f kHz   Surekluluk: %%%d", widthKhz, (int)(duty * 100));
    tft.setTextSize(2);
    tft.setTextColor(col, TFT_BLACK);
    tft.setCursor(6, 108);
    tft.print("TAHMIN:");
    tft.setCursor(6, 130);
    tft.print(guess);
    tft.setTextSize(1);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(6, 160);
    tft.print(detail);
    if (mx[pk] >= thr && bandHint(freq)[0]) {
      tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
      tft.setCursor(6, 176);
      tft.print(bandHint(freq));
    }
    Serial.printf("ANALIZ: %s floor=%d peak=%d@%.2f w=%.0fkHz duty=%.2f\n", guess, floorDb, mx[pk], freq, widthKhz, duty);

    // sonucu goster, bas = bu bantta tekrar / uzun bas = geri
    footer("bas: tekrar analiz   uzun bas: geri");
    Ev e;
    do { e = readEv(); delay(1); } while (e != EV_CLICK && e != EV_LONG);
    if (e == EV_LONG) { ccStrobe(0x36); return; }
    footer("bas: bant degistir  uzun bas: geri");
  }
}

// ---------------- Reklam engelle (DNS filtresi) ----------------
// ESP32 evdeki modeme baglanir ve 53. portta DNS sunucusu calistirir.
// Reklam/izleyici alan adlarina 0.0.0.0 dondurur, digerlerini 1.1.1.1'e iletir.
// Trafik ESP32'den gecmez, sadece DNS sorulari: yavaslama olmaz.
// Kullanmak icin cihazda (veya modemde) DNS sunucusu olarak ESP32'nin IP'si girilir.
static const char *const AD_DOMAINS[] = {
  "doubleclick.net", "googleadservices.com", "googlesyndication.com", "google-analytics.com",
  "googletagmanager.com", "googletagservices.com", "adservice.google.com", "pagead2.googlesyndication.com",
  "ads.google.com", "analytics.google.com", "adsense.google.com", "app-measurement.com",
  "taboola.com", "outbrain.com", "criteo.com", "criteo.net", "adnxs.com", "rubiconproject.com",
  "pubmatic.com", "openx.net", "casalemedia.com", "advertising.com", "adsrvr.org",
  "amazon-adsystem.com", "scorecardresearch.com", "quantserve.com", "moatads.com", "adform.net",
  "smartadserver.com", "33across.com", "media.net", "yieldmo.com", "indexww.com", "bidswitch.net",
  "sharethrough.com", "adcolony.com", "applovin.com", "ads.mopub.com", "mopub.com",
  "unityads.unity3d.com", "unity3d.com", "inmobi.com", "vungle.com", "chartboost.com",
  "ironsrc.com", "supersonicads.com", "startapp.com", "flurry.com", "adjust.com", "branch.io",
  "ads.twitter.com", "analytics.twitter.com", "ads-twitter.com", "static.ads-twitter.com",
  "ads.linkedin.com", "ads.pinterest.com", "ads.tiktok.com", "analytics.tiktok.com",
  "business-api.tiktok.com", "ads.yahoo.com", "gemini.yahoo.com", "adtech.yahoo.com",
  "ads.youtube.com", "adclick.g.doubleclick.net", "hotjar.com", "mouseflow.com", "fullstory.com",
  "crazyegg.com", "mixpanel.com", "segment.io", "segment.com", "amplitude.com", "bugsnag.com",
  "newrelic.com", "nr-data.net", "optimizely.com", "adroll.com", "bluekai.com", "demdex.net",
  "krxd.net", "exelator.com", "rlcdn.com", "turn.com", "mathtag.com", "serving-sys.com",
  "adsafeprotected.com", "doubleverify.com", "zedo.com", "popads.net", "popcash.net",
  "propellerads.com", "adsterra.com", "revcontent.com", "mgid.com", "yandexadexchange.net",
  "an.yandex.ru", "mc.yandex.ru", "adfox.ru", "smaato.net", "tapjoy.com", "fyber.com",
  "digitalaudioad.com", "ad.doubleclick.net", "stats.g.doubleclick.net", "ssl.google-analytics.com",
  "connect.facebook.net.edgekey.net", "pixel.facebook.com", "an.facebook.com", "graph.facebook.com.ads",
  "analytics.facebook.com", "ads.facebook.com", "ad.atdmt.com", "bat.bing.com", "clarity.ms",
  "ads.bing.com", "adserver.snapads.com", "sc-static.net", "tr.snapchat.com", "ads.snapchat.com",
  // Kanal D / NOW TV sitelerinde gorulen, hazir listelerde olmayanlar
  "analytics-tracker.demirorenmedya.com", "adtrafficquality.google", "a-mo.net",
  // Video oncesi reklam oynatici yazilimi (NOW TV): engellenirse reklam atlanir
  "imasdk.googleapis.com"
};
static uint32_t adTotal = 0, adBlocked = 0;
static char adLast[48] = "-";

// Liste: alan adlarinin 64 bitlik ozetleri, siralanmis dizi (PSRAM'de), dosyada saklanir
static uint64_t *adHash = nullptr;
static size_t adCount = 0;
static const size_t AD_CAP = 150000;
// Genel liste + iki Turk listesi (Turkish-Ad-Hosts, Turk-AdFilter), hepsi hosts formatinda
static const char *const AD_URLS[] = {
  "https://raw.githubusercontent.com/StevenBlack/hosts/master/hosts",
  "https://raw.githubusercontent.com/symbuzzer/Turkish-Ad-Hosts/main/hosts",
  "https://raw.githubusercontent.com/omerdduran/turk-adfilter/main/hosts.txt"
};

uint64_t fnv64(const char *s, size_t n) {
  uint64_t h = 1469598103934665603ULL;
  for (size_t i = 0; i < n; i++) { h ^= (uint8_t)s[i]; h *= 1099511628211ULL; }
  return h;
}
int cmp64(const void *a, const void *b) {
  uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
  return x < y ? -1 : (x > y ? 1 : 0);
}
bool adIsBlocked(const std::string &d) {
  size_t pos = 0;
  while (true) {
    uint64_t h = fnv64(d.c_str() + pos, d.size() - pos);
    if (adCount && bsearch(&h, adHash, adCount, 8, cmp64)) return true;
    pos = d.find('.', pos);
    if (pos == std::string::npos) return false;
    pos++;
  }
}
void adAdd(const char *s, size_t n) {
  if (adCount < AD_CAP) adHash[adCount++] = fnv64(s, n);
}
void adFinalize() {
  qsort(adHash, adCount, 8, cmp64);
  size_t w = 0;
  for (size_t i = 0; i < adCount; i++)
    if (i == 0 || adHash[i] != adHash[i - 1]) adHash[w++] = adHash[i];
  adCount = w;
}
void adBuiltin() {
  adCount = 0;
  for (size_t i = 0; i < sizeof(AD_DOMAINS) / sizeof(AD_DOMAINS[0]); i++) adAdd(AD_DOMAINS[i], strlen(AD_DOMAINS[i]));
  adFinalize();
}
bool adLoadFile() {
  File f = SPIFFS.open("/ads.bin", "r");
  if (!f) return false;
  uint32_t n = 0;
  if (f.read((uint8_t *)&n, 4) != 4 || n < 1000 || n > AD_CAP || f.size() != (size_t)(4 + n * 8)) { f.close(); return false; }
  f.read((uint8_t *)adHash, n * 8);
  f.close();
  adCount = n;
  return true;
}
void adSaveFile() {
  File f = SPIFFS.open("/ads.bin", "w");
  if (!f) return;
  uint32_t n = adCount;
  f.write((uint8_t *)&n, 4);
  f.write((uint8_t *)adHash, adCount * 8);
  f.close();
}
// Hazir listeyi internetten indirir. Basarisizsa false doner ve eski listeye dokunmaz.
bool adDownload() {
  uint64_t *old = adHash;
  size_t oldCount = adCount;
  uint64_t *tmp = (uint64_t *)ps_malloc(AD_CAP * 8);
  if (!tmp) return false;
  adHash = tmp;
  adCount = 0;
  for (size_t i = 0; i < sizeof(AD_DOMAINS) / sizeof(AD_DOMAINS[0]); i++) adAdd(AD_DOMAINS[i], strlen(AD_DOMAINS[i]));
  bool ok = false;
  bool cancelAll = false;
  for (int ui = 0; ui < 3 && !cancelAll; ui++) {
    WiFiClientSecure cl;
    cl.setInsecure();  // liste herkese acik; bozulsa bile sadece engelleme listesi degisir
    HTTPClient http;
    http.useHTTP10(true);
    http.setTimeout(15000);
    if (http.begin(cl, AD_URLS[ui]) && http.GET() == 200) {
      WiFiClient *st = http.getStreamPtr();
      char line[200];
      size_t ll = 0;
      uint8_t buf[1024];
      uint32_t lastData = millis(), lastShow = 0;
      bool cancel = false;
      while ((http.connected() || st->available()) && !cancel) {
        int av = st->available();
        if (av > 0) {
          int n = st->readBytes(buf, av > 1024 ? 1024 : av);
          lastData = millis();
          for (int i = 0; i < n; i++) {
            char c = buf[i];
            if (c == '\n' || ll >= sizeof(line) - 1) {
              line[ll] = 0;
              const char *d = nullptr;
              if (!strncmp(line, "0.0.0.0 ", 8)) d = line + 8;
              else if (!strncmp(line, "127.0.0.1 ", 10)) d = line + 10;
              if (d) {
                size_t m = 0;
                while (d[m] && d[m] != ' ' && d[m] != '#' && d[m] != '\t') m++;
                if (m > 3 && memchr(d, '.', m) && strncmp(d, "0.0.0.0", m) != 0 && strncmp(d, "localhost", 9) != 0)
                  adAdd(d, m);
              }
              ll = 0;
            } else if (c != '\r') {
              line[ll++] = c;
            }
          }
        } else {
          delay(2);
        }
        if (millis() - lastData > 10000) break;
        if (millis() - lastShow > 800) {
          lastShow = millis();
          char t[48];
          snprintf(t, sizeof(t), "Liste indiriliyor... %u alan adi", (unsigned)adCount);
          msgLine(30, t, TFT_YELLOW);
          if (readEv() == EV_LONG) cancel = true;
        }
      }
      if (cancel) cancelAll = true;
    }
    http.end();
  }
  ok = !cancelAll && adCount > 1000;
  if (ok) {
    adFinalize();
    adSaveFile();
    free(old);
    return true;
  }
  free(tmp);
  adHash = old;
  adCount = oldCount;
  return false;
}

String htmlEsc(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

// Kurulum: telefonla Pentrix-Kurulum agina baglan, 192.168.4.1'de modem secip sifre gir.
bool adSetup(Preferences &p) {
  header("Reklam engelle");
  footer("uzun bas: geri");
  msgLine(30, "Ag taraniyor...", TFT_YELLOW);
  WiFi.mode(WIFI_AP_STA);
  int n = WiFi.scanNetworks();
  String opts;
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;
    opts += "<option value=\"" + htmlEsc(s) + "\">" + htmlEsc(s) + " (" + String(WiFi.RSSI(i)) + " dBm)</option>";
  }
  WiFi.softAP("Pentrix-Kurulum", "pentrix123");
  static DNSServer cdns;  // her adresi 192.168.4.1'e yonlendir: telefon giris sayfasini kendisi acar
  cdns.start(53, "*", WiFi.softAPIP());
  static WebServer web(80);
  static bool saved = false;
  saved = false;
  web.on("/", HTTP_GET, [opts]() {
    String h = "<!doctype html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
               "<title>Pentrix</title></head><body style='font-family:sans-serif;max-width:420px;margin:20px auto;padding:0 12px'>"
               "<h2>Pentrix Reklam Engelleme</h2><p>Evdeki Wi-Fi agini sec ve sifresini gir:</p>"
               "<form method=POST action=/save><p><select name=ssid style='width:100%;padding:8px'>" + opts +
               "</select></p><p><input name=pass type=password placeholder='Wi-Fi sifresi' style='width:100%;padding:8px'></p>"
               "<p><button style='padding:10px 20px'>Kaydet</button></p></form></body></html>";
    web.send(200, "text/html", h);
  });
  web.on("/save", HTTP_POST, [&p]() {
    p.putString("ssid", web.arg("ssid"));
    p.putString("pass", web.arg("pass"));
    p.remove("ip");
    saved = true;
    web.send(200, "text/html; charset=utf-8",
             "<html><head><meta charset=utf-8></head><body style='font-family:sans-serif'><h3>Kaydedildi</h3>"
             "<p>Cihaz modemine baglaniyor, ekrana bak.</p></body></html>");
  });
  // iOS/Android'in kendiliginden sordugu kontrol adresleri: duz "yonlendir" yerine
  // telefonun bekledigi formatta cevap ver ki isletim sistemi "giris sayfasi var" deyip kendisi acsin.
  web.on("/hotspot-detect.html", HTTP_GET, [&web]() {  // iOS/macOS
    web.send(200, "text/html", "<HTML><HEAD><TITLE>Pentrix</TITLE></HEAD><BODY>Giris Gerekli</BODY></HTML>");
  });
  web.on("/library/test/success.html", HTTP_GET, [&web]() { web.send(200, "text/html", "giris"); });
  web.on("/generate_204", HTTP_GET, [&web]() {  // Android
    web.sendHeader("Location", "http://192.168.4.1/"); web.send(302, "text/plain", "");
  });
  web.on("/gen_204", HTTP_GET, [&web]() {
    web.sendHeader("Location", "http://192.168.4.1/"); web.send(302, "text/plain", "");
  });
  web.on("/ncsi.txt", HTTP_GET, [&web]() { web.send(200, "text/plain", "giris"); });  // Windows
  web.on("/connecttest.txt", HTTP_GET, [&web]() { web.send(200, "text/plain", "giris"); });
  web.onNotFound([&web]() { web.sendHeader("Location", "http://192.168.4.1/"); web.send(302, "text/plain", ""); });
  web.begin();
  tft.fillRect(0, 28, 320, 196, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setCursor(6, 32);
  tft.print("KURULUM");
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(6, 52);  tft.print("1) Telefonun MOBIL VERISINI kapat");
  tft.setCursor(6, 66);  tft.print("2) Wi-Fi'dan su aga baglan:");
  tft.setCursor(6, 80);  tft.print("   Pentrix-Kurulum  (sifre: pentrix123)");
  tft.setCursor(6, 100); tft.print("3) Sayfa kendiliginden acilir.");
  tft.setCursor(6, 114); tft.print("   Acilmazsa tarayicida: 192.168.4.1");
  tft.setCursor(6, 134); tft.print("4) Evdeki modemi sec, sifreyi gir, Kaydet");
  while (!saved) {
    cdns.processNextRequest();
    web.handleClient();
    if (readEv() == EV_LONG) { web.stop(); cdns.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_OFF); return false; }
    delay(2);
  }
  delay(500);
  web.stop();
  cdns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  return true;
}

// ---- Cihaz uzerinde kurulum: ag listesi + ekran klavyesi (encoder ile) ----
bool adPickNetwork(String &ssidOut, bool &isOpen) {
  header("Wi-Fi sec");
  footer("cevir: gez   bas: sec   uzun bas: iptal");
  msgLine(30, "Ag taraniyor...", TFT_YELLOW);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  int n = WiFi.scanNetworks();
  static int idx[40];
  int m = 0;
  for (int i = 0; i < n && m < 40; i++) {
    if (WiFi.SSID(i).length() == 0) continue;
    bool dup = false;
    for (int j = 0; j < m; j++) if (WiFi.SSID(idx[j]) == WiFi.SSID(i)) { dup = true; break; }
    if (!dup) idx[m++] = i;
  }
  if (m == 0) { msgLine(30, "Ag bulunamadi", TFT_RED); delay(2000); return false; }
  int sel = 0, top = 0;
  auto draw = [&]() {
    tft.fillRect(0, 28, 320, 196, TFT_BLACK);
    tft.setTextSize(2);
    for (int r = 0; r < 7; r++) {
      int i = top + r;
      if (i >= m) break;
      int y = 30 + r * 27;
      bool s = (i == sel);
      uint16_t bg = s ? TFT_BLUE : TFT_BLACK;
      tft.fillRect(4, y, 312, 25, bg);
      tft.setTextColor(TFT_WHITE, bg);
      tft.setCursor(8, y + 5);
      char b[40];
      snprintf(b, sizeof(b), "%-13.13s %4d %c", WiFi.SSID(idx[i]).c_str(), WiFi.RSSI(idx[i]),
               WiFi.encryptionType(idx[i]) == WIFI_AUTH_OPEN ? ' ' : '*');
      tft.print(b);
    }
  };
  draw();
  while (true) {
    Ev e = readEv();
    if (e == EV_LONG) { WiFi.scanDelete(); return false; }
    if (e == EV_CW && sel < m - 1) { sel++; if (sel >= top + 7) top = sel - 6; draw(); }
    if (e == EV_CCW && sel > 0) { sel--; if (sel < top) top = sel; draw(); }
    if (e == EV_CLICK) {
      ssidOut = WiFi.SSID(idx[sel]);
      isOpen = (WiFi.encryptionType(idx[sel]) == WIFI_AUTH_OPEN);
      WiFi.scanDelete();
      return true;
    }
    delay(1);
  }
}

bool adPassword(const String &ssid, String &pw) {
  static const char CH[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%^&*()-_=+[]{};:,.<>?/~`'\"\\|";
  const int L = sizeof(CH) - 1;
  const int N = L + 2;  // + SIL + TAMAM
  int sel = 0;
  pw = "";
  auto lab = [&](int i, char *b) {
    if (i < L) { b[0] = CH[i]; b[1] = 0; }
    else if (i == L) strcpy(b, "SIL");
    else strcpy(b, "OK");
  };
  auto draw = [&]() {
    header("Wi-Fi sifresi");
    footer("cevir: harf   bas: ekle   uzun bas: iptal");
    tft.setTextSize(1);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setCursor(6, 30);
    tft.printf("Ag: %s", ssid.c_str());
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(6, 48);
    String shown = pw.length() > 24 ? ".." + pw.substring(pw.length() - 22) : pw;
    tft.print(shown);
    tft.print("_");
    char a[8], b[8], c[8];
    lab((sel + N - 1) % N, a);
    lab(sel, b);
    lab((sel + 1) % N, c);
    tft.setTextSize(3);
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setCursor(40, 130);
    tft.print(a);
    tft.setCursor(260, 130);
    tft.print(c);
    tft.drawRect(120, 105, 80, 85, TFT_BLUE);
    tft.setTextSize(strlen(b) > 1 ? 3 : 6);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    int w = strlen(b) * (strlen(b) > 1 ? 18 : 36);
    tft.setCursor(160 - w / 2, strlen(b) > 1 ? 133 : 120);
    tft.print(b);
  };
  draw();
  uint32_t lastMove = 0;
  while (true) {
    Ev e = readEv();
    if (e == EV_LONG) return false;
    if (e == EV_CW || e == EV_CCW) {
      int step = (millis() - lastMove < 80) ? 5 : 1;  // hizli cevirince 5'er atla
      lastMove = millis();
      sel = (e == EV_CW) ? (sel + step) % N : (sel + N - step % N) % N;
      draw();
    }
    if (e == EV_CLICK) {
      if (sel < L) { if (pw.length() < 63) pw += CH[sel]; }
      else if (sel == L) { if (pw.length()) pw.remove(pw.length() - 1); }
      else {
        if (pw.length() >= 8) return true;
        msgLine(30, "Sifre en az 8 karakter", TFT_RED);
        delay(1200);
      }
      draw();
    }
    delay(1);
  }
}

bool adSetupLocal(Preferences &p) {
  String ssid, pw;
  bool open = false;
  if (!adPickNetwork(ssid, open)) { WiFi.mode(WIFI_OFF); return false; }
  if (!open && !adPassword(ssid, pw)) { WiFi.mode(WIFI_OFF); return false; }
  p.putString("ssid", ssid);
  p.putString("pass", pw);
  p.remove("ip"); p.remove("gw"); p.remove("mask");
  WiFi.mode(WIFI_OFF);
  return true;
}

// ---- WPS: modemdeki WPS tusuna basinca ESP sifreyi kendisi alir ----
static volatile int wpsState = 0;  // 0 bekliyor, 1 basarili, 2 basarisiz/zaman asimi
void wpsEvent(WiFiEvent_t ev, arduino_event_info_t info) {
  switch (ev) {
    case ARDUINO_EVENT_WPS_ER_SUCCESS: wpsState = 1; break;
    case ARDUINO_EVENT_WPS_ER_FAILED:
    case ARDUINO_EVENT_WPS_ER_TIMEOUT: wpsState = 2; break;
    default: break;
  }
}
// 1: kaydedildi, 0: iptal, 2: telefonla kurulum
int adSetupWps(Preferences &p) {
  header("WPS ile baglan");
  footer("bas: telefonla kur   uzun bas: iptal");
  tft.setTextSize(1);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(6, 36);  tft.print("1) Modemin ustundeki/yanindaki");
  tft.setCursor(6, 50);  tft.print("   WPS tusuna bas (2 sn basili tut)");
  tft.setCursor(6, 70);  tft.print("2) ESP sifreyi kendisi alacak,");
  tft.setCursor(6, 84);  tft.print("   sifre yazmana gerek yok.");
  tft.setCursor(6, 104); tft.print("Sure: 2 dakika");
  wpsState = 0;
  WiFi.mode(WIFI_MODE_NULL);
  WiFi.onEvent(wpsEvent);
  WiFi.mode(WIFI_STA);
  esp_wps_config_t cfg = WPS_CONFIG_INIT_DEFAULT(WPS_TYPE_PBC);
  strcpy(cfg.factory_info.manufacturer, "ESPRESSIF");
  strcpy(cfg.factory_info.model_number, "ESP32");
  strcpy(cfg.factory_info.model_name, "ESPRESSIF IOT");
  strcpy(cfg.factory_info.device_name, "ESP DEVICE");
  if (esp_wifi_wps_enable(&cfg) != ESP_OK || esp_wifi_wps_start(0) != ESP_OK) {
    msgLine(130, "WPS baslatilamadi", TFT_RED);
    delay(2000);
    WiFi.mode(WIFI_OFF);
    return 2;
  }
  uint32_t t0 = millis(), lastShow = 0;
  while (wpsState == 0) {
    Ev e = readEv();
    if (e == EV_LONG) { esp_wifi_wps_disable(); WiFi.mode(WIFI_OFF); return 0; }
    if (e == EV_CLICK) { esp_wifi_wps_disable(); WiFi.mode(WIFI_OFF); return 2; }
    if (millis() - lastShow > 1000) {
      lastShow = millis();
      char b[40];
      snprintf(b, sizeof(b), "Bekleniyor... %d sn", (int)(130 - (millis() - t0) / 1000));
      msgLine(130, b, TFT_YELLOW);
    }
    if (millis() - t0 > 130000) wpsState = 2;
    delay(5);
  }
  esp_wifi_wps_disable();
  if (wpsState != 1) {
    msgLine(130, "WPS basarisiz (modemde WPS kapali olabilir)", TFT_RED);
    delay(2500);
    WiFi.mode(WIFI_OFF);
    return 2;
  }
  msgLine(130, "Baglaniyor...", TFT_YELLOW);
  delay(10);
  WiFi.begin();
  uint32_t t1 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t1 < 15000) delay(50);
  if (WiFi.status() != WL_CONNECTED) {
    msgLine(130, "Baglanamadi", TFT_RED);
    delay(2000);
    WiFi.mode(WIFI_OFF);
    return 2;
  }
  p.putString("ssid", WiFi.SSID());
  p.putString("pass", WiFi.psk());
  p.remove("ip"); p.remove("gw"); p.remove("mask");
  Serial.printf("WPS basarili: %s\n", WiFi.SSID().c_str());
  msgLine(130, "Kaydedildi!", TFT_GREEN);
  delay(1000);
  WiFi.mode(WIFI_OFF);
  return 1;
}

// 0: geri, 1: Wi-Fi bilgisini sifirla
int adRun(Preferences &p, const String &ssid, const String &pass) {
  header("Reklam engelle");
  footer("sag: listeyi guncelle  sol: Wi-Fi sifirla  uzun bas: geri");
  msgLine(30, "Modeme baglaniyor...", TFT_YELLOW);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  uint32_t sip = p.getUInt("ip", 0);
  if (sip) {
    WiFi.config(IPAddress(sip), IPAddress(p.getUInt("gw", 0)), IPAddress(p.getUInt("mask", 0)), IPAddress(1, 1, 1, 1));
  }
  WiFi.begin(ssid.c_str(), pass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
    Ev e = readEv();
    if (e == EV_LONG) { WiFi.mode(WIFI_OFF); return 0; }
    delay(5);
  }
  if (WiFi.status() != WL_CONNECTED) {
    if (sip) { p.remove("ip"); }  // sabit IP ise ve baglanamadiysa bir dahaki sefere DHCP dene
    msgLine(30, "Baglanamadi (sifre yanlis olabilir)", TFT_RED);
    while (true) {
      Ev e = readEv();
      if (e == EV_LONG) { WiFi.mode(WIFI_OFF); return 0; }
      if (e == EV_CLICK) { WiFi.mode(WIFI_OFF); return 1; }
      delay(2);
    }
  }
  if (!sip) {  // IP'yi sabitle: bir sonraki sefer ayni adres
    p.putUInt("ip", (uint32_t)WiFi.localIP());
    p.putUInt("gw", (uint32_t)WiFi.gatewayIP());
    p.putUInt("mask", (uint32_t)WiFi.subnetMask());
  }
  // engelleme listesi: dosyadan yukle, yoksa internetten indir
  SPIFFS.begin(true);
  if (!adHash) adHash = (uint64_t *)ps_malloc(AD_CAP * 8);
  if (!adHash) { msgLine(30, "Bellek yetersiz", TFT_RED); delay(2000); WiFi.mode(WIFI_OFF); return 0; }
  if (!adLoadFile()) {
    adBuiltin();
    msgLine(30, "Liste indiriliyor...", TFT_YELLOW);
    adDownload();
  }
  adTotal = adBlocked = 0;
  strcpy(adLast, "-");

  static WiFiUDP dnsIn, dnsUp;
  dnsIn.begin(53);
  dnsUp.begin(5300);
  IPAddress upstream(1, 1, 1, 1);

  tft.fillRect(0, 28, 320, 196, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setCursor(6, 32);
  tft.printf("Modem: %s", ssid.c_str());
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(6, 48);
  tft.print("Cihazinin DNS ayarina su adresi gir:");
  tft.setTextSize(3);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.setCursor(6, 66);
  tft.print(WiFi.localIP().toString());
  Serial.printf("REKLAM ENGEL: DNS = %s\n", WiFi.localIP().toString().c_str());

  uint32_t lastDraw = 0;
  static uint8_t pkt[1024];
  while (true) {
    Ev e = readEv();
    if (e == EV_LONG) { dnsIn.stop(); dnsUp.stop(); WiFi.mode(WIFI_OFF); return 0; }
    if (e == EV_CCW) { dnsIn.stop(); dnsUp.stop(); WiFi.mode(WIFI_OFF); return 1; }
    if (e == EV_CW) {
      adDownload();
      tft.fillRect(0, 28, 320, 16, TFT_BLACK);
      tft.setTextSize(1);
      tft.setTextColor(TFT_CYAN, TFT_BLACK);
      tft.setCursor(6, 32);
      tft.printf("Modem: %s", ssid.c_str());
    }
    int sz = dnsIn.parsePacket();
    if (sz > 12 && sz <= 1000) {
      dnsIn.read(pkt, sz);
      IPAddress cip = dnsIn.remoteIP();
      uint16_t cport = dnsIn.remotePort();
      // soru adini coz
      std::string name;
      int off = 12;
      bool ok = true;
      while (off < sz && pkt[off] != 0) {
        int l = pkt[off];
        if (l > 63 || off + 1 + l >= sz) { ok = false; break; }
        if (!name.empty()) name += '.';
        for (int i = 0; i < l; i++) name += (char)tolower(pkt[off + 1 + i]);
        off += l + 1;
      }
      int qend = off + 1 + 4;  // sifir bayti + tip + sinif
      uint16_t qtype = (off + 2 < sz) ? ((pkt[off + 1] << 8) | pkt[off + 2]) : 0;
      if (ok && qend <= sz && (pkt[2] & 0x80) == 0) {
        adTotal++;
        if (adIsBlocked(name)) {
          adBlocked++;
          snprintf(adLast, sizeof(adLast), "%.46s", name.c_str());
          pkt[2] = 0x81; pkt[3] = 0x80;       // cevap, hata yok
          pkt[8] = pkt[9] = pkt[10] = pkt[11] = 0;
          int outLen = qend;
          if (qtype == 1) {                    // A kaydi: 0.0.0.0
            pkt[6] = 0; pkt[7] = 1;
            const uint8_t ans[] = {0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4, 0, 0, 0, 0};
            memcpy(pkt + outLen, ans, sizeof(ans));
            outLen += sizeof(ans);
          } else {                             // AAAA/HTTPS vb.: bos cevap
            pkt[6] = 0; pkt[7] = 0;
          }
          dnsIn.beginPacket(cip, cport);
          dnsIn.write(pkt, outLen);
          dnsIn.endPacket();
        } else {
          uint8_t id0 = pkt[0], id1 = pkt[1];
          dnsUp.beginPacket(upstream, 53);
          dnsUp.write(pkt, sz);
          dnsUp.endPacket();
          uint32_t ts = millis();
          while (millis() - ts < 400) {
            int rs = dnsUp.parsePacket();
            if (rs > 0 && rs <= 1000) {
              dnsUp.read(pkt, rs);
              if (pkt[0] == id0 && pkt[1] == id1) {
                dnsIn.beginPacket(cip, cport);
                dnsIn.write(pkt, rs);
                dnsIn.endPacket();
                break;
              }
            }
            delay(1);
          }
        }
      }
    }
    if (millis() - lastDraw > 500) {
      lastDraw = millis();
      char b[64];
      tft.setTextSize(2);
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.setCursor(6, 110);
      int pct = adTotal ? (int)(100UL * adBlocked / adTotal) : 0;
      snprintf(b, sizeof(b), "Sorgu: %lu    ", (unsigned long)adTotal);
      tft.print(b);
      tft.setTextColor(TFT_RED, TFT_BLACK);
      tft.setCursor(6, 134);
      snprintf(b, sizeof(b), "Engel: %lu (%%%d)   ", (unsigned long)adBlocked, pct);
      tft.print(b);
      tft.setTextSize(1);
      tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
      tft.setCursor(6, 166);
      tft.print("Son engellenen:");
      tft.setTextColor(TFT_YELLOW, TFT_BLACK);
      tft.fillRect(0, 178, 320, 12, TFT_BLACK);
      tft.setCursor(6, 180);
      tft.print(adLast);
      tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
      tft.setCursor(6, 200);
      snprintf(b, sizeof(b), "Liste: %u alan adi   ", (unsigned)adCount);
      tft.print(b);
    }
  }
}

void modeAdblock() {
  Preferences p;
  p.begin("pentrix", false);
  while (true) {
    String ssid = p.getString("ssid", ""), pass = p.getString("pass", "");
    if (ssid.length() == 0) {
      int w = adSetupWps(p);
      if (w == 0) { p.end(); return; }
      if (w == 2 && !adSetup(p)) { p.end(); return; }
      continue;
    }
    int r = adRun(p, ssid, pass);
    if (r == 0) { p.end(); return; }
    p.remove("ssid"); p.remove("pass"); p.remove("ip"); p.remove("gw"); p.remove("mask");
  }
}

// ---------------- Menu ----------------
const char *items[] = {"Wi-Fi tarama", "Bluetooth tara", "NFC oku", "Sub-GHz RSSI", "Sinyal analizi", "NRF24 tarama", "Reklam engelle", "Modul testi"};
const int NITEMS = 8;
const int VISIBLE = 7;

void drawMenu(int sel) {
  static int top = 0;
  if (sel < top) top = sel;
  if (sel >= top + VISIBLE) top = sel - VISIBLE + 1;
  tft.setTextSize(2);
  for (int r = 0; r < VISIBLE; r++) {
    int i = top + r;
    int y = 28 + r * 28;
    bool s = (i == sel);
    uint16_t bg = s ? TFT_BLUE : TFT_BLACK;
    tft.fillRect(8, y, 304, 25, bg);
    tft.setTextColor(TFT_WHITE, bg);
    tft.setCursor(18, y + 5);
    tft.print(items[i]);
  }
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
}

void loop() {
  int sel = 0;
  header("PENTRIX");
  footer("cevir: sec   bas: gir   uzun bas: geri");
  drawMenu(sel);
  while (true) {
    Ev e = readEv();
    if (e == EV_CW && sel < NITEMS - 1) { sel++; drawMenu(sel); }
    if (e == EV_CCW && sel > 0) { sel--; drawMenu(sel); }
    if (e == EV_CLICK) {
      switch (sel) {
        case 0: modeWifi(); break;
        case 1: modeBle(); break;
        case 2: modeNfc(); break;
        case 3: modeSub(); break;
        case 4: modeAnaliz(); break;
        case 5: modeNrf(); break;
        case 6: modeAdblock(); break;
        case 7: modeTest(); break;
      }
      break;  // menuyu bastan ciz
    }
    delay(1);
  }
}
