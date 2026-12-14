void setup(){
  Serial.begin(115200);
  pinMode(15,INPUT_PULLUP); pinMode(16,INPUT_PULLUP); pinMode(17,INPUT_PULLUP);
  Serial.println("ENCODER DIAG: cevir ve bas");
}
int pc=-1,pd=-1,ps=-1; uint32_t n=0;
void loop(){
  int c=digitalRead(15), d=digitalRead(16), s=digitalRead(17);
  if(c!=pc||d!=pd||s!=ps){ n++; Serial.printf("#%lu CLK=%d DT=%d SW=%d\n",(unsigned long)n,c,d,s); pc=c;pd=d;ps=s; }
  delay(1);
}
