// Pro Micro #2: USB MIDI device, gestures and LEDs.
// Board: "Arduino Leonardo". Libraries: FastLED, MIDIUSB.
// Input data arrives over USB serial from bridge/looper_bridge.ps1. LED data on pin 6.
#include <FastLED.h>
#include <MIDIUSB.h>
#include <EEPROM.h>
#include "config.h"

const byte NUM_LEDS = 42, DATA_PIN = 6;
CRGB leds[NUM_LEDS];

int raw[36];
uint16_t pushBits;

uint16_t holdMs = DEFAULT_HOLD_MS;
byte pressPct = DEFAULT_PRESS_PCT, releasePct = DEFAULT_RELEASE_PCT;

const byte M_EMPTY = 0, M_REC = 1, M_DUB = 2, M_MUTE = 3;
byte mode[8], pos[8];
uint32_t recStart[8];
bool fxSend[8];
byte fxChan[2];
bool fxConfig[2];

const byte D_NONE = 0, D_UP = 1, D_DOWN = 2, D_LEFT = 3, D_RIGHT = 4, D_PUSH = 5;
byte dir[10];
bool held[10];
uint32_t since[10];

// Flash groups: 0-7 track rings, 8 mic, 9 track effects
CRGB flashColor[10];
uint32_t flashAt[10];
byte flashCount[10];

uint32_t beatAt, lastTick;
uint16_t beatMs = 600;
byte ticks;

uint16_t offAt[64];
byte potValue[16];
int potLast[16];

// ---------- MIDI out ----------
void sendCC(byte n, byte v) { MidiUSB.sendMIDI({0x0B, 0xB1, n, v}); }  // channel 2

void tapNote(byte n) {  // channel 1, note off 50 ms later
  MidiUSB.sendMIDI({0x09, 0x90, n, 127});
  offAt[n] = (uint16_t)(millis() + 50) | 1;
}

void releaseNotes() {
  for (byte n = 0; n < 64; n++) {
    if (offAt[n] && (int16_t)((uint16_t)millis() - offAt[n]) >= 0) {
      MidiUSB.sendMIDI({0x08, 0x80, n, 0});
      offAt[n] = 0;
    }
  }
}

// ---------- MIDI in ----------
void saveSettings() {
  EEPROM.update(0, 0x4C);
  EEPROM.update(1, holdMs / 20);
  EEPROM.update(2, pressPct);
  EEPROM.update(3, releasePct);
}

void loadSettings() {
  if (EEPROM.read(0) != 0x4C) return;
  holdMs = EEPROM.read(1) * 20;
  pressPct = EEPROM.read(2);
  releasePct = EEPROM.read(3);
}

void readMidi() {
  for (;;) {
    midiEventPacket_t p = MidiUSB.read();
    if (!p.header) return;
    uint32_t now = millis();
    if (p.byte1 == 0xFA) ticks = 0;
    else if (p.byte1 == 0xF8) {
      if (now - lastTick < 5) continue;  // duplicate tick
      if (now - lastTick > 500) ticks = 0;
      lastTick = now;
      if (ticks == 0) {
        uint32_t d = now - beatAt;
        if (d > 200 && d < 2000) beatMs = d;
        beatAt = now;
      }
      ticks = (ticks + 1) % 24;
    } else if (p.byte1 == 0xBF) {  // channel 16
      byte n = p.byte2, v = p.byte3;
      if (n >= 1 && n <= 8) {
        if (v == M_REC && mode[n - 1] != M_REC) recStart[n - 1] = now;
        mode[n - 1] = v;
      } else if (n >= 11 && n <= 18) pos[n - 11] = v;
      // settings: 102 hold (x20 ms), 103 press %, 104 release %
      else if (n == 102 && v >= 5) { holdMs = v * 20; saveSettings(); }
      else if (n == 103 && v >= 30 && v <= 100) { pressPct = v; saveSettings(); }
      else if (n == 104 && v >= 1 && v <= 29) { releasePct = v; saveSettings(); }
    }
  }
}

// ---------- input ----------
void command(char c) {
  if (c == 'i') Serial.println(F("LOOPER"));  // lets the bridge find this board
  if (c != 'r') return;
  for (byte i = 0; i < 36; i++) {
    Serial.print(i); Serial.print('='); Serial.print(raw[i]); Serial.print(' ');
  }
  Serial.print(F("push=")); Serial.println(pushBits, BIN);
}

