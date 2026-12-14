#define CSN 41
#define MISO_P 40
#define CE 4
void setup(){Serial.begin(115200);delay(500);pinMode(CE,OUTPUT);digitalWrite(CE,LOW);pinMode(CSN,OUTPUT);pinMode(MISO_P,INPUT_PULLUP);}
void loop(){
  digitalWrite(CSN,HIGH); delay(20); int hi=digitalRead(MISO_P);
  digitalWrite(CSN,LOW);  delay(20); int lo=digitalRead(MISO_P);
  digitalWrite(CSN,HIGH);
  Serial.printf("CSN yuksek iken MISO=%d | CSN dusuk iken MISO=%d\n",hi,lo);
  delay(1500);
}
