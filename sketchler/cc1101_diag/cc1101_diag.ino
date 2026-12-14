#define NRF_CSN  5
#define CC_SCK   6
#define CC_MOSI  7
#define CC_MISO  8
#define CC_CSN   9
#define CC_GDO0  18

void setup() {
  Serial.begin(115200);
  pinMode(NRF_CSN, OUTPUT);
  digitalWrite(NRF_CSN, HIGH);
  pinMode(CC_CSN, OUTPUT);
  digitalWrite(CC_CSN, HIGH);
  pinMode(CC_SCK, OUTPUT);
  digitalWrite(CC_SCK, LOW);
  pinMode(CC_MOSI, OUTPUT);
  digitalWrite(CC_MOSI, LOW);
  pinMode(CC_GDO0, INPUT_PULLDOWN);
  delay(300);
}

void loop() {
  // MISO idle level with pull-up (should be 1 if nothing pulls it low)
  pinMode(CC_MISO, INPUT_PULLUP);
  delay(5);
  int misoPullUp = digitalRead(CC_MISO);
  pinMode(CC_MISO, INPUT_PULLDOWN);
  delay(5);
  int misoPullDown = digitalRead(CC_MISO);

  // GDO0 toggling = CC1101 powered and running
  int edges = 0;
  int last = digitalRead(CC_GDO0);
  uint32_t t = micros();
  while (micros() - t < 20000) {
    int v = digitalRead(CC_GDO0);
    if (v != last) { edges++; last = v; }
  }

  // With CSN low the CC1101 drives MISO low once ready (should read 0 even with pull-up)
  pinMode(CC_MISO, INPUT_PULLUP);
  digitalWrite(CC_CSN, LOW);
  delay(5);
  int misoCsnLow = digitalRead(CC_MISO);
  digitalWrite(CC_CSN, HIGH);

  Serial.printf("MISO pullup=%d pulldown=%d | MISO with CSN low=%d | GDO0 edges(20ms)=%d\n",
                misoPullUp, misoPullDown, misoCsnLow, edges);
  delay(1000);
}
