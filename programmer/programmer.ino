// LED Pro Micro as an ISP flasher for the input Pro Micro. Driven by flash.ps1.
// 10->RST, 16->16, 14->14, 15->15, VCC->VCC, GND->GND
const int RST_PIN = 10, MOSI_PIN = 16, MISO_PIN = 14, SCK_PIN = 15;

byte xfer(byte out) {
  byte in = 0;
  for (int i = 7; i >= 0; i--) {
    digitalWrite(MOSI_PIN, (out >> i) & 1);
    delayMicroseconds(5);
    digitalWrite(SCK_PIN, HIGH);
    delayMicroseconds(5);
    in = (in << 1) | digitalRead(MISO_PIN);
    digitalWrite(SCK_PIN, LOW);
  }
  return in;
}

byte send4(byte a, byte b, byte c, byte d) {
  xfer(a); xfer(b); xfer(c);
  return xfer(d);
}

bool enter() {
  pinMode(RST_PIN, OUTPUT); pinMode(MOSI_PIN, OUTPUT);
  pinMode(SCK_PIN, OUTPUT); pinMode(MISO_PIN, INPUT);
  digitalWrite(SCK_PIN, LOW);
  digitalWrite(RST_PIN, HIGH); delay(5);
  digitalWrite(RST_PIN, LOW); delay(25);
  xfer(0xAC); xfer(0x53);
  byte echo = xfer(0);
  xfer(0);
  return echo == 0x53;
}

void release() {
  pinMode(RST_PIN, INPUT); pinMode(MOSI_PIN, INPUT); pinMode(SCK_PIN, INPUT);
}

byte nib(char c) { return c <= '9' ? c - '0' : (c & 0xDF) - 'A' + 10; }
byte hexAt(const String &s, int i) { return (nib(s[i]) << 4) | nib(s[i + 1]); }

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(2000);
}

void loop() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s == "E") {
    if (!enter() || send4(0x30, 0, 0, 0) != 0x1E || send4(0x30, 0, 1, 0) != 0x95 || send4(0x30, 0, 2, 0) != 0x87) {
      release();
      Serial.println("ERR no ATmega32U4 found");
      return;
    }
    send4(0xAC, 0x80, 0, 0);  // chip erase
    delay(20);
    release();
    Serial.println(enter() ? "OK" : "ERR after erase");
  } else if (s.length() == 261 && s[0] == 'P') {
    unsigned int word0 = ((hexAt(s, 1) << 8) | hexAt(s, 3)) >> 1;
    for (byte i = 0; i < 64; i++) {
      send4(0x40, 0, i, hexAt(s, 5 + i * 4));
      send4(0x48, 0, i, hexAt(s, 7 + i * 4));
    }
    send4(0x4C, word0 >> 8, word0 & 0xFF, 0);
    delay(10);
    for (byte i = 0; i < 64; i++) {
      unsigned int w = word0 + i;
      if (send4(0x20, w >> 8, w & 0xFF, 0) != hexAt(s, 5 + i * 4) ||
          send4(0x28, w >> 8, w & 0xFF, 0) != hexAt(s, 7 + i * 4)) {
        Serial.println("ERR verify");
        return;
      }
    }
    Serial.println("OK");
  } else if (s == "X") {
    release();
    Serial.println("OK");
  } else {
    Serial.println("ERR bad command");
  }
}