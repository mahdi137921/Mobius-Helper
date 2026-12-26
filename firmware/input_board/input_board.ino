// Pro Micro #1: scan all controls, send binary frames to Pro Micro #2.
// Board: "Looper Input (serial adapter)". 57600 baud (also used by BOOT!).
// Frame: A5 5A, 36 x uint16 (little endian), uint16 push bits, checksum.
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

uint16_t readAnalog(byte pin) {
  analogRead(pin);  // let the ADC settle
  return analogRead(pin);
}

void setup() {
  for (byte i = 0; i < 4; i++) pinMode(SEL[i], OUTPUT);
  pinMode(6, INPUT);
  pinMode(0, INPUT_PULLUP);
  Serial1.begin(57600);
}

void loop() {
  checkBoot();
  uint16_t v[37];  // 0-15 A0, 16-19 A2, 20-35 A1, 36 push bits
  v[36] = 0;
  for (byte ch = 0; ch < 16; ch++) {
    for (byte i = 0; i < 4; i++) digitalWrite(SEL[i], (ch >> i) & 1);
    delayMicroseconds(10);
    v[ch] = readAnalog(A0);
    if (ch < 4) v[16 + ch] = readAnalog(A2);
    v[20 + ch] = readAnalog(A1);
    if (ch < 10 && digitalRead(6) == LOW) v[36] |= 1 << ch;
  }
  const byte *data = (const byte *)v;
  byte sum = 0;
  for (byte i = 0; i < sizeof(v); i++) sum += data[i];
  Serial1.write(0xA5);
  Serial1.write(0x5A);
  Serial1.write(data, sizeof(v));
  Serial1.write(sum);
  Serial1.flush();
  delay(5);  // quiet gap: the other board updates its LEDs here
}