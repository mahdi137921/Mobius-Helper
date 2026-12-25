#include <FastLED.h>

// Input Pro Micro: stream raw values on Serial1, 57600 baud.
// Line: R, A0 mux x16, A2 mux x4, A1 mux x16, pin 6 mux x10
#include <avr/wdt.h>
const byte SEL[4] = {2, 3, 4, 5};

// Keep this in every sketch: it lets flash_serial.ps1 restart the board.
void checkBoot() {
  static byte n = 0;
  while (Serial1.available()) {
    char c = Serial1.read();
    n = (c == "BOOT!"[n]) ? n + 1 : (c == 'B');
    if (n == 5) { wdt_enable(WDTO_15MS); for (;;) {} }
  }
}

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
  pinMode(0, INPUT_PULLUP);
  Serial1.begin(57600);
}

void loop() {
  checkBoot();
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