bool readFrame() {
  static byte buf[75], at = 0;
  while (Serial.available()) {
    byte b = Serial.read();
    if (at == 0) { if (b == 0xA5) at = 1; else command(b); }
    else if (at == 1) at = (b == 0x5A) ? 2 : (b == 0xA5);
    else {
      buf[at - 2] = b;
      if (++at < 77) continue;
      at = 0;
      byte sum = 0;
      for (byte i = 0; i < 74; i++) sum += buf[i];
      if (sum != buf[74]) continue;
      memcpy(raw, buf, 72);
      memcpy(&pushBits, buf + 72, 2);
      return true;
    }
  }
  return false;
}

// -100..100, positive towards the calibrated direction
int axis(const Axis &a) {
  long d = raw[a.ch] - a.rest, span = a.full - a.rest, sign = 100;
  if ((d < 0) != (span < 0)) {
    span = (a.full > a.rest ? 0 : 1023) - a.rest;
    sign = -100;
  }
  if (!span) return 0;
  long v = sign * d / span;
  return constrain(v, -100, 100);
}

void flash(byte group, CRGB color, byte count = 1) {
  flashColor[group] = color;
  flashAt[group] = millis();
  flashCount[group] = count;
}

void trackAction(byte i, byte d, bool hold) {
  if (d == D_PUSH && !hold) {
    fxSend[i] = !fxSend[i];
    sendCC(50 + i, fxSend[i] ? 127 : 0);
    flash(i, fxSend[i] ? CRGB(255, 255, 255) : CRGB(255, 80, 0));
  } else if (d == D_UP && !hold) {
    tapNote(i * 8 + (mode[i] == M_EMPTY || mode[i] == M_REC ? 0 : 1));
  } else if (d == D_DOWN) {
    tapNote(i * 8 + (hold ? 3 : 2));
    if (hold) flash(i, CRGB(255, 0, 0), 2);
  } else if (d == D_LEFT && !hold) {
    tapNote(i * 8 + 4);
    flash(i, CRGB(80, 200, 255));
  } else if (d == D_RIGHT && !hold) {
    tapNote(i * 8 + 5);
    flash(i, CRGB(170, 60, 255));
  }
}

void bigAction(byte side, byte d, bool hold) {  // 0 mic, 1 track
  if (hold && d != D_PUSH) return;
  byte code = (d == D_PUSH) ? (hold ? 5 : 4) : d - 1;
  if (!hold) {
    if (d == D_PUSH) fxConfig[side] = !fxConfig[side];
    else if (d == D_LEFT || d == D_RIGHT) {
      if (fxConfig[side]) flash(8 + side, d == D_LEFT ? CRGB(255, 255, 255) : CRGB(255, 80, 0));
      else fxChan[side] = (fxChan[side] + (d == D_LEFT ? 2 : 1)) % 3;
    }
  }
  // value carries the state, so FL can never get out of step with the LEDs
  sendCC((side ? 70 : 60) + code, 8 + (fxConfig[side] ? 4 : 0) + fxChan[side]);
}

void gesture(byte s) {
  const Stick &k = STICKS[s];
  int y = axis(k.up), x = axis(k.right);
  bool push = pushBits & (1 << k.push);
  uint32_t now = millis();
  bool fire = false, hold = false;
  byte d = dir[s];
  if (!d) {
    d = push ? D_PUSH : y >= pressPct ? D_UP : y <= -pressPct ? D_DOWN
      : x <= -pressPct ? D_LEFT : x >= pressPct ? D_RIGHT : D_NONE;
    if (d) { dir[s] = d; since[s] = now; held[s] = false; }
    return;
  }
  if (d == D_PUSH ? !push : (long)x * x + (long)y * y <= (long)releasePct * releasePct) {
    fire = !held[s];
    dir[s] = D_NONE;
  } else if (!held[s] && now - since[s] >= holdMs) {
    held[s] = fire = hold = true;
  }
  if (!fire) return;
  if (s < 8) trackAction(s, d, hold);
  else bigAction(s - 8, d, hold);
  Serial.print(F("stick ")); Serial.print(s + 1);
  Serial.print(F(" dir ")); Serial.print(d);
  Serial.println(hold ? F(" hold") : F(" press"));
}

void updatePots() {
  for (byte i = 0; i < 16; i++) {
    const Pot &p = POTS[i];
    int r = raw[p.ch];
    if (potValue[i] != 255 && abs(r - potLast[i]) < 6 && r > 4 && r < 1019) continue;
    potLast[i] = r;
    long v = map(r, p.minRaw, p.maxRaw, -1, 128);
    v = constrain(v, 0, 127);
    if (v != potValue[i]) { potValue[i] = v; sendCC(20 + i, v); }
  }
}

