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

// Track states, as sent by mobius/SimFeedback.msl
const byte M_EMPTY = 0, M_REC = 1, M_DUB = 2, M_MUTE = 3, M_PLAY = 4, M_WAIT = 5;
byte mode[8], pos[8];
byte halved[8];    // 0 full, 1 half, 2 quarter, 3 smaller
byte redoLeft[8];  // undos that can still be redone; a new action clears it
const byte ONE_SHOT = 6, HUM = 7;  // tracks 7 and 8, counted from 0
uint32_t recStart[8];
bool fxSend[8], startMuted[8];
byte fxChan[2];
bool fxConfig[2];

// Notes on channel 1: (track * 8) + action
const byte N_REC = 0, N_DUB = 1, N_MUTE = 2, N_RESET = 3, N_UNDO = 4, N_REDO = 5,
           N_HALVE = 6, N_DOUBLE = 7;

const byte D_NONE = 0, D_UP = 1, D_DOWN = 2, D_LEFT = 3, D_RIGHT = 4, D_PUSH = 5;
byte dir[10], stage[10];  // stage: 0 nothing fired, 1 hold fired, 2 finished
uint32_t since[10];

// Flash groups: 0-7 track rings, 8 mic, 9 track effects
const byte F_NONE = 0, F_ONCE = 1, F_TWICE = 2, F_HALVE = 3, F_DOUBLE = 4;
CRGB flashColor[10];
uint32_t flashAt[10];
byte flashKind[10];

uint32_t beatAt, lastTick;
uint16_t beatMs = 600;
byte ticks;
uint16_t midiIn, midiOut;  // counted for the health log
byte tempoHi;
uint16_t sentTempo;        // last tempo passed to FL, and when
uint32_t tempoAt;

uint16_t offAt[65];  // 64 = transport stop
byte potValue[16];
int potLast[16];

// ---------- MIDI out ----------
void sendCC(byte n, byte v) { midiOut++; MidiUSB.sendMIDI({0x0B, 0xB1, n, v}); }  // channel 2

void tapNote(byte n) {  // channel 1, note off 50 ms later
  midiOut++;
  MidiUSB.sendMIDI({0x09, 0x90, n, 127});
  offAt[n] = (uint16_t)(millis() + 50) | 1;
}

void releaseNotes() {
  for (byte n = 0; n < 65; n++) {
    if (offAt[n] && (int16_t)((uint16_t)millis() - offAt[n]) >= 0) {
      MidiUSB.sendMIDI({0x08, 0x80, n, 0});
      offAt[n] = 0;
    }
  }
}

// ---------- MIDI in ----------
void saveSettings() {
  EEPROM.update(0, 0x4D);
  EEPROM.update(1, holdMs / 20);
  EEPROM.update(2, pressPct);
  EEPROM.update(3, releasePct);
}

void loadSettings() {
  if (EEPROM.read(0) != 0x4D) return;  // 0x4D: ignores the old 90/10 values
  holdMs = EEPROM.read(1) * 20;
  pressPct = EEPROM.read(2);
  releasePct = EEPROM.read(3);
}

void setMode(byte i, byte v) {
  if (v == M_REC && mode[i] != M_REC) recStart[i] = millis();
  // Mobius keeps the mute itself; the flag only drives the dim blue ring
  if (mode[i] == M_REC && v != M_REC) startMuted[i] = false;
  mode[i] = v;
}

