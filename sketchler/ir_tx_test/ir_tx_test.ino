#define IR_TX 47
void setup() {
  Serial.begin(115200);
  pinMode(IR_TX, OUTPUT);
}
void loop() {
  digitalWrite(IR_TX, HIGH);
  Serial.println("IR LED ACIK");
  delay(700);
  digitalWrite(IR_TX, LOW);
  Serial.println("IR LED KAPALI");
  delay(700);
}
