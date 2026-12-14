#include <SPI.h>
#include <SD.h>

#define SD_SCK 1
#define SD_MOSI 2
#define SD_MISO 5
#define SD_CS 42

SPIClass sdSPI(HSPI);

void testSd() {
  if (!SD.begin(SD_CS, sdSPI, 4000000)) {
    Serial.println("SD: YOK (kart okunamadi / takili degil / kablo)");
    return;
  }
  uint8_t t = SD.cardType();
  const char *ts = t == CARD_MMC ? "MMC" : t == CARD_SD ? "SD" : t == CARD_SDHC ? "SDHC" : "bilinmiyor";
  Serial.printf("SD: VAR  tur=%s  boyut=%llu MB\n", ts, SD.cardSize() / (1024 * 1024));
  File f = SD.open("/pentrix_test.txt", FILE_WRITE);
  if (!f) { Serial.println("SD: yazma BASARISIZ"); SD.end(); return; }
  f.print("pentrix sd testi 12345");
  f.close();
  f = SD.open("/pentrix_test.txt");
  String r = f ? f.readString() : "";
  if (f) f.close();
  Serial.printf("SD: okuma %s (\"%s\")\n", r == "pentrix sd testi 12345" ? "BASARILI" : "HATALI", r.c_str());
  SD.remove("/pentrix_test.txt");
  File root = SD.open("/");
  int n = 0;
  for (File e = root.openNextFile(); e && n < 8; e = root.openNextFile(), n++)
    Serial.printf("  dosya: %s\n", e.name());
  SD.end();
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
}

void loop() {
  testSd();
  Serial.println("---");
  delay(3000);
}
