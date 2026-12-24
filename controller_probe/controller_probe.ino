// Input Pro Micro: stream raw values on TX (Serial1), 57600 baud.
// Line: R, A0 mux x16, A2 mux x4, A1 mux x16, pin 6 mux x10
const byte SEL[4] = {2, 3, 4, 5};

void pick(byte ch) {
  for (byte i = 0; i < 4; i++) digitalWrite(SEL[i], (ch >> i) & 1);
  delayMicroseconds(10);
}

void analogBank(byte pin, byte count) {
  for (byte ch = 0; ch < count; ch++) {
    pick(ch);
    analogRead(pin);  // let the ADC settle
    Serial1.print(',');
    Serial1.print(analogRead(pin));
  }
}

void setup() {
  for (byte i = 0; i < 4; i++) pinMode(SEL[i], OUTPUT);
  pinMode(6, INPUT);
  Serial1.begin(57600);
}

void loop() {
  Serial1.print('R');
  analogBank(A0, 16);
  analogBank(A2, 4);
  analogBank(A1, 16);
  for (byte ch = 0; ch < 10; ch++) {
    pick(ch);
    Serial1.print(',');
    Serial1.print(digitalRead(6));
  }
  Serial1.println();
  delay(15);
}