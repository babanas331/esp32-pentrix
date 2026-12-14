// SD pinlerini dogrudan kontrol: kablo/pin sorununu ayiklamak icin
#define SD_SCK 1
#define SD_MOSI 2
#define SD_MISO 5
#define SD_CS 42

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(SD_CS, OUTPUT);
  pinMode(SD_SCK, OUTPUT);
  pinMode(SD_MOSI, OUTPUT);
  pinMode(SD_MISO, INPUT_PULLUP);
  digitalWrite(SD_CS, HIGH);
  digitalWrite(SD_SCK, LOW);
}

void loop() {
  // CS yuksekken MISO'nun pull-up ile HIGH okunmasi beklenir (kart varsa ve dogru bagliysa)
  digitalWrite(SD_CS, HIGH);
  delay(5);
  int misoIdle = digitalRead(SD_MISO);

  // 10 saat darbesi gonder, her birinde MISO oku (CS dusuk, komut yok ama bir seyler degisebilir)
  digitalWrite(SD_CS, LOW);
  delayMicroseconds(10);
  int bits = 0;
  for (int i = 0; i < 10; i++) {
    digitalWrite(SD_SCK, HIGH);
    delayMicroseconds(5);
    bits = (bits << 1) | digitalRead(SD_MISO);
    digitalWrite(SD_SCK, LOW);
    delayMicroseconds(5);
  }
  digitalWrite(SD_CS, HIGH);

  Serial.printf("MISO(CS yuksek, pull-up ile): %d  (1 beklenir, modul yoksa/MISO kopuksa da 1 olur)\n", misoIdle);
  Serial.printf("MISO ornekleri (CS dusuk, 10 darbe): %03x\n", bits);
  Serial.println("---");
  delay(2000);
}
