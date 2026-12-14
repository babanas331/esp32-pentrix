void rd(const char*n,int p){
  pinMode(p,INPUT_PULLUP); delay(5); int u=digitalRead(p);
  pinMode(p,INPUT_PULLDOWN); delay(5); int d=digitalRead(p);
  Serial.printf("%s pin%d pullup=%d pulldown=%d\n",n,p,u,d);
}
void setup(){Serial.begin(115200);delay(500);}
void loop(){
  rd("MISO",40); rd("MOSI",39); rd("SCK",38); rd("CSN",41); rd("CE",4);
  Serial.println("---");
  delay(2000);
}