void readMidi() {
  for (byte k = 0; k < 64; k++) {  // a MIDI flood must not freeze the sticks
    midiEventPacket_t p = MidiUSB.read();
    if (!p.header) return;
    midiIn++;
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
      if (n >= 1 && n <= 8 && v <= M_WAIT) setMode(n - 1, v);
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
      else if (n >= 31 && n <= 38) halved[n - 31] = v;
      else if (n == 19) tempoHi = v;
      else if (n == 20) {  // low half; repeated every 2 s for a restarted FL
        uint16_t t = tempoHi * 128 + v;
        if (t != sentTempo || now - tempoAt > 2000) {
          sentTempo = t; tempoAt = now; sendCC(80, tempoHi); sendCC(81, v);
        }
      }
      else if (n == 21) sendCC(82, 127);  // loop downbeat: restart FL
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

void flash(byte group, CRGB color, byte kind = F_ONCE) {
  flashColor[group] = color;
  flashAt[group] = millis();
  flashKind[group] = kind;
}

void clearTrack(byte i) {
  tapNote(i * 8 + N_RESET);
  startMuted[i] = false;
  redoLeft[i] = 0;
  flash(i, CRGB(255, 0, 0), F_TWICE);
}

// Lengths and tempo are handled by mobius/scripts/P7Record.msl.
void trackUp(byte i) {
  bool record = mode[i] == M_EMPTY || mode[i] == M_REC || mode[i] == M_WAIT;
  // on the one-shot track, N_DUB plays the loop once and changes nothing
  if (record || i != ONE_SHOT) redoLeft[i] = 0;
  tapNote(i * 8 + (record ? N_REC : N_DUB));
}

void trackAction(byte i, byte d, bool hold) {
  bool empty = mode[i] == M_EMPTY;
  if (d == D_PUSH && !hold) {
    fxSend[i] = !fxSend[i];
    sendCC(50 + i, fxSend[i] ? 127 : 0);
    flash(i, fxSend[i] ? CRGB(255, 80, 0) : CRGB(255, 255, 255));
  } else if (d == D_DOWN) {
    if (hold) clearTrack(i);
    else if (i != ONE_SHOT || mode[i] != M_MUTE) {  // one-shot Down only stops
      if (empty) startMuted[i] = !startMuted[i];
      // stop overdub before muting (on track 8, P7Mute does it, without waiting)
      if (mode[i] == M_DUB && i != HUM) tapNote(i * 8 + N_DUB);
      tapNote(i * 8 + N_MUTE);
    }
  } else if (d == D_LEFT && !empty) {
    tapNote(i * 8 + (hold ? N_HALVE : N_UNDO));
    if (hold) redoLeft[i] = 0;
    else if (redoLeft[i] < 16) redoLeft[i]++;
    if (hold) flash(i, CRGB::Black, F_HALVE);
    else flash(i, CRGB(130, 0, 255), F_TWICE);
  } else if (d == D_RIGHT && !empty && (hold || redoLeft[i])) {
    if (hold) redoLeft[i] = 0;
    else redoLeft[i]--;
    tapNote(i * 8 + (hold ? N_DOUBLE : N_REDO));
    if (hold) flash(i, CRGB::Black, F_DOUBLE);
    else flash(i, CRGB(0, 200, 255), F_TWICE);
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

void act(byte s, byte d, bool hold) {
  if (s < 8) trackAction(s, d, hold);
  else bigAction(s - 8, d, hold);
  Serial.print(F("stick ")); Serial.print(s + 1);
  Serial.print(F(" dir ")); Serial.print(d);
  Serial.println(hold ? F(" hold") : F(" press"));
}

void gesture(byte s) {
  const Stick &k = STICKS[s];
  int y = axis(k.up), x = axis(k.right);
  bool push = pushBits & (1 << k.push);
  uint32_t now = millis();
  byte d = dir[s];
  if (!d) {
    if (push) d = D_PUSH;
    else if (s < 8 && y >= UP_PCT && y > abs(x)) d = D_UP;
    else if (y >= pressPct) d = D_UP;
    else if (y <= -pressPct) d = D_DOWN;
    else if (x <= -pressPct) d = D_LEFT;
    else if (x >= pressPct) d = D_RIGHT;
    if (!d) return;
    dir[s] = d;
    since[s] = now;
    stage[s] = 0;
    if (s < 8 && d == D_UP) {  // track Up fires at once
      stage[s] = 2;
      trackUp(s);
    }
    return;
  }
  bool released = d == D_PUSH ? !push
    : (long)x * x + (long)y * y <= (long)releasePct * releasePct;
  if (released) {
    dir[s] = D_NONE;
    if (!stage[s]) act(s, d, false);
  } else if (!stage[s] && now - since[s] >= holdMs) {
    stage[s] = 1;
    act(s, d, true);
  } else if (stage[s] == 1 && s < 8 && d == D_DOWN && now - since[s] >= SUPER_MS) {
    stage[s] = 2;
    for (byte i = 0; i < 8; i++) clearTrack(i);  // super hold: clear all
    tapNote(64);  // stop the transport, so the next first loop is free again
  }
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
    if (m == M_EMPTY) {
      if (startMuted[i]) fill_solid(ring, 4, CRGB(0, 6, 40));
      continue;
    }
    if (m == M_WAIT) {  // waiting for sound or sync: red scan
      byte p = (now / 100) % 6;
      ring[p < 4 ? p : 6 - p] = CRGB(255, 0, 0);
      continue;
    }
    uint32_t len = 4UL * beatMs;
    // halved loops use fewer LEDs: 2 = half, 1 = quarter, 1 blinking = smaller
    byte h = m == M_REC ? 0 : halved[i];
    byte used = h == 0 ? 4 : h == 1 ? 2 : 1;
    if (h > 2 && now % 300 < 150) continue;
    byte step = (m == M_REC ? (now - recStart[i]) % len * 8 / len : pos[i] * 2 * used / 128) + 1;
    CRGB base = m == M_REC ? CRGB(255, 0, 0) : m == M_DUB ? CRGB(255, 190, 0)
              : m == M_MUTE ? CRGB(0, 40, 255) : CRGB(0, 255, 70);
    for (byte j = 0; j < used; j++) {
      byte level = step >= 2 * j + 2 ? 255 : step == 2 * j + 1 ? 100 : 0;
      ring[j] = base;
      ring[j].nscale8(level).nscale8(m == M_MUTE ? 255 : pulse);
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
    byte kind = flashKind[g];
    if (!kind) continue;
    uint32_t t = now - flashAt[g];
    if (t >= 600) { flashKind[g] = F_NONE; continue; }
    if (kind == F_HALVE || kind == F_DOUBLE) {  // 4 to 2, or 2 to 4 LEDs
      byte n = (t < 250) == (kind == F_HALVE) ? 4 : 2;
      for (byte j = n; j < 4; j++) leds[g * 4 + j] = CRGB::Black;
      continue;
    }
    bool on = kind == F_TWICE ? (t < 150 || (t >= 300 && t < 450)) : t < 300;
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
  const CRGB colors[3] = {CRGB(255, 0, 0), CRGB(255, 190, 0), CRGB(0, 255, 70)};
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

  // health line for the bridge log, once a second
  static uint32_t prev, statAt;
  static uint16_t worst;
  uint32_t now = millis();
  if (now - prev > worst) worst = now - prev;
  prev = now;
  if (now - statAt >= 1000) {
    statAt = now;
    Serial.print(F("# up=")); Serial.print(now / 1000);
    Serial.print(F(" midiIn=")); Serial.print(midiIn);
    Serial.print(F(" midiOut=")); Serial.print(midiOut);
    Serial.print(F(" worstLoopMs=")); Serial.print(worst);
    Serial.print(F(" tempoFromMobius=")); Serial.println(tempoAt ? sentTempo / 100 + 60 : 0);
    worst = midiIn = midiOut = 0;
  }
}