// ---------- LEDs (numbers below are LED number - 1) ----------
void render() {
  uint32_t now = millis();
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  byte pulse = (now - beatAt) % beatMs < beatMs / 4 ? 255 : 150;

  for (byte i = 0; i < 8; i++) {
    CRGB *ring = leds + i * 4;
    byte m = mode[i];
    if (m == M_EMPTY) continue;
    if (m == M_MUTE) { fill_solid(ring, 4, CRGB(0, 60, 255)); continue; }
    uint32_t len = 4UL * beatMs;
    byte step = (m == M_REC ? (now - recStart[i]) % len * 8 / len : pos[i] / 16) + 1;
    CRGB base = m == M_REC ? CRGB(255, 0, 0) : m == M_DUB ? CRGB(255, 200, 0) : CRGB(0, 255, 0);
    for (byte j = 0; j < 4; j++) {
      byte level = step >= 2 * j + 2 ? 255 : step == 2 * j + 1 ? 100 : 0;
      ring[j] = base;
      ring[j].nscale8(level).nscale8(pulse);
    }
  }

  const byte SMALL[2][3] = {{39, 38, 37}, {36, 35, 34}};
  const byte KNOB[2] = {41, 32}, JOY[2] = {40, 33};
  for (byte s = 0; s < 2; s++) {
    for (byte j = 0; j < 3; j++) leds[SMALL[s][j]] = j == fxChan[s] ? CRGB(0, 180, 255) : CRGB(25, 35, 45);
    leds[KNOB[s]] = fxConfig[s] ? CRGB(255, 0, 200) : CRGB(0, 180, 255);
    leds[JOY[s]] = fxConfig[s] && now % 600 < 300 ? CRGB(255, 0, 200) : CRGB(60, 60, 60);
  }

  for (byte g = 0; g < 10; g++) {
    if (!flashCount[g]) continue;
    uint32_t t = now - flashAt[g];
    bool on = flashCount[g] == 2 ? (t < 200 || (t >= 400 && t < 600)) : t < 300;
    if (t >= 600) flashCount[g] = 0;
    if (!on) continue;
    if (g < 8) fill_solid(leds + g * 4, 4, flashColor[g]);
    else leds[KNOB[g - 8]] = leds[JOY[g - 8]] = flashColor[g];
  }
  FastLED.show();
}

// ---------- animations ----------
// Left to right position (0..255) of each LED on the box
uint8_t ledX(byte k) { return k < 32 ? k / 4 * 32 + (k % 4 >= 2 ? 22 : 6) : (41 - k) * 28; }

void intro() {
  for (int f = 0; f <= 510; f += 6) {  // rainbow wave
    for (byte k = 0; k < NUM_LEDS; k++) {
      int d = f - ledX(k);
      leds[k] = CRGB::Black;
      if (d >= 0 && d <= 255) leds[k] = CHSV(ledX(k) + d / 2, 255, 255 - d);
    }
    FastLED.show();
    delay(10);
  }
  const CRGB colors[3] = {CRGB(255, 0, 0), CRGB(255, 200, 0), CRGB(0, 255, 0)};
  for (byte c = 0; c < 3; c++) {  // rings spin: record, overdub, play
    for (byte j = 0; j < 4; j++) {
      for (byte i = 0; i < 8; i++) leds[i * 4 + j] = colors[c];
      FastLED.show();
      delay(70);
    }
  }
  for (int v = 255; v >= 0; v -= 5) {  // white flash, fade out
    fill_solid(leds, NUM_LEDS, CRGB(v, v, v));
    FastLED.show();
    delay(10);
  }
}

void idleAnim() {  // waiting: a soft light swinging across the box
  int p = beatsin8(18, 0, 255);
  for (byte k = 0; k < NUM_LEDS; k++) {
    int d = abs((int)ledX(k) - p);
    leds[k] = CHSV(140 + ledX(k) / 4, 240, d < 64 ? 200 - d * 3 : 8);
  }
  FastLED.show();
}

// ---------- main ----------
void setup() {
  Serial.begin(115200);   // USB: frames from the bridge, text back
  FastLED.addLeds<WS2812B, DATA_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MA);
  intro();
  memset(potValue, 255, sizeof(potValue));
  loadSettings();
}

void loop() {
  static uint32_t lastFrame, lastShow;
  static bool linked = false;
  readMidi();
  if (readFrame()) {
    if (!linked) {
      linked = true;
      for (byte g = 0; g < 8; g++) flash(g, CRGB(0, 255, 80));  // connected
    }
    lastFrame = millis();
    for (byte s = 0; s < 10; s++) gesture(s);
    updatePots();
    render();
  } else if (millis() - lastFrame > 1500) {
    linked = false;
    if (millis() - lastShow > 20) {
      lastShow = millis();
      idleAnim();
    }
  }
  releaseNotes();
  MidiUSB.flush();
}