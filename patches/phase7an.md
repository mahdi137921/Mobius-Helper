# Phase 7an (NOT tested, NOT compiled, NOT dry-run)

[New][`firmware/looper_brain/looper_brain.ino`]
```cpp
// Pro Micro #2: gestures, track actions and LEDs. Settings and menus live in the
// FL script (fl/device_LooperController.py). Only SuperConfig values are stored here.
// Board: "Arduino Leonardo". Libraries: FastLED, MIDIUSB.
// Input data arrives over USB serial from bridge/looper_bridge.ps1. LED data on pin 6.
#include <FastLED.h>
#include <MIDIUSB.h>
#include <EEPROM.h>
#include <avr/wdt.h>
#include "config.h"

const byte NUM_LEDS = 42, DATA_PIN = 6;
CRGB leds[NUM_LEDS];

int raw[36];
uint16_t pushBits;

// ---------- SuperConfig values (EEPROM 64+), edited by the FL script ----------
// hold, super hold, config hold (x0.1 s), idle (x15 s), press %, release %,
// knob deadzone, brightness %, idle brightness %, intro, knob pickup, ring ease,
// ring tempo flash, stick tempo flash
enum { S_HOLD, S_SUPER, S_CHOLD, S_IDLE, S_PRESS, S_RELEASE, S_DEAD, S_BRIGHT, S_DIM, S_INTRO,
       S_PICK, S_EASE, S_RFLASH, S_SFLASH, S_COUNT };
const byte S_DEF[S_COUNT] PROGMEM = {10, 20, 30, 4, 75, 25, 10, 100, 10, 1, 0, 0, 0, 1};
byte sv[S_COUNT];
bool superOn, cfgOn;

// colours, by the index the FL script sends
const CRGB PAL[14] = {
  CRGB(0, 0, 0), CRGB(255, 255, 255), CRGB(130, 0, 255), CRGB(0, 40, 255), CRGB(0, 200, 255),
  CRGB(0, 255, 70), CRGB(130, 255, 0), CRGB(255, 190, 0), CRGB(255, 80, 0), CRGB(255, 0, 0),
  CRGB(255, 0, 110), CRGB(60, 60, 60), CRGB(255, 0, 200), CRGB(0, 180, 255)};

// what the FL script wants shown
byte superSel, superBar;
byte ringView[8];      // config mode: (LED count << 4) | colour. Count 7 = chase
byte paramCol;
uint32_t paramAt;
byte sideView[2][5];   // small 1-3, big knob, big stick: colour | style << 4

// Track states, as sent by mobius/SimFeedback.msl
const byte M_EMPTY = 0, M_REC = 1, M_DUB = 2, M_MUTE = 3, M_PLAY = 4, M_WAIT = 5;
byte mode[8], pos[8];
uint16_t posTime[8];
byte posStep[8], posGap[8];
byte redoLeft[8];
uint32_t recStart[8];
bool fxSend[8], startMuted[8], fxWait[8];

// cached from the FL script
const byte K_GRID = 0, K_FREE = 1, K_SHOT = 2;
byte info[8];          // type | barStart << 2 | grid << 3
byte busFlags;         // 1 free start, 2 overdub after record, 4 ghost, 8 FX quantize
byte sentStart[8];
bool thenSent[8], thenDub[8];

byte ttype(byte i) { return info[i] & 3; }

// Notes on channel 1: (track * 8) + action
const byte N_REC = 0, N_DUB = 1, N_MUTE = 2, N_RESET = 3, N_UNDO = 4, N_REDO = 5,
           N_HALVE = 6, N_DOUBLE = 7;

const byte D_NONE = 0, D_UP = 1, D_DOWN = 2, D_LEFT = 3, D_RIGHT = 4, D_PUSH = 5;
byte dir[10], stage[10];  // stage: 0 nothing fired, 1 hold fired, 2 finished
uint32_t since[10];

// Flash groups: 0-7 track rings, 8 mic, 9 track effects
byte flashCol[10], flashKind[10];  // kind: 0 none, 1 once, 2 twice
uint32_t flashAt[10];

uint32_t beatAt, lastTick, lastAct, lastReport;
bool heard;
uint16_t beatMs = 600;
byte ticks, beatNo;
byte tempoHi;
uint16_t sentTempo;
uint32_t tempoAt;

const byte HIST = 8;
uint32_t recDue[8];
byte halves[8][HIST + 1], halfAt[8];
uint32_t actDue[8];
byte actNote[8];
uint32_t pendAt[8];
byte pendCol[8];
bool pendMode[8];
bool stopAsked[8];

const byte OFFS = 12;
byte offNote[OFFS];
uint16_t offAt[OFFS];
byte potValue[16];
int potLast[16];

// ---------- MIDI out ----------
void sendCC(byte n, byte v) { MidiUSB.sendMIDI({0x0B, 0xB1, n, v}); }  // channel 2

void tapNote(byte n) {  // channel 1, note off 50 ms later
  MidiUSB.sendMIDI({0x09, 0x90, n, 127});
  for (byte k = 0; k < OFFS; k++) {
    if (offAt[k]) continue;
    offNote[k] = n;
    offAt[k] = (uint16_t)(millis() + 50) | 1;
    return;
  }
  MidiUSB.sendMIDI({0x08, 0x80, n, 0});
}

void releaseNotes() {
  for (byte k = 0; k < OFFS; k++) {
    if (offAt[k] && (int16_t)((uint16_t)millis() - offAt[k]) >= 0) {
      MidiUSB.sendMIDI({0x08, 0x80, offNote[k], 0});
      offAt[k] = 0;
    }
  }
}

void sendNote(byte channel, byte n) {  // channel counted from 0
  MidiUSB.sendMIDI({0x09, (byte)(0x90 | channel), n, 127});
  MidiUSB.sendMIDI({0x08, (byte)(0x80 | channel), n, 0});
}

void sendTempo() {
  tempoAt = millis();
  sendCC(80, sentTempo >> 7);
  sendCC(81, sentTempo & 127);
}

byte flags() { return (cfgOn ? 1 : 0) | (superOn ? 2 : 0); }

// tell the FL script everything it cannot know by itself
void hello(byte mobius) {
  for (byte k = 0; k < S_COUNT; k++) sendCC(sv[k] > 127 ? 64 + k : k, sv[k] & 127);
  for (byte i = 0; i < 8; i++) sendCC(90 + i, mode[i]);
  sendCC(110, flags());
  sendCC(111, mobius);
  if (mobius)
    for (byte i = 0; i < 8; i++) { sentStart[i] = 0; thenDub[i] = false; thenSent[i] = true; }
}

void pend(byte i, byte col, bool byMode) {
  pendCol[i] = col;
  pendMode[i] = byMode;
  pendAt[i] = millis() | 1;
}

void flash(byte group, byte col, byte kind = 1) {
  flashCol[group] = col;
  flashAt[group] = millis();
  flashKind[group] = kind;
}

bool gridLoops() {  // a loop on a Grid track means there is a tempo
  for (byte t = 0; t < 8; t++)
    if (ttype(t) == K_GRID && (mode[t] == M_DUB || mode[t] == M_MUTE || mode[t] == M_PLAY)) return true;
  return false;
}

bool playing() {
  for (byte t = 0; t < 8; t++)
    if (mode[t] != M_EMPTY) return true;
  return false;
}

byte startWanted(byte i) {  // 11 record unit, 12 free start, 13 bar
  if (ttype(i) != K_GRID || !gridLoops()) return 11;
  if (busFlags & 1) return 12;
  return (info[i] & 4) ? 13 : 11;
}

void sendThen(byte i) {
  thenSent[i] = thenDub[i];
  sendNote(5, i * 2 + thenDub[i]);
}

void restoreGrid(byte i) {
  if (ttype(i) != K_SHOT) sendNote(3, i * 4 + ((info[i] >> 3) & 3));
}

// ---------- MIDI in ----------
// sent by the scripts when they finish. v: 0 done, 1-6 halved that many times,
// 100 a halve was undone, 101 a halve was redone
void actionDone(byte i, byte v) {
  pendAt[i] = 0;
  if (v >= 1 && v <= 6 && halfAt[i] < HIST) {
    byte total = min(halves[i][halfAt[i]] + v, 6);
    halves[i][++halfAt[i]] = total;
  } else if (v == 100 && halfAt[i]) halfAt[i]--;
  else if (v == 101 && halfAt[i] < HIST) halfAt[i]++;
}

void queueAct(byte i, byte action, byte h) {
  sendNote(6, i * 8 + min((int)h, 7));
  actNote[i] = action;
  actDue[i] = millis() + 10;
}

void toggleFx(byte i) {
  fxSend[i] = !fxSend[i];
  sendCC(50 + i, fxSend[i] ? 127 : 0);
  flash(i, fxSend[i] ? 8 : 1);
}

void setMode(byte i, byte v) {
  if (v == M_REC && mode[i] != M_REC) recStart[i] = millis();
  if (mode[i] == M_REC && v != M_REC) startMuted[i] = false;
  if (v != mode[i] && pendMode[i]) pendAt[i] = 0;
  if (v != M_REC) stopAsked[i] = false;
  if (v == M_DUB && thenDub[i]) {  // P7Record turned quantize off: restore it
    thenDub[i] = false;
    restoreGrid(i);
  }
  if (v != mode[i]) sendCC(90 + i, v);
  mode[i] = v;
  if (v == M_EMPTY) {
    halfAt[i] = 0;
    memset(halves[i], 0, sizeof(halves[i]));
    pendAt[i] = 0;
    fxWait[i] = false;
  }
}

void allTracks(bool start) {  // already muted stay muted, already playing stay playing
  for (byte i = 0; i < 8; i++) {
    bool go = start ? mode[i] == M_MUTE && ttype(i) != K_SHOT : mode[i] == M_PLAY || mode[i] == M_DUB;
    if (go) tapNote(i * 8 + N_MUTE);
  }
}

void fromBridge(byte n, byte v) {  // CC on channel 15
  if (n < S_COUNT) sv[n] = v;
  else if (n >= 64 && n < 64 + S_COUNT) sv[n - 64] = v + 128;
  else if (n >= 16 && n < 24) info[n - 16] = v;
  else if (n == 24) busFlags = v;
  else if (n == 25) superSel = v;
  else if (n == 26) { paramCol = v; paramAt = millis(); }
  else if (n == 27) superBar = v;
  else if (n == 35) allTracks(v);
  else if (n >= 40 && n < 48) ringView[n - 40] = v;
  else if (n >= 54 && n < 64) sideView[(n - 54) / 5][(n - 54) % 5] = v;
  else if (n == 99) hello(heard);
  else if (n >= 100 && n < 110) flash(n - 100, v & 15, (v >> 4) ? 2 : 1);
}

void readMidi() {
  for (byte k = 0; k < 64; k++) {
    midiEventPacket_t p = MidiUSB.read();
    if (!p.header) return;
    uint32_t now = millis();
    if (p.byte1 == 0xFA) { ticks = 0; beatNo = 3; }
    else if (p.byte1 == 0xF8) {
      if (now - lastTick < 5) continue;
      if (now - lastTick > 500) ticks = 0;
      lastTick = now;
      if (ticks == 0) {
        uint32_t d = now - beatAt;
        if (d > 200 && d < 2000) beatMs = d;
        beatAt = now;
        beatNo = (beatNo + 1) % 4;
      }
      ticks = (ticks + 1) % 24;
    }
    else if (p.byte1 == 0xBE) fromBridge(p.byte2, p.byte3);
    else if (p.byte1 == 0x9E) sendNote(p.byte3, p.byte2);  // FL asks: note for Mobius
    else if (p.byte1 == 0xBF) {  // channel 16: Mobius
      byte n = p.byte2, v = p.byte3;
      if (n >= 1 && n <= 8 && v <= M_WAIT) {
        if (!heard || now - lastReport > 3000) hello(1);
        heard = true;
        lastReport = now;
        setMode(n - 1, v);
      }
      else if (n >= 11 && n <= 18) {
        byte t = n - 11;
        if (fxWait[t] && v < pos[t]) {
          fxWait[t] = false;
          pendAt[t] = 0;
          toggleFx(t);
        }
        uint16_t gap = (uint16_t)now - posTime[t];
        posGap[t] = gap > 255 ? 255 : gap;
        posStep[t] = (v - pos[t]) & 127;
        posTime[t] = now;
        pos[t] = v;
      }
      else if (n == 19) tempoHi = v;
      else if (n >= 71 && n <= 78) actionDone(n - 71, v);
      else if (n == 20) { sentTempo = tempoHi * 128 + v; sendTempo(); }
      else if (n == 21) sendCC(82, 127);
    }
  }
}

// ---------- input ----------
// Restart into the bootloader. With interrupts off nothing can overwrite the key,
// however much RAM the sketch uses.
void toBootloader() {
  cli();
  *(volatile uint16_t *)0x0800 = 0x7777;           // older bootloaders
  *(volatile uint16_t *)(RAMEND - 1) = 0x7777;     // newer bootloaders
  wdt_enable(WDTO_120MS);
  for (;;) {}
}

void command(char c) {
  static byte b = 0;
  b = (c == "BOOT!"[b]) ? b + 1 : (c == 'B');
  if (b == 5) toBootloader();
  if (c == 'i') Serial.println(F("LOOPER"));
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

int axis(const Axis &a) {  // -100..100
  long d = raw[a.ch] - a.rest, span = a.full - a.rest, sign = 100;
  if ((d < 0) != (span < 0)) {
    span = (a.full > a.rest ? 0 : 1023) - a.rest;
    sign = -100;
  }
  if (!span) return 0;
  long v = sign * d / span;
  return constrain(v, -100, 100);
}

// ---------- track actions ----------
void clearTrack(byte i) {
  tapNote(i * 8 + N_RESET);
  startMuted[i] = false;
  redoLeft[i] = 0;
  flash(i, 9, 2);
}

// Lengths and tempo are handled by mobius/scripts/P7Record.msl.
void trackUp(byte i) {
  byte m = mode[i];
  bool shot = ttype(i) == K_SHOT;
  bool record = m == M_EMPTY || m == M_REC || m == M_WAIT;
  if (record || !shot) redoLeft[i] = 0;
  if (m == M_EMPTY) {  // settings first, Record 10 ms later
    byte want = startWanted(i);
    if (want != sentStart[i]) { sentStart[i] = want; sendNote(2, i * 16 + want); }
    if (thenSent[i]) { thenDub[i] = false; sendThen(i); }
    if ((busFlags & 4) && !startMuted[i]) {  // ghost: record muted
      tapNote(i * 8 + N_MUTE);
      startMuted[i] = true;
    }
    recDue[i] = millis() + 10;
  } else if (m == M_REC && ttype(i) == K_GRID) {
    if (!stopAsked[i]) {
      stopAsked[i] = true;
      thenDub[i] = (busFlags & 2) && gridLoops();
      if (thenDub[i]) sendThen(i);
      pend(i, thenDub[i] ? 7 : 5, true);
      tapNote(i * 8 + N_REC);
    } else {
      thenDub[i] = !thenDub[i];
      sendThen(i);
      pend(i, thenDub[i] ? 7 : 5, true);
    }
  } else if (shot && !record) {
    sendNote(7, m == M_PLAY ? 16 + i : i);
  } else {
    if (!record && (m == M_PLAY || m == M_DUB)) {
      if (pendAt[i] && pendMode[i]) pendAt[i] = 0;
      else pend(i, m == M_PLAY ? 7 : 5, true);
    }
    tapNote(i * 8 + (record ? N_REC : N_DUB));
  }
}

void trackAction(byte i, byte d, bool hold) {
  bool empty = mode[i] == M_EMPTY;
  if (d == D_PUSH) {
    bool loop = mode[i] == M_PLAY || mode[i] == M_DUB || mode[i] == M_MUTE;
    if ((busFlags & 8) && loop) {
      fxWait[i] = !fxWait[i];
      if (fxWait[i]) pend(i, 8, false);
      else pendAt[i] = 0;
    } else toggleFx(i);
  } else if (d == D_DOWN) {
    if (hold) clearTrack(i);
    else if (ttype(i) != K_SHOT || mode[i] != M_MUTE) {
      if (empty) startMuted[i] = !startMuted[i];
      tapNote(i * 8 + N_MUTE);
    }
  } else if (d == D_LEFT && !empty) {
    if (hold) {
      redoLeft[i] = 0;
      queueAct(i, N_HALVE, halves[i][halfAt[i]]);
    } else {
      queueAct(i, N_UNDO, halves[i][halfAt[i]]);
      if (redoLeft[i] < HIST) redoLeft[i]++;
    }
    if (mode[i] != M_REC) pend(i, hold ? 1 : 2, false);
  } else if (d == D_RIGHT && !empty && (hold || redoLeft[i])) {
    if (hold) redoLeft[i] = 0;
    else redoLeft[i]--;
    if (hold) tapNote(i * 8 + N_DOUBLE);
    else {
      byte h = halves[i][halfAt[i]];
      if (halfAt[i] < HIST) h = max(h, halves[i][halfAt[i] + 1]);
      queueAct(i, N_REDO, h);
    }
    if (mode[i] != M_REC) pend(i, hold ? 1 : 4, false);
  }
}

// ---------- gestures ----------
void toggleConfig() {
  cfgOn = !cfgOn;
  paramAt = millis();
  sendCC(110, flags());
}

void toggleSuper() {
  superOn = !superOn;
  if (superOn) cfgOn = false;
  else for (byte k = 0; k < S_COUNT; k++) EEPROM.update(64 + k, sv[k]);
  sendCC(110, flags());
}

void event(byte s, byte d, bool hold) { sendCC(100 + s, d | (hold ? 8 : 0)); }

void act(byte s, byte d, bool hold) {
  if (superOn) {
    if (s < 8) return;
    if (d == D_PUSH) toggleSuper();
    else if (s == 8) event(s, d, hold);
  }
  else if (s >= 8) event(s, d, hold);
  else if (d == D_PUSH && (hold || cfgOn)) toggleConfig();
  else if (cfgOn) event(s, d, hold);
  else trackAction(s, d, hold);
}

void gesture(byte s) {
  Stick k;
  memcpy_P(&k, &STICKS[s], sizeof(k));
  int y = axis(k.up), x = axis(k.right);
  bool push = pushBits & (1 << k.push);
  uint32_t now = millis();
  byte d = dir[s];
  if (!d) {
    if (push) d = D_PUSH;
    else if (s < 8 && y >= UP_PCT && y > abs(x)) d = D_UP;
    else if (y >= sv[S_PRESS]) d = D_UP;
    else if (y <= -sv[S_PRESS]) d = D_DOWN;
    else if (x <= -sv[S_PRESS]) d = D_LEFT;
    else if (x >= sv[S_PRESS]) d = D_RIGHT;
    if (!d) return;
    dir[s] = d;
    since[s] = now;
    lastAct = now;
    stage[s] = 0;
    if (s < 8 && d == D_UP && !cfgOn && !superOn) {  // track Up fires at once
      stage[s] = 2;
      trackUp(s);
    }
    return;
  }
  lastAct = now;
  bool released = d == D_PUSH ? !push
    : (long)x * x + (long)y * y <= (long)sv[S_RELEASE] * sv[S_RELEASE];
  if (released) {
    dir[s] = D_NONE;
    if (!stage[s]) act(s, d, false);
  } else if (!stage[s] && now - since[s] >= sv[S_HOLD] * 100UL) {
    stage[s] = 1;
    act(s, d, true);
  } else if (stage[s] == 1 && !cfgOn && !superOn && s < 8 && d == D_DOWN
             && now - since[s] >= max((int)sv[S_SUPER], sv[S_HOLD] + 5) * 100UL) {
    stage[s] = 2;
    for (byte i = 0; i < 8; i++) clearTrack(i);
    tapNote(64);
  }
}

// mic stick Left + bus stick Right: SuperConfig
void superCombo() {
  static uint32_t at;
  static bool done;
  if (dir[8] != D_LEFT || dir[9] != D_RIGHT) { at = 0; done = false; return; }
  stage[8] = stage[9] = 2;
  if (!at) at = millis() | 1;
  else if (!done && millis() - at >= sv[S_CHOLD] * 100UL) { done = true; toggleSuper(); }
}

// push both big sticks for 5 s: every track, mic and bus value back to default
void resetCombo() {
  static uint32_t at;
  static bool done;
  if (superOn || dir[8] != D_PUSH || dir[9] != D_PUSH) { at = 0; done = false; return; }
  stage[8] = stage[9] = 2;
  if (!at) at = millis() | 1;
  else if (!done && millis() - at >= 5000) {
    done = true;
    sendCC(112, 127);
    for (byte g = 0; g < 8; g++) flash(g, 1, 2);
  }
}

void updatePots() {
  int dead = 2 + sv[S_DEAD] * 2 / 5;
  for (byte i = 0; i < 16; i++) {
    Pot p;
    memcpy_P(&p, &POTS[i], sizeof(p));
    int r = raw[p.ch];
    if (potValue[i] != 255 && abs(r - potLast[i]) < dead && r > 4 && r < 1019) continue;
    potLast[i] = r;
    long v = map(r, p.minRaw, p.maxRaw, -1, 128);
    v = constrain(v, 0, 127);
    if (v == potValue[i]) continue;
    potValue[i] = v;
    lastAct = millis();
    sendCC(20 + i, v);
  }
}

// ---------- LEDs (numbers below are LED number - 1) ----------
void renderConfig(uint32_t now) {
  uint32_t t = now - paramAt;
  for (byte i = 0; i < 8; i++) {
    CRGB *ring = leds + i * 4;
    fill_solid(ring, 4, CRGB::Black);
    if (t < 350) {
      if (t < 200) fill_solid(ring, 4, PAL[paramCol]);
      continue;
    }
    byte n = ringView[i] >> 4;
    CRGB c = PAL[ringView[i] & 15];
    if (n == 7) ring[3 - (now / 120) % 4] = c;
    else fill_solid(ring, min((int)n, 4), c);
  }
}

void renderSuper() {
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  CRGB c = PAL[superSel < 4 ? 4 : superSel < 7 ? 8 : superSel < 10 ? 2 : 5];
  byte n = min((int)superBar, 32);
  fill_solid(leds, n, c);
  if (!n) { leds[0] = c; leds[0].nscale8(30); }
  if (superSel < 10) leds[41 - superSel] = PAL[1];
  else leds[51 - superSel] = PAL[10];
}

const byte SIDE_LED[2][5] = {{39, 38, 37, 41, 40}, {36, 35, 34, 32, 33}};

void render() {
  uint32_t now = millis();
  if (superOn || cfgOn || playing()) lastAct = now;
  bool idle = sv[S_IDLE] && now - lastAct > sv[S_IDLE] * 15000UL;
  FastLED.setBrightness((idle ? sv[S_DIM] : sv[S_BRIGHT]) * 255 / 100);
  if (superOn) {
    renderSuper();
    FastLED.show();
    return;
  }
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  byte pulse = !sv[S_RFLASH] || (now - beatAt) % beatMs < beatMs / 4 ? 255 : 150;
  bool leader = gridLoops();

  for (byte i = 0; i < 8; i++) {
    CRGB *ring = leds + i * 4;
    byte m = mode[i];
    if (ttype(i) == K_SHOT && (m == M_EMPTY || (m == M_MUTE && !pendAt[i]))) {
      ring[0] = m == M_EMPTY ? CRGB(255, 0, 0) : CRGB(0, 40, 255);
      ring[0].nscale8(m == M_EMPTY ? beatsin8(15, 8, 60) : beatsin8(15, 20, 255));
      ring[3] = ring[0];
      continue;
    }
    if (m == M_EMPTY) {
      if (startMuted[i]) fill_solid(ring, 4, CRGB(0, 6, 40));
      continue;
    }
    if (m == M_WAIT) {
      byte p = (now / 100) % 6;
      ring[p < 4 ? p : 6 - p] = PAL[9];
      continue;
    }
    if (m == M_REC && !leader) {
      fill_solid(ring, 4, PAL[9]);
      byte level = beatsin8(15, 8, 255, recStart[i], 192);
      for (byte j = 0; j < 4; j++) ring[j].nscale8(level);
      continue;
    }
    uint32_t len = 4UL * beatMs;
    byte h = m == M_REC ? 0 : halves[i][halfAt[i]];
    uint16_t el = (uint16_t)now - posTime[i];
    if (el > posGap[i]) el = posGap[i];
    uint32_t p = pos[i] * 8;
    if (posGap[i] && posStep[i] < 64) p += (uint32_t)posStep[i] * 8 * el / posGap[i];
    uint16_t fill = m == M_REC ? (now - recStart[i]) % len * 1024 / len : (p << h) % 1024;
    int w = sv[S_EASE] ? 32 << sv[S_EASE] : 0;  // 0, 64, 128, 256
    CRGB base = PAL[m == M_REC ? 9 : m == M_DUB ? 7 : m == M_MUTE ? 3 : 5];
    if (pendAt[i] && now - pendAt[i] > 180000UL) pendAt[i] = 0;
    if (pendAt[i] && now % 160 < 80) base = PAL[pendCol[i]];
    for (byte j = 0; j < 4; j++) {
      int d = (int)fill - j * 256 + w;
      byte level = d < 0 ? 0 : d >= w ? 255 : (long)d * 255 / w;
      ring[j] = base;
      ring[j].nscale8(level).nscale8(m == M_MUTE ? 255 : pulse);
    }
  }

  if (cfgOn) renderConfig(now);

  for (byte s = 0; s < 2; s++) {
    for (byte j = 0; j < 5; j++) {
      byte v = sideView[s][j], style = v >> 4;
      CRGB c = PAL[v & 15];
      if (style == 1) c.nscale8(40);
      if (style == 3 || (style == 2 && now % 600 >= 300)) c = CRGB::Black;
      leds[SIDE_LED[s][j]] = c;
    }
    if (sv[S_SFLASH] && leader && now - beatAt < 120 && (sideView[s][4] >> 4) != 2)
      leds[SIDE_LED[s][4]] = PAL[beatNo ? 9 : 3];
  }

  for (byte g = 0; g < 10; g++) {
    byte kind = flashKind[g];
    if (!kind) continue;
    uint32_t t = now - flashAt[g];
    if (t >= 600) { flashKind[g] = 0; continue; }
    bool on = kind == 2 ? (t < 150 || (t >= 300 && t < 450)) : t < 300;
    if (!on) continue;
    if (g < 8) fill_solid(leds + g * 4, 4, PAL[flashCol[g]]);
    else leds[SIDE_LED[g - 8][3]] = leds[SIDE_LED[g - 8][4]] = PAL[flashCol[g]];
  }
  FastLED.show();
}

// ---------- animations ----------
uint8_t ledX(byte k) { return k < 32 ? k / 4 * 32 + (k % 4 >= 2 ? 22 : 6) : (41 - k) * 28; }

void intro() {
  for (int f = 0; f <= 510; f += 6) {
    for (byte k = 0; k < NUM_LEDS; k++) {
      int d = f - ledX(k);
      leds[k] = CRGB::Black;
      if (d >= 0 && d <= 255) leds[k] = CHSV(ledX(k) + d / 2, 255, 255 - d);
    }
    FastLED.show();
    delay(10);
  }
  for (int v = 255; v >= 0; v -= 5) {
    fill_solid(leds, NUM_LEDS, CRGB(v, v, v));
    FastLED.show();
    delay(10);
  }
}

void idleAnim() {
  int p = beatsin8(18, 0, 255);
  for (byte k = 0; k < NUM_LEDS; k++) {
    int d = abs((int)ledX(k) - p);
    leds[k] = CHSV(140 + ledX(k) / 4, 240, d < 64 ? 200 - d * 3 : 8);
  }
  FastLED.show();
}

// ---------- main ----------
void setup() {
  Serial.begin(115200);
  FastLED.addLeds<WS2812B, DATA_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MA);
  for (byte k = 0; k < S_COUNT; k++) {
    byte v = EEPROM.read(64 + k);
    sv[k] = v == 255 ? pgm_read_byte(&S_DEF[k]) : v;
  }
  for (byte i = 0; i < 8; i++) {  // until the FL script answers
    info[i] = (i == 6 ? K_SHOT : i == 7 ? K_FREE : K_GRID) | (3 << 3);
    sentStart[i] = 11;
  }
  memset(sideView, 11, sizeof(sideView));
  FastLED.setBrightness(sv[S_BRIGHT] * 255 / 100);
  if (sv[S_INTRO]) intro();
  memset(potValue, 255, sizeof(potValue));
}

void loop() {
  static uint32_t lastFrame, lastShow;
  static bool linked = false;
  readMidi();
  if (readFrame()) {
    if (!linked) {
      linked = true;
      lastAct = millis();
      hello(heard);
      for (byte g = 0; g < 8; g++) flash(g, 5);
    }
    lastFrame = millis();
    for (byte s = 0; s < 10; s++) gesture(s);
    superCombo();
    resetCombo();
    updatePots();
    render();
  } else if (millis() - lastFrame > 1500) {
    linked = false;
    if (millis() - lastShow > 20) {
      lastShow = millis();
      idleAnim();
    }
  }
  if (!gridLoops()) sentTempo = 0;
  else if (sentTempo && millis() - tempoAt > 2000) sendTempo();
  for (byte i = 0; i < 8; i++) {
    if (recDue[i] && (int32_t)(millis() - recDue[i]) >= 0) {
      recDue[i] = 0;
      tapNote(i * 8 + N_REC);
    }
    if (actDue[i] && (int32_t)(millis() - actDue[i]) >= 0) {
      actDue[i] = 0;
      tapNote(i * 8 + actNote[i]);
    }
  }
  releaseNotes();
  MidiUSB.flush();
}
```

[New][`fl/device_LooperController.py`]
```python
# name=Looper Controller
# The brain of the looper menus: track, mic, bus and effect settings, SuperConfig
# editing and tempo. The box sends stick events; this script sends back what to
# show. Notes for Mobius are relayed through the box.
import json
import os
import time

import channels
import device
import general
import midi
import mixer
import plugins
import transport
import ui

TRACKS = ((18, 19, 20), (12, 13, 14))  # side 0 = mic, side 1 = track
TRACK_IN, TRACK_FX_IN, TRACK_OUT, MIC_OUT, MASTER = 10, 11, 15, 21, 0
UNITY = 0.8
TRIGGER_NAME, TRIGGER_NOTE = "Mobius Trigger", 60

# ---------- colours (index into the box's palette) ----------
OFF, WHITE, PURPLE, BLUE, CYAN, GREEN, LIME, YELLOW, ORANGE, RED, PINK, GREY, MAGENTA, AQUA = range(14)
SOLID, DIM, BLINK = 0, 1, 2

# ---------- track parameters ----------
P_SHOT, P_REV, P_AUTO, P_START, P_LEN, P_GRID, P_SYNC = range(7)
P_MAX = (1, 1, 4, 1, 9, 3, 1)
P_COL = (WHITE, PURPLE, RED, ORANGE, BLUE, YELLOW, GREEN)
M_EMPTY, M_REC, M_DUB, M_MUTE, M_PLAY, M_WAIT = range(6)

# ---------- track bus ----------
B_PLAY, B_AFTER, B_FREE, B_GHOST, B_METRO, B_LEVEL, B_FXQ, B_GRID, B_SRC, B_TEMPO, B_TAP = range(11)
B_DEF = (0, 0, 0, 0, 0, 127, 0, 3, 0, 120, 0)
B_MIN = (0, 0, 0, 0, 0, 0, 0, 0, 0, 30, 0)
B_MAX = (0, 1, 1, 1, 1, 127, 1, 3, 1, 285, 0)
B_COL = (LIME, YELLOW, ORANGE, BLUE, RED, GREEN, PURPLE, WHITE, CYAN, PINK, MAGENTA)
B_NAME = ("Play/Stop all", "After record", "Free Start", "Ghost record", "Metronome",
          "Level", "FX quantize", "Grid of all tracks", "Tempo source", "Tempo", "Tap tempo")

# ---------- SuperConfig ----------
S_MIN = (3, 5, 10, 0, 30, 1, 0, 10, 0, 0, 0, 0, 0, 0)
S_MAX = (100, 100, 100, 240, 100, 29, 100, 100, 100, 1, 1, 3, 1, 1)
S_STEP = (1, 1, 1, 1, 5, 1, 5, 5, 5, 1, 1, 1, 1, 1)
S_DEF = (10, 20, 30, 4, 75, 25, 10, 100, 10, 1, 0, 0, 0, 1)
S_PICK = 10

# ---------- effects ----------
ORDER = {"Delay": ("Preset", "Type", "Time", "Feedback", "Level", "Dry", "Wet"),
         "Reverb": ("Preset", "Type", "Size", "Time", "Decay", "Level", "Dry", "Wet")}
FX_COL = {"Bypass": WHITE, "Delay": PURPLE, "Reverb": BLUE, None: AQUA}
PARAM_COL = {"Preset": WHITE, "Type": PURPLE, "Size": PINK, "Time": RED, "Feedback": ORANGE,
             "Decay": ORANGE, "Level": YELLOW, "Dry": GREEN, "Wet": BLUE}
# parameters that snap to steps. Change "Type" to the number of types you use
STEPS = {"Preset": 8, "Type": 3}
WANTED = set(ORDER["Delay"] + ORDER["Reverb"] + ("Save",))


def track_defaults(i):
    return [1 if i == 6 else 0, 0, 0, 0, 0, 3, 1 if i == 7 else 0]


def folder():
    try:
        return os.path.dirname(os.path.abspath(__file__))
    except NameError:
        return os.path.join(os.path.expanduser("~"), "Documents", "Image-Line",
                            "FL Studio", "Settings", "Hardware", "LooperController")


STATE_FILE = os.path.join(folder(), "looper_state.json")
state = {"tracks": [track_defaults(i) for i in range(8)], "bus": list(B_DEF),
         "fx": {}, "presets": {}}
dirty_at = 0.0

mode = [M_EMPTY] * 8
cfg_on = False
super_on = False
cfg_param = 0
cfg_before = [track_defaults(i) for i in range(8)]
bus_before, bus_saved = list(B_DEF), list(B_DEF)
bus_param = 0
taps = []

sv = list(S_DEF)
sv_before = list(S_DEF)
super_sel = 0

chan = [0, 0]
config = [False, False]
plug_of = {}     # insert without effects -> selected plugin slot
param_of = {}    # (insert, slot) or (insert, kind) -> selected parameter
scans = {}       # (insert, slot) -> (kind, {name: index})
last_knob = {}
default, live, saved = {}, {}, {}
last_preset = {}

queue = []       # notes for Mobius: (channel from 0, note)
sent = {}        # last value sent to the box, per CC
last_report = last_relay = last_poll = 0.0
tempo_hi = 0
last_tempo = None


# ---------- storage ----------
def load_state():
    try:
        with open(STATE_FILE) as f:
            data = json.load(f)
        for key in state:
            if key in data:
                state[key] = data[key]
    except Exception as e:
        print("no saved state:", e)
    for t in state["tracks"]:
        t[P_REV] = 0


def changed():
    global dirty_at
    dirty_at = time.time()


def save_state():
    global dirty_at
    dirty_at = 0.0
    try:
        with open(STATE_FILE, "w") as f:
            json.dump(state, f)
    except Exception as e:
        print("could not save state:", e)


# ---------- talking to the box ----------
def raw(status, a, b):
    if device.isAssigned():
        device.midiOutMsg(status | (a << 8) | (b << 16))


def cc(n, v, force=False):
    if force or sent.get(n) != v:
        sent[n] = v
        raw(0xBE, n, v)


def send_sv(k):
    v = sv[k]
    raw(0xBE, 64 + k if v > 127 else k, v & 127)


def relay(channel, note):
    queue.append((channel, note))


def flash(group, colour, twice=False):
    raw(0xBE, 100 + group, colour | (16 if twice else 0))


# ---------- track settings ----------
def kind_of(i):  # 0 Grid, 1 Free, 2 One-shot
    t = state["tracks"][i]
    return 2 if t[P_SHOT] else 1 if t[P_SYNC] else 0


def relay_type(i):
    relay(8, i * 8 + kind_of(i))
    relay_grid(i)


def relay_grid(i):
    if kind_of(i) != 2:
        relay(3, i * 4 + state["tracks"][i][P_GRID])


def set_track(i, p, v):
    t = state["tracks"][i]
    v = max(0, min(P_MAX[p], v))
    if t[p] == v:
        return True
    if p in (P_SHOT, P_SYNC) and (mode[i] != M_EMPTY or (p == P_SYNC and t[P_SHOT])):
        return False
    if p == P_REV and mode[i] not in (M_DUB, M_MUTE, M_PLAY):
        return False
    t[p] = v
    if p in (P_SHOT, P_SYNC):
        relay_type(i)
    elif p == P_REV:
        relay(7, 8 + i)
    elif p == P_AUTO:
        relay(8, i * 8 + 3 + v)
    elif p == P_LEN:
        relay(2, i * 16 + v)
    elif p == P_GRID:
        relay_grid(i)
    changed()
    return True


def track_stick(i, d, hold):
    global cfg_param
    if d in (1, 2):
        if hold:  # groups start at 0 (play), 2 (record), 5 (time)
            g = 0 if cfg_param < 2 else 1 if cfg_param < 5 else 2
            cfg_param = (0, 2, 5)[(g + (1 if d == 2 else 2)) % 3]
        else:
            cfg_param = (cfg_param + (1 if d == 2 else -1)) % 7
        raw(0xBE, 26, P_COL[cfg_param])
        return
    right = d == 4
    p = cfg_param
    if hold:
        v = cfg_before[i][p] if right else track_defaults(i)[p]
    else:
        v = state["tracks"][i][p] + (1 if right else -1)
    if not set_track(i, p, v):
        flash(i, RED, True)


def ring_byte(i):
    p, v = cfg_param, state["tracks"][i][cfg_param]
    colour = P_COL[p]
    if p == P_SHOT:
        n = 4 if v else 0
    elif p == P_REV:
        n = 7 if v else 0
    elif p == P_AUTO:
        n = v
    elif p == P_START:
        n = 4 if v else 1
    elif p == P_SYNC:
        n = 1 if v else 4
    elif p == P_GRID:
        n, colour = 4, (WHITE, PURPLE, CYAN, GREEN)[v]
    else:
        n, colour = 4, v + 1
    return (n << 4) | colour


# ---------- tempo, ghost, level, metronome ----------
def set_tempo(millibpm):
    global last_tempo
    if millibpm == last_tempo:
        return
    last_tempo = millibpm
    print("tempo", millibpm / 1000)
    general.processRECEvent(midi.REC_Tempo, millibpm,
                            midi.REC_Control | midi.REC_UpdateControl)


def relay_tempo():
    n = state["bus"][B_TEMPO] - 30  # two notes: high and low nibble
    relay(9, n // 16)
    relay(9, 16 + n % 16)


def relay_source(i):
    relay(5, 16 + i * 2 + state["bus"][B_SRC])


def tempo_locked():
    return any(kind_of(i) == 0 and mode[i] not in (M_EMPTY, M_WAIT) for i in range(8))


def ghost(on):
    mixer.setRouteToLevel(MIC_OUT, MASTER, 0.0 if on else UNITY)
    mixer.afterRoutingChanged()


def bus_level(value):
    mixer.setTrackVolume(TRACK_OUT, value / 127 * UNITY)


def metronome(on):
    if bool(ui.isMetronomeEnabled()) != on:
        transport.globalTransport(midi.FPT_Metronome, 1)


# ---------- track bus ----------
def bus_set(p, v):
    bus = state["bus"]
    v = max(B_MIN[p], min(B_MAX[p], v))
    if bus[p] == v:
        return
    if p in (B_SRC, B_TEMPO) and tempo_locked():
        flash(9, RED, True)
        return
    bus[p] = v
    changed()
    if p == B_GHOST:
        ghost(bool(v))
    elif p == B_METRO:
        metronome(bool(v))
    elif p == B_LEVEL:
        bus_level(v)
    elif p == B_GRID:
        for i in range(8):
            state["tracks"][i][P_GRID] = v
            relay_grid(i)
    elif p == B_SRC:
        for i in range(8):
            relay_source(i)
        if v:
            set_tempo(bus[B_TEMPO] * 1000)
            relay_tempo()
    elif p == B_TEMPO:
        set_tempo(v * 1000)
        relay_tempo()
        bus_set(B_SRC, 1)  # choosing a tempo means: use it


def tap():
    now = time.time()
    if taps and now - taps[-1] > 2.0:
        taps.clear()
    taps.append(now)
    del taps[:-4]
    flash(9, MAGENTA)
    if len(taps) > 1:
        bus_set(B_TEMPO, round(60 * (len(taps) - 1) / (taps[-1] - taps[0])))


def bus_stick(d, hold):
    global bus_param
    bus, p = state["bus"], bus_param
    if hold:
        if d in (3, 4) and p not in (B_PLAY, B_TAP):
            bus_set(p, B_DEF[p] if d == 3 else bus_before[p] if config[1] else bus_saved[p])
    elif d == 5:
        config[1] = not config[1]
        (bus_before if config[1] else bus_saved)[:] = bus
    elif d in (1, 2):
        bus_param = (p + (1 if d == 2 else -1)) % len(B_DEF)
        ui.setHintMsg("Track bus: " + B_NAME[bus_param])
    elif p == B_PLAY:  # left = mute all, right = unmute all
        raw(0xBE, 35, 1 if d == 4 else 0)
        flash(9, LIME if d == 4 else BLUE)
    elif p == B_TAP and d == 4:
        tap()
    elif config[1] and p != B_TAP:
        step = 6 if p == B_LEVEL else 1
        bus_set(p, bus[p] + (step if d == 4 else -step))
    else:
        chan[1] = 2 if d == 3 else 0


def bus_knob(old, v):
    p = bus_param
    if p in (B_PLAY, B_TAP):
        return

    def scale(x):
        if p == B_LEVEL:
            return x
        if p == B_TEMPO:
            return 53 + x
        return x * (B_MAX[p] + 1) // 128

    cur = state["bus"][p]
    if sv[S_PICK] and abs(scale(v) - cur) > 2 and (scale(old) - cur) * (scale(v) - cur) > 0:
        return
    bus_set(p, scale(v))


# ---------- effects ----------
def used_slots(track):
    return [s for s in range(10) if plugins.isValid(track, s)]


def scan(track, slot):
    if (track, slot) not in scans:
        names = {}
        for p in range(min(plugins.getParamCount(track, slot), 4096)):
            name = plugins.getParamName(p, track, slot)
            if name in WANTED and name not in names:
                names[name] = p
        kind = "Reverb" if "Decay" in names else "Delay" if "Feedback" in names else None
        scans[(track, slot)] = (kind, names)
        print("insert", track, "slot", slot + 1, plugins.getPluginName(track, slot), kind, names)
    return scans[(track, slot)]


def effects(track):  # {kind: slot}
    found = {}
    for slot in used_slots(track):
        kind = scan(track, slot)[0]
        if kind:
            found[kind] = slot
    return found


def choice(track):
    c = state["fx"].get(str(track), "Bypass")
    return c if c == "Bypass" or c in effects(track) else "Bypass"


def set_enabled(track, slot, on):
    event_id = mixer.getTrackPluginId(track, slot) + midi.REC_Plug_Mute
    general.processRECEvent(event_id, 1 if on else 0,
                            midi.REC_UpdateValue | midi.REC_UpdateControl)


def apply_choice(track):
    for kind, slot in effects(track).items():
        set_enabled(track, slot, kind == choice(track))


def step_param(track, slot, start, step):
    count = min(plugins.getParamCount(track, slot), 4096)
    for i in range(1, count + 1):
        p = (start + step * i) % count
        if plugins.getParamName(p, track, slot):
            return p
    return None


def current(side):
    """insert, plugin slot, effect kind, parameter name, parameter index"""
    track = TRACKS[side][min(chan[side], 2)]
    if effects(track):
        kind = choice(track)
        if kind == "Bypass":
            return track, None, kind, None, None
        slot = effects(track)[kind]
        names = scan(track, slot)[1]
        order = [n for n in ORDER[kind] if n in names]
        name = order[param_of.get((track, kind), 0) % len(order)]
        return track, slot, kind, name, names[name]
    slots = used_slots(track)
    if not slots:
        return track, None, None, None, None
    if plug_of.get(track) not in slots:
        plug_of[track] = slots[0]
    slot = plug_of[track]
    if (track, slot) not in param_of:
        param_of[(track, slot)] = step_param(track, slot, -1, 1)
    p = param_of[(track, slot)]
    name = None if p is None else plugins.getParamName(p, track, slot)
    return track, slot, None, name, p


def get(track, slot, p):
    return plugins.getParamValue(p, track, slot)


def touch(track, slot, p):  # call before changing a parameter
    key = (track, slot, p)
    value = get(track, slot, p)
    default.setdefault(key, value)
    live.setdefault(key, value)
    saved.setdefault(key, value)
    return key


def enter_config(side):
    for key in [k for k in live if k[0] in TRACKS[side]]:
        del live[key]
    for track in TRACKS[side]:
        for kind, slot in effects(track).items():
            for name, p in scan(track, slot)[1].items():
                if name != "Save":
                    touch(track, slot, p)


def leave_config(side):
    for key in default:
        track, slot, p = key
        if track in TRACKS[side] and plugins.isValid(track, slot):
            saved[key] = get(track, slot, p)


def preset_index(value):
    return round(value * (STEPS["Preset"] - 1))


def load_preset(track, slot):
    kind, names = scan(track, slot)
    index = preset_index(get(track, slot, names["Preset"]))
    last_preset[(track, slot)] = index
    data = state["presets"].get(kind, {}).get(str(index), {})
    for name, value in data.items():
        if name in names:
            touch(track, slot, names[name])
            plugins.setParamValue(value, names[name], track, slot)


def set_value(track, slot, name, p, value):
    value = max(0.0, min(1.0, value))
    if name in STEPS:
        value = round(value * (STEPS[name] - 1)) / (STEPS[name] - 1)
    touch(track, slot, p)
    plugins.setParamValue(value, p, track, slot)
    if name == "Preset":
        load_preset(track, slot)


def reset_param(side, previous):
    track, slot, kind, name, p = current(side)
    if p is None or slot is None:
        return
    table = (live if config[side] else saved) if previous else default
    keys = [touch(track, slot, p)]
    if previous and name == "Preset":  # previous preset: restore every value
        keys = [k for k in table if k[0] == track and k[1] == slot]
    for key in keys:
        plugins.setParamValue(table[key], key[2], track, slot)


def fx_stick(side, d, hold):
    track, slot, kind, name, p = current(side)
    if hold:
        if d in (3, 4):
            reset_param(side, d == 4)
        return
    if d == 5:
        config[side] = not config[side]
        if config[side]:
            scans.clear()
            enter_config(side)
        else:
            leave_config(side)
    elif d in (1, 2):
        step = 1 if d == 2 else -1
        if config[side]:
            if kind in ORDER:
                param_of[(track, kind)] = param_of.get((track, kind), 0) + step
            elif p is not None:
                param_of[(track, slot)] = step_param(track, slot, p, step)
        elif effects(track):
            names = ["Bypass"] + [k for k in ("Delay", "Reverb") if k in effects(track)]
            state["fx"][str(track)] = names[(names.index(choice(track)) + step) % len(names)]
            apply_choice(track)
            changed()
        else:
            slots = used_slots(track)
            if slots:
                plug_of[track] = slots[(slots.index(slot) + step) % len(slots)]
    elif not config[side]:
        chan[side] = (chan[side] + (1 if d == 4 else -1)) % (4 if side else 3)
    elif kind in ORDER:  # left = less, right = more
        if p is not None:
            amount = 1.0 / (STEPS[name] - 1) if name in STEPS else 0.02
            set_value(track, slot, name, p, get(track, slot, p) + (amount if d == 4 else -amount))
    elif slot is not None:  # any other plugin: left = off, right = on
        set_enabled(track, slot, d == 4)
        flash(8 + side, ORANGE if d == 4 else WHITE)


def big_knob(side, old, value):
    if side == 1 and chan[1] == 3:
        bus_knob(old, value)
        return
    track, slot, kind, name, p = current(side)
    if slot is None or p is None:
        return
    cur = get(track, slot, p) * 127
    if sv[S_PICK] and abs(value - cur) > 3 and (old - cur) * (value - cur) > 0:
        return
    set_value(track, slot, name, p, value / 127)


def wet_knob(side, j, value):
    track = TRACKS[side][j]
    if not effects(track) or choice(track) == "Bypass":
        return
    slot = effects(track)[choice(track)]
    names = scan(track, slot)[1]
    if "Wet" in names:
        set_value(track, slot, "Wet", names["Wet"], value / 127)


def poll_effects():  # preset changed in FL, or Save ticked
    for side in (0, 1):
        for track in TRACKS[side]:
            for kind, slot in effects(track).items():
                names = scan(track, slot)[1]
                if "Preset" not in names:
                    continue
                index = preset_index(get(track, slot, names["Preset"]))
                if "Save" in names and get(track, slot, names["Save"]) > 0.5:
                    state["presets"].setdefault(kind, {})[str(index)] = {
                        n: get(track, slot, names[n]) for n in ORDER[kind]
                        if n in names and n != "Preset"}
                    plugins.setParamValue(0.0, names["Save"], track, slot)
                    last_preset[(track, slot)] = index
                    save_state()
                    flash(8 + side, GREEN)
                    print("saved", kind, "preset", index + 1)
                elif last_preset.setdefault((track, slot), index) != index:
                    load_preset(track, slot)


# ---------- SuperConfig ----------
def set_s(k, v):
    v = max(S_MIN[k], min(S_MAX[k], v))
    if sv[k] != v:
        sv[k] = v
        send_sv(k)


def super_stick(d, hold):
    global super_sel
    if d in (1, 2):
        if hold:
            g = 0 if super_sel < 4 else 1 if super_sel < 7 else 2 if super_sel < 10 else 3
            super_sel = (0, 4, 7, 10)[(g + (1 if d == 2 else 3)) % 4]
        else:
            super_sel = (super_sel + (1 if d == 2 else -1)) % len(sv)
    elif hold:
        set_s(super_sel, S_DEF[super_sel] if d == 3 else sv_before[super_sel])
    else:
        set_s(super_sel, sv[super_sel] + (S_STEP[super_sel] if d == 4 else -S_STEP[super_sel]))


def super_knob(old, value):
    k = super_sel
    n = (S_MAX[k] - S_MIN[k]) // S_STEP[k] + 1

    def scale(x):
        return S_MIN[k] + x * n // 128 * S_STEP[k]

    if sv[S_PICK] and (scale(old) - sv[k]) * (scale(value) - sv[k]) > 0:
        return
    set_s(k, scale(value))


# ---------- what the box shows ----------
def bar(value, colour):  # three small LEDs, value 0..1
    n = int(value * 3 + 0.5)
    return [colour | ((SOLID if j < n else DIM) << 4) for j in range(3)]


def side_leds(side):
    if side == 1 and chan[1] == 3:
        p = bus_param
        colour = B_COL[p]
        span = (180 - 53) if p == B_TEMPO else max(1, B_MAX[p] - B_MIN[p])
        low = 53 if p == B_TEMPO else B_MIN[p]
        value = max(0.0, min(1.0, (state["bus"][p] - low) / span))
        return bar(value, colour) + [WHITE, colour | ((BLINK if config[1] else SOLID) << 4)]
    track, slot, kind, name, p = current(side)
    effect = FX_COL.get(kind, AQUA)
    param = PARAM_COL.get(name, AQUA)
    if config[side] and p is not None and slot is not None:
        value = get(track, slot, p)
        if name in STEPS:
            small = [(round(value * (STEPS[name] - 1)) % 10) + 1] * 3
        else:
            small = bar(value, param)
        return small + [effect, param | (BLINK << 4)]
    small = []
    for j in range(3):
        t = TRACKS[side][j]
        colour = FX_COL[choice(t)] if effects(t) else AQUA
        small.append(colour | ((SOLID if j == chan[side] else DIM) << 4))
    return small + [effect, (MAGENTA | (BLINK << 4)) if config[side] else GREY]


def refresh(force=False):
    bus = state["bus"]
    for i in range(8):
        t = state["tracks"][i]
        cc(16 + i, kind_of(i) | (t[P_START] << 2) | (t[P_GRID] << 3), force)
        cc(40 + i, ring_byte(i), force)
    cc(24, bus[B_FREE] | (bus[B_AFTER] << 1) | (bus[B_GHOST] << 2) | (bus[B_FXQ] << 3), force)
    cc(25, super_sel, force)
    cc(27, (sv[super_sel] - S_MIN[super_sel]) * 32 // (S_MAX[super_sel] - S_MIN[super_sel]), force)
    for side in (0, 1):
        for j, v in enumerate(side_leds(side)):
            cc(54 + side * 5 + j, v, force)


def resync():  # Mobius has just started: give it every setting
    queue.clear()
    for i in range(8):
        relay_type(i)
        relay(8, i * 8 + 3 + state["tracks"][i][P_AUTO])
        relay(2, i * 16 + state["tracks"][i][P_LEN])
        relay_source(i)
        state["tracks"][i][P_REV] = 0
    bus = state["bus"]
    if bus[B_SRC] and not tempo_locked():
        set_tempo(bus[B_TEMPO] * 1000)
        relay_tempo()
    ghost(bool(bus[B_GHOST]))
    if bus[B_METRO]:
        metronome(True)
    if bus[B_LEVEL] != B_DEF[B_LEVEL]:
        bus_level(bus[B_LEVEL])
    for side in (0, 1):
        for track in TRACKS[side]:
            apply_choice(track)


def reset_all():  # every track, mic and bus value. Not SuperConfig, not the loops
    for i in range(8):
        for p in range(7):
            set_track(i, p, track_defaults(i)[p])
    if not tempo_locked():
        state["bus"][B_TEMPO] = B_DEF[B_TEMPO]
    for p in (B_AFTER, B_FREE, B_GHOST, B_METRO, B_LEVEL, B_FXQ, B_GRID, B_SRC):
        bus_set(p, B_DEF[p])
    for (track, slot, p), value in default.items():
        if plugins.isValid(track, slot):
            plugins.setParamValue(value, p, track, slot)
    changed()


# ---------- FL callbacks ----------
def OnInit():
    load_state()
    sent.clear()
    raw(0xBE, 99, 1)  # ask the box to introduce itself


def OnDeInit():
    save_state()


def OnProjectLoad(status):
    scans.clear()


def OnIdle():
    global last_report, last_relay, last_poll
    now = time.time()
    if queue and now - last_relay >= 0.025:
        last_relay = now
        channel, note = queue.pop(0)
        raw(0x9E, note, channel)
    if now - last_poll >= 0.2:
        last_poll = now
        poll_effects()
        refresh()
        if dirty_at and now - dirty_at > 1.0:
            save_state()
    if now - last_report >= 0.1:  # ask Mobius for the LED data
        last_report = now
        for i in range(channels.channelCount(True)):
            if channels.getChannelName(i, True) == TRIGGER_NAME:
                channels.midiNoteOn(i, TRIGGER_NOTE, 0)
                channels.midiNoteOn(i, TRIGGER_NOTE, 100)
                return


def OnMidiMsg(event):
    if event.midiId in (0x80, 0x90) and event.midiChan in (0, 2, 3, 5, 6, 7, 8, 9):
        event.handled = True
        return
    if event.midiId != 0xB0 or event.midiChan != 1:
        return
    if 28 <= event.data1 <= 35:  # sliders stay free for FL's own links
        return
    event.handled = True
    handle(event.data1, event.data2)
    refresh()


def handle(n, v):
    global tempo_hi, cfg_on, super_on
    if n < 14 or 64 <= n < 78:  # SuperConfig values stored on the box
        if n < 14:
            sv[n] = v
        else:
            sv[n - 64] = v + 128
    elif n == 80:
        tempo_hi = v
    elif n == 81:  # Mobius tempo: (bpm - 60) * 100
        millibpm = 60000 + (tempo_hi * 128 + v) * 10
        state["bus"][B_TEMPO] = round(millibpm / 1000)
        set_tempo(millibpm)
    elif n == 82:
        transport.stop()
        transport.start()
    elif 20 <= n <= 27:
        old = last_knob.get(n)
        last_knob[n] = v
        if old is None:
            return
        if n == 20 and super_on:
            super_knob(old, v)
        elif n in (20, 21):
            big_knob(n - 20, old, v)
        else:
            wet_knob((n - 22) // 3, (n - 22) % 3, v)
    elif 50 <= n <= 57:
        track, on = n - 49, v > 0
        mixer.setRouteToLevel(track, TRACK_IN, 0.0 if on else UNITY)
        mixer.setRouteToLevel(track, TRACK_FX_IN, UNITY if on else 0.0)
        mixer.afterRoutingChanged()
    elif 90 <= n <= 97:
        mode[n - 90] = v
        if v == M_EMPTY:
            state["tracks"][n - 90][P_REV] = 0
    elif 100 <= n <= 109:
        s, d, hold = n - 100, v & 7, bool(v & 8)
        if s < 8:
            track_stick(s, d, hold)
        elif super_on:
            super_stick(d, hold)
        elif s == 9 and hold and d in (1, 2):
            raw(0xBE, 35, 1 if d == 1 else 0)  # start / stop all
        elif s == 9 and chan[1] == 3:
            bus_stick(d, hold)
        else:
            fx_stick(s - 8, d, hold)
    elif n == 110:
        was_cfg, was_super = cfg_on, super_on
        cfg_on, super_on = bool(v & 1), bool(v & 2)
        if cfg_on and not was_cfg:
            cfg_before[:] = [list(t) for t in state["tracks"]]
            raw(0xBE, 26, P_COL[cfg_param])
        if super_on and not was_super:
            sv_before[:] = sv
    elif n == 111:
        sent.clear()
        if v:
            resync()
    elif n == 112:
        reset_all()
```

[New][`upload.ps1`]
```powershell
# Builds and uploads a sketch with arduino-cli.
#   upload.ps1 brain           = LED board (USB)
#   upload.ps1 brain -Replug   = LED board, when it refuses to restart by itself
#   upload.ps1 input           = input board (serial adapter, through flash_serial.ps1)
param(
  [Parameter(Mandatory)][ValidateSet("brain", "input")][string]$Board,
  [string]$Port,
  [switch]$CompileOnly,
  [switch]$Replug)
$ErrorActionPreference = "Stop"
$fqbn = "arduino:avr:leonardo"   # both boards are 5 V 16 MHz ATmega32U4. Never change this.
$name = @{ brain = "looper_brain"; input = "input_board" }[$Board]
$sketch = Join-Path $PSScriptRoot "firmware\$name"
$out = Join-Path $PSScriptRoot "build\$name"

# without this call the input board cannot be restarted from the PC
if ($Board -eq "input" -and -not (Select-String -Path (Join-Path $sketch "$name.ino") -Pattern '^\s*checkBoot\(\);' -Quiet)) {
  throw "checkBoot() is missing from the loop. Nothing uploaded."
}

arduino-cli compile -b $fqbn --output-dir $out $sketch
if ($LASTEXITCODE) { throw "Compile failed. Nothing uploaded." }
if ($CompileOnly) { "Compiled only. No board was touched."; exit }

if (Get-Process FL64, "Arduino IDE" -ErrorAction SilentlyContinue) { throw "Close FL Studio and Arduino IDE first" }

function Get-Ports { @([System.IO.Ports.SerialPort]::GetPortNames()) }

function Wait-NewPort($before, $ms) {
  $end = (Get-Date).AddMilliseconds($ms)
  while ((Get-Date) -lt $end) {
    $new = @(Get-Ports | Where-Object { $before -notcontains $_ })
    if ($new.Count) { return $new[0] }
    Start-Sleep -Milliseconds 50
  }
}

function Find-Port {
  # brain = the port seen as a Leonardo. input = the USB port with no board name.
  $list = arduino-cli board list --format json | Out-String | ConvertFrom-Json
  $found = @($list.detected_ports | Where-Object {
      $_.port.properties.vid -and $(
        if ($Board -eq "brain") { $_.matching_boards.fqbn -contains $fqbn }
        else { -not $_.matching_boards })
    } | ForEach-Object { $_.port.address })
  if ($Port) { $found = @($found | Where-Object { $_ -eq $Port }) }
  if ($found.Count -ne 1) {
    throw "Need exactly one port for '$Board', found: $($found -join ', '). Nothing uploaded."
  }
  return $found[0]
}

if ($Board -eq "input") {
  $p = Find-Port
  "Uploading $name to $p"
  & (Join-Path $PSScriptRoot "flash_serial.ps1") -Port $p -App (Join-Path $out "$name.ino.hex")
  exit
}

$avrdude = Get-ChildItem "$env:LOCALAPPDATA\Arduino15\packages\arduino\tools\avrdude" -Recurse -Filter avrdude.exe |
  Select-Object -Last 1
if (-not $avrdude) { throw "avrdude.exe not found. Nothing uploaded." }
$conf = Join-Path $avrdude.Directory.Parent.FullName "etc\avrdude.conf"
$hex = Join-Path $out "$name.ino.hex"

if ($Replug) {
  Read-Host "Unplug the box's USB cable, then press Enter"
  $without = Get-Ports
  "Now plug it in (60 s)..."
  $p = Wait-NewPort $without 60000
  if (-not $p) { throw "No board appeared. Nothing uploaded." }
} else {
  $p = Find-Port
}
$before = Get-Ports
$boot = $null

function Open-Touch($baud, $text) {
  for ($try = 0; $try -lt 20; $try++) {
    try {
      $s = New-Object System.IO.Ports.SerialPort $p, $baud
      $s.DtrEnable = $true
      $s.Open()
      if ($text) { $s.Write($text); Start-Sleep -Milliseconds 100 }
      else { $s.DtrEnable = $false }
      $s.Close()
      return
    } catch { Start-Sleep -Milliseconds 50 }
  }
}

if (-not $Replug) {   # new firmware restarts itself on request
  Open-Touch 115200 "BOOT!"
  $boot = Wait-NewPort $before 2500
}
if (-not $boot) {     # old firmware: the usual 1200 baud touch
  Open-Touch 1200 $null
  $boot = Wait-NewPort $before 4000
}
if (-not $boot) {
  throw "The board did not enter its bootloader. Nothing was changed. Try: upload.ps1 brain -Replug"
}
"Bootloader on $boot. Do not unplug."
Start-Sleep -Milliseconds 300
& $avrdude.FullName -C $conf -patmega32u4 -cavr109 -P $boot -b57600 -D "-Uflash:w:${hex}:i"
if ($LASTEXITCODE) { throw "Upload failed" }
"Uploaded."
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
$settings["P7Then1"] =
```
```powershell
$settings["P7Src0"] = "speedBendRange = 1"   # tempo source: first loop
$settings["P7Src1"] = "speedBendRange = 2"   # tempo source: set by hand
for ($n = 0; $n -le 15; $n++) {   # tempo = 30 + high * 16 + low, sent as two notes
  $settings["P7TH$n"] = "pitchStepRange = $($n + 1)"
  $settings["P7TL$n"] = "var t = pitchStepRange * 16`nt = t + $(14 + $n)`ntransportTempo = t"
}
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
$settings["P7Tempo100"] = "transportTempo = 100"   # probe for the next phase (Y key)
```
```powershell
# tempo source and tempo scripts are above
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
Set-Binding 64 "TransportStop"
```
```powershell
for ($n = 0; $n -le 15; $n++) {
  Set-Binding $n "P7TH$n" 1 10
  Set-Binding (16 + $n) "P7TL$n" 1 10
}
for ($t = 0; $t -lt 8; $t++) {
  Set-Binding (16 + $t * 2) "P7Src0" ($t + 1) 6
  Set-Binding (17 + $t * 2) "P7Src1" ($t + 1) 6
}
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
if (-not $base.SelectSingleNode("Binding[@trigger='key'][@value='89']")) {
  $b = $system.CreateElement("Binding")   # Y key = tempo probe
  $b.SetAttribute("symbol", "P7Tempo100")
  $b.SetAttribute("trigger", "key")
  $b.SetAttribute("value", "89")
  [void]$base.AppendChild($b)
}
```
```powershell
# the old Y key tempo probe is gone
foreach ($b in @($base.SelectNodes("Binding[@symbol='P7Tempo100']"))) { [void]$base.RemoveChild($b) }
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
SelectNodes("File[@name='P7Report']")
```
```powershell
foreach ($e in @($files.SelectNodes("File[@name='P7Tempo100']"))) { [void]$files.RemoveChild($e) }
Remove-Item (Join-Path $Mobius "scripts\P7Tempo100.msl") -ErrorAction SilentlyContinue
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```
var lead = 0
if kind == 1 and total == mine { lead = 1 }
```
```
var lead = 0
if kind == 1 and total == mine { lead = 1 }
// speedBendRange 2 = tempo was set by hand: the first loop follows it
var handset = 0
if lead == 1 and speedBendRange == 2 {
  lead = 0
  handset = 1
}
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```
  if loose == 1 { recordUnit = "none" }
  else { recordUnit = "beat" }
  Record
```
```
  if loose == 1 { recordUnit = "none" }
  else { recordUnit = "beat" }
  if handset == 1 {
    // start the Mobius transport and FL together
    TransportStart
    MidiOut("control" 15 21 127)
  }
  Record
```

[New][`README.md`]
`````markdown
# 🎛️ DIY Looper Station

An RC-505-style looper: **8 tracks**, mic and track effects, **42 RGB LEDs**.
Mobius does the looping inside FL Studio.

```
[BIG KNOB L]                                              [BIG KNOB R]
 (MIC STICK) [knob][knob][knob]          [knob][knob][knob] (BUS STICK)
   slider   slider   slider   slider   slider   slider   slider   slider
   ring     ring     ring     ring     ring     ring     ring     ring
   stick 1  stick 2  stick 3  stick 4  stick 5  stick 6  stick 7  stick 8
```

## 1. 🔧 Setup

You need Windows 11 (24H2 or later), FL Studio, Mobius 3 **build 47**, Python,
`arduino-cli` with the AVR core, **FastLED**, **MIDIUSB**, the box and its
serial adapter.

> ⚠️ The box is glued shut. Upload only with `upload.ps1`, after a successful
> compile. Never add a second 5 V source. Never unplug during an upload.

FL Studio closed, PowerShell in the project folder:
```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```
If the upload says the board did not enter its bootloader, add `-Replug`.

### In FL Studio
1. **F10** (MIDI settings). Input **Arduino Leonardo**: controller type
   **Looper Controller**. Output **Arduino Leonardo**: **Send master sync** on.
   Give input and output the **same Port number** (for example 20), or the box
   cannot hear the script. External clock sync: none.
2. A **MIDI Out** channel named exactly `Mobius Trigger` (port 10, into Mobius).
3. Mobius **Configuration > Plugin Ports**: 1 input, 8 outputs.
4. Mixer (**F9**):

| Insert | Name | Sends to |
|---|---|---|
| 1-8 | Track 1-8 | 10 and 11 |
| 9 | Mobius | Tracks |
| 10 | Track In | 15 |
| 11 | Track FX In | 12 |
| 12-14 | Track FX 1-3 | next one, 14 to 15 |
| 15 | Track Out (Bus Level) | Master |
| 16 | Mic | 17 |
| 17 | Mic In | 18 |
| 18-20 | Mic FX 1-3 | next one, 20 to 21 |
| 21 | Mic Out | Master and Mobius |

5. Effects: see `docs/Patcher.Config.md`.

## 2. 🎵 Normal mode

Everywhere: **Left = back / off / stop, Right = forward / on / start.**

### Track sticks
| Gesture | Normal track | One-shot track |
|---|---|---|
| Up (half travel) | Record → stop → overdub on/off | Record → stop → play once. Playing: restart |
| Down | Mute / unmute. Empty: arm a muted record | Stop |
| Left / Right | Undo / redo | Same |
| Hold Left / Right | Halve / double | Same |
| Push | Effects on / off | Same |
| Hold Push | Track config | Same |
| Hold Down | Clear this track | Same |
| Keep holding Down | Clear all | Same |

### Big sticks
| Gesture | Mic stick (left) | Bus stick (right) |
|---|---|---|
| Left / Right | Slot 1-3 | Slot 1-3, then Track Bus |
| Up / Down | Bypass, Delay, Reverb | Same (Track Bus: setting) |
| Push | Config on/off | Same |
| Hold Left / Right | Default / value from last config | Same |
| Hold Up / Down | - | Start all / stop all |

- Big knob: the selected parameter (or bus setting).
- Small knobs: **Wet** of their slot's effect.
- **Push both big sticks for 5 s:** all track, mic and bus values go back to
  default. Loops and SuperConfig are kept.

## 3. ⚙️ Config

### Track config (hold Push on a track stick)
Up / Down picks the parameter, Left / Right changes that track, Hold Up / Down
jumps groups, Hold Left = default, Hold Right = value from entry. Push any
track stick to leave.

| Group | Parameter | Values (default first) | Colour | Note |
|---|---|---|---|---|
| Play | One-shot | Off, On (track 7: On) | White | Empty track only |
| Play | Reverse | Off, On | Purple | Needs a loop |
| Record | Auto record | Off, 1-4 | Red | |
| Record | Start | Beat, Bar | Orange | First loop ignores it |
| Record | Length | Auto, 1/8 ... 32 | Value colour | Not with auto record |
| Time | Grid | Loop, Off, Subcycle, Cycle | Value colour | Overdub only |
| Time | Sync | Grid, Free (track 8: Free) | Green | Empty track only |

### Effect config (push a big stick)
Up / Down picks the parameter, Left / Right or the big knob changes it, Push
leaves. Hold Left = default, Hold Right = value from entry (on Preset: every
value from entry).

### Track Bus (bus stick, 4th slot)
Up / Down picks the setting. Push enters config, where Left / Right changes it.
The right big knob always works.

| Setting | Values | Colour | Note |
|---|---|---|---|
| Play/Stop all | Left mute all, Right unmute all | Lime | No config needed |
| After record | Play, Overdub | Yellow | |
| Free Start | Off, On | Orange | |
| Ghost record | Off, On | Blue | |
| Metronome | Off, On | Red | |
| Level | insert 15, up to 0 dB | Green | |
| FX quantize | Off, On | Purple | |
| Grid of all tracks | Off, Subcycle, Cycle, Loop | White | |
| Tempo source | First loop, Set | Cyan | No Grid loops |
| Tempo | 30-285 (knob 53-180) | Pink | No Grid loops; selects Set |
| Tap tempo | Right taps (2 or more) | Magenta | No config needed |

Playing and muted-by-you: Play/Stop all never changes a track that is already
in the wanted state, but Right unmutes **every** muted normal track.

## 4. 🛠️ SuperConfig

Hold mic stick Left and bus stick Right together (3 s). Mic stick Up / Down
picks, Left / Right changes, Hold Up / Down jumps groups, Hold Left = default,
Hold Right = value from entry. Left big knob sets the value. Push either big
stick to save and leave.

| # | Setting | Range | Default |
|---|---|---|---|
| 1 | Hold time | 0.3 to 10 s | 1 s |
| 2 | Super hold time | 0.5 to 10 s | 2 s |
| 3 | SuperConfig hold time | 1 to 10 s | 3 s |
| 4 | Idle after | 0 (never) to 60 min | 60 s |
| 5 | Stick press | 30 to 100 | 75 |
| 6 | Stick release | 1 to 29 | 25 |
| 7 | Knob deadzone | 0 to 100 | 10 |
| 8 | Brightness | 10 to 100 | 100 |
| 9 | Idle brightness | 0 to 100 | 10 |
| 10 | Intro animation | Off, On | On |
| 11 | Knob pickup | Off, On | Off |
| 12 | Ring ease | Off, Low, Mid, High | Off |
| 13 | Ring tempo flash | Off, On | Off |
| 14 | Stick tempo flash | Off, On | On |

## 5. 💡 Lights

| Ring | Meaning |
|---|---|
| Slow breathing red | First recording |
| Red / green / yellow / blue filling | Record / play / overdub / muted |
| Red dot moving | Waiting for sound or beat |
| Dim blue | Empty, muted record armed |
| LEDs 1+4 breathing dim red / blue | Empty one-shot / one-shot ready |

Small LEDs: effect per slot (white bypass, purple delay, blue reverb), the
selected one bright. In config and on the Track Bus they show the value.

## 6. 🩺 Problems
| Problem | Check |
|---|---|
| Swinging light | `%LOCALAPPDATA%\LooperBridge.log` |
| Config menus do nothing | Same port number on FL input and output; View > Script output |
| LEDs don't follow Mobius | The `Mobius Trigger` channel |
| Upload fails | `upload.ps1 brain -Replug` |
| Mobius errors / freeze | `tracelog.txt` in `%LOCALAPPDATA%\Circular Labs\Mobius`; restart FL |
`````

[New][`PROJECT.md`]
`````markdown
# DIY RC-505-style looper controller

State as of 1 January 2027. Mobius **build 47**, phase **7an** (not compiled,
not tested). 7am was never uploaded. Read this and `docs/phase7.md` first.

## 1. Goal
A home-built looper like a BOSS RC-505: Mobius 3 (VST in FL Studio), 8 tracks,
mic and track effects in FL, 42 RGB LEDs. The first loop (or a tempo set by
hand) leads; FL follows.

## 2. How to work with me
- Explain menu steps from the beginning. Don't guess menu names or APIs.
- Do what I asked. Test one thing at a time, with a clear check.
- Say whether code has been tested.
- Don't spend tokens on things that aren't needed. No memory, no tasks, don't
  run commands just to read files.
- Loop length rules belong in Mobius scripts.
- Upload with `upload.ps1`. **Never risk a board.** The box is glued shut.
- Old patches are moved to `Patches_Backup/`.
- `MobiusAppDataFolderMirror/` is a copy of the live folder. Don't patch it.
- Don't remove features to work around the freeze without asking.
- Never edit `symbols.xml`, `static.xml` or `help.xml`.
- Update `README.md` with every change in behaviour.

## 3. Architecture
```
controls -> Pro Micro #1 --serial adapter--> PC bridge --USB serial--> Pro Micro #2
Pro Micro #2 <--USB MIDI--> FL script (menus, settings, effects, tempo)
Pro Micro #2 --USB MIDI--> Mobius (actions, and notes the FL script asks for)
Pro Micro #2 <--USB MIDI-- Mobius state and tempo, FL clock
Pro Micro #2 --pin 6-----> 42 LEDs
```
- The box does: gestures, time-critical track actions, LED animation. It stores
  only SuperConfig values.
- The FL script does: all menus and values (including SuperConfig editing),
  effects, presets, tempo. It saves `looper_state.json` next to itself.

## 4. Files
| Path | Purpose |
|---|---|
| `firmware/looper_brain/` | #2 |
| `firmware/input_board/` | #1: scans controls |
| `bridge/` | Temporary: passes #1 data to #2 while FL runs; installer |
| `fl/device_LooperController.py` | Menus and settings |
| `mobius/` | Scripts, SimFeedback, `apply_settings.ps1` |
| `docs/` | `phase7.md` (decisions), `Patcher.Config.md` |
| `upload.ps1`, `flash_serial.ps1`, `bootloader/` | Upload |
| `programmer/`, `flash_isp.ps1`, `dump/` | ISP recovery of #1 |
| `Developer.Message.md`, `crash_tracelog.txt` | Kept until the crash is fixed |

## 5. Status
- **Confirmed (up to 7al):** LEDs, controls, upload to #1, 8 tracks, audio, FL
  follows Mobius tempo, recording, ring fill, stop then overdub, halve / undo.
- **Untested (7ak-7an):** config modes, SuperConfig, track bus, FL-side menus,
  effects and presets, tempo set / tap, reset all, new upload method.
- **Not built:** move mode, bus compressor, metronome level, length rounding
  modes, action grid in bars, stick-LED "just changed" blink, visualizer.
- **Known:** Mobius 47 freezes at times (parked). `Move` assumes a 256 buffer.
- **#2 RAM:** 2002 bytes caused upload trouble (likely: old bootloaders keep
  their restart key at 0x0800, inside a sketch bigger than 1792 bytes). Keep
  globals under about 1700, and keep the `BOOT!` handler.

## 6. Hardware
2 big knobs, 6 small knobs, 8 sliders, 10 4-way sticks with push, 42 LEDs.
Ring n = LEDs 4n-3 to 4n (lower left, top left, top right, lower right). Top
row: 42 big knob L, 41 mic stick, 40-38 knobs, 37-35 knobs, 34 bus stick,
33 big knob R.
- #1: ATmega32U4, no USB port. Mux select 2-5, A0 track sticks, A2 big sticks,
  A1 knobs and sliders, pin 6 pushes. Powered only by the serial adapter.
- #2: LED data pin 6, strip on its own 5 V 2 A supply (limit 1800 mA).
- Keep `checkBoot()` on #1. A crashing sketch on #2 may need the box opened.

## 7. MIDI
| Direction | Channel | Message |
|---|---|---|
| To Mobius | 1 | Note (track-1)*8 + action (Record, Overdub, Mute, Reset, Undo, Redo, Halve, Double); 64 transport stop |
| To Mobius | 3 | (track-1)*16 + n: 0-10 length, 11-13 start |
| To Mobius | 4 | (track-1)*4 + grid |
| To Mobius | 6 | (track-1)*2 + after stop; 16 + (track-1)*2 + tempo source |
| To Mobius | 7 | (track-1)*8 + halve level |
| To Mobius | 8 | 0-7 RestartOnce, 8-15 Reverse, 16-23 restart one-shot |
| To Mobius | 9 | (track-1)*8 + 0-2 type, 3-7 auto record |
| To Mobius | 10 | 0-15 tempo high, 16-31 tempo low |
| Box to FL | 2 | CC 0-13 / 64-77 SuperConfig values, 20-35 knobs and sliders, 50-57 FX, 80/81 tempo, 82 restart, 90-97 track mode, 100-109 stick (dir + 8 if hold), 110 config flags, 111 hello, 112 reset all |
| FL to box | 15 | CC 0-13 / 64-77 SuperConfig, 16-23 track info, 24 bus flags, 25-27 config view, 35 all mute/unmute, 40-47 rings, 54-63 big-stick LEDs, 99 ping, 100-109 flash. Note n velocity c = send note n on channel c+1 to Mobius |
| Mobius to box | 16 | CC 1-8 state, 11-18 position, 19/20 tempo, 21 downbeat, 71-78 done |
| FL to Mobius | 5 | Note 60 every 0.1 s runs SimFeedback |

Script storage in unused track parameters: `slipTime` length, `speedStepRange`
type, `speedBendRange` tempo source, `pitchStepRange` tempo high part,
`windowEdgeAmount` halve pieces, `windowSlideAmount` after stop.

## 8. Serial
- #1 to #2: `A5 5A`, 36 x uint16, uint16 push bits, sum, 57600. #2 also takes
  `i` (replies `LOOPER`), `r` (raw values), `BOOT!` (enter bootloader).
- #1 bootloader: `S`, `P` + address + 128 data + checksum, `X`; replies `K`/`E`.

## 9. Applying changes (FL closed)
| Changed | Run |
|---|---|
| `firmware/looper_brain/` | `upload.ps1 brain` |
| `firmware/input_board/` | `upload.ps1 input` |
| `bridge/` or `fl/` | `bridge\install_bridge.ps1` |
| `mobius/` | `mobius\apply_settings.ps1` |

## 10. Debugging
- Bridge log `%LOCALAPPDATA%\LooperBridge.log`; live: `.\bridge\looper_bridge.ps1 -Test`.
- FL: View > Script output. Mobius: `tracelog.txt`.
- Scripts cannot read `syncTempo` (use `transportTempo`). Don't forward MIDI
  clock back to FL.
- MSL: don't start a calculation with a number or bracket. After `wait cycle`,
  `loopFrame` can read as the loop's end. Keep SimFeedback free of variables.
- `Divide`, `InstantMultiply`, `Move` run one audio block late.

## 11. References
- https://mobius-looper.github.io/doc-main/ and /doc-script/
- https://il-group.github.io/FL-Studio-API-Stubs/

## 12. Final phase: open the box (later)
Fix the freeze first. Commit. Wire #1 TXO to #2 RXI (pin 0) and GND to GND,
not VCC. Keep the serial adapter on #1. Read frames from `Serial1` on #2,
delete `bridge/`, make reset and ISP reachable, close with screws, test all.
`````

[New][`docs/phase7.md`]
`````markdown
# Phase 7: decisions

Current behaviour: `README.md`. Status: `PROJECT.md`.

## Rules
- Left = back / off / stop / start position. Right = forward / on / start.
- The box keeps only SuperConfig values. All other settings and all menu logic
  are in the FL script. The box animates by itself.
- Push any track stick leaves track config. Push the mic or bus stick leaves
  that stick's config.
- Push both big sticks 5 s: reset track, mic and bus values.
- Length rounds up, in Mobius. Per track. Other rounding modes later.
- Up on a muted loop overdubs while muted. Down on an empty track arms a muted
  record.
- Plugin ports: 1 input, 8 outputs. Tempo knob 1 BPM per step, 53-180; tap and
  stick may go outside. LED limit 1800 mA. Above 10 steps colours repeat.
  1 bar = 4 beats. Reverse stays, overdub in reverse allowed.

## Tempo
- Source First loop (default): Mobius leads, its script sends the tempo.
- Source Set: tempo chosen by stick, knob or tap. FL takes it at once; the first
  loop follows the Mobius transport.
- Locked while a Grid track has a loop.

## Halve, undo, redo
- Halve keeps the first piece and repeats it. Length never changes.
- Halve, undo, redo wait one level coarser than the halved piece. Doubles don't
  count. Redo only straight after undo. Smallest piece about 1000 samples.
- `Move`: +768 samples after halve, +256 after undo/redo.

## Effects
- Each FX insert holds one Patcher per effect (Delay, Reverb). The choice per
  slot is Bypass, Delay or Reverb. FX per track default off.
- Order: Preset, own parameters, Dry, Wet. Presets are made in FL only, shared
  per effect; each slot remembers its own preset number.
- Preset and Type snap to steps; numbers are smooth.

| Item | Delay (purple) | Reverb (blue) |
|---|---|---|
| Preset | White | White |
| Type | Purple | Purple |
| Size | - | Pink |
| Time | Red | Red |
| Feedback / Decay | Orange | Orange |
| Level | Yellow | Yellow |
| Dry | Green | Green |
| Wet | Blue | Blue |

## Later
- Move mode (hold Push: reorder slots by re-wiring the mixer).
- Bus compressor, metronome level.
- Stick LED blinks 0.5 s then shows the parameter colour after a change.

## Rings
Four LEDs always; halving fills twice as fast. Waiting blinks: overdub yellow,
stop/play green, undo purple, redo cyan, halve/double white, FX orange.

## Crash work (parked until before the box is opened)
Mobius stops responding. Stay on build 47 (45 is unusable). No freeze seen with
`SimFeedback` off, but that is unusable. Still froze with timed waits, no
variables, FL trigger, reinstall and `-NoSettingScripts`. Report:
`Developer.Message.md`.
`````

[New][`docs/Patcher.Config.md`]
`````markdown
# Effects with Patcher

Patcher menu names are from Image-Line's Patcher manual. Which FL parameters you
pick is your choice. Whether the script can read surface control names is **not
verified**: step 5 checks it. Do one insert fully before copying.

## How the script recognises an effect
By the control names on the Patcher **Surface** tab (capitals matter):
- A control named `Feedback` means **Delay**.
- A control named `Decay` means **Reverb**.

| Effect | Controls to make |
|---|---|
| Delay | Preset, Type, Time, Feedback, Level, Dry, Wet, Save |
| Reverb | Preset, Type, Size, Time, Decay, Level, Dry, Wet, Save |

All are **Knob** controls except `Save`, a **CheckBox**. A missing control is
simply skipped (for example `Type`).

## 1. Make the Delay Patcher (insert 18 = Mic FX 1)
1. Press **F9** for the mixer. Click insert 18.
2. In the effect panel of that insert, click the first empty slot and choose
   **Patcher**.
3. On Patcher's **Map** tab, right-click empty space > **Add plugin** (or press
   **F8**) and add **Fruity Delay 3**.
4. Drag from the yellow dot of **From FL Studio** to the delay's input, and from
   the delay's output to **To FL Studio**. If a cable still goes straight from
   From FL Studio to To FL Studio, left-click its input end, drag it into empty
   space and release.

## 2. Make the controls
1. Open the **Surface** tab.
2. Click **+** and pick **Knob**, seven times. Then **+** > **CheckBox** once.
3. Click the **Edit** icon. Right-click each control and rename it to a name in
   the table above. Click Edit again to finish.
4. Optional, looks only: in the Preset knob's properties set maximum 7.

## 3. Link the controls
For Time, Feedback, Level, Dry, Wet and Type:
1. Open the **Map** tab.
2. On the right side of the Surface icon, find the red dot with that control's
   name (hover to read names in the Hint Bar).
3. Drag it onto the **middle** of the delay's icon and release.
4. In the list that opens, pick the delay parameter that does that job. If the
   list lacks it: open the delay, right-click its knob > **Activate**, try again.

Do **not** link `Preset` or `Save`. The script uses them itself.

## 4. Save and copy
1. In Patcher's wrapper menu (the arrow at the top left of the window) choose
   **Save preset as**, name it `FX Delay`.
2. Make the Reverb one the same way (for example **Fruity Reeverb 2**), in the
   second slot of the same insert. Save it as `FX Reverb`.
3. Put `FX Delay` in slot 1 and `FX Reverb` in slot 2 of inserts 12, 13, 14, 19
   and 20. Tip from the manual: drag the **Save preset as** menu item onto
   another effect slot to duplicate the Patcher.

## 5. Check
1. View > **Script output**.
2. On the box, push the mic stick (enter config).
3. You should see one line per Patcher, like
   `insert 18 slot 1 Patcher Delay {'Preset': ..., 'Time': ...}`.
4. If it says `None` or `{}`, the names are not visible to the script. Send me
   that output.

## 6. Make presets (in FL)
1. Set the **Preset** knob to the number you want (8 positions).
2. Dial the sound with the other controls.
3. Tick **Save**. It unticks itself and the box flashes green.

Picking a preset that was never saved changes nothing. Presets are shared by all
Delays (or all Reverbs) and are kept in `looper_state.json` next to the script.

## 7. Type steps
At the top of `fl/device_LooperController.py`, `STEPS = {"Preset": 8, "Type": 3}`.
Change 3 to the number of types your Type knob has, then run
`bridge\install_bridge.ps1` and restart FL.
`````

[Delete][`docs/phase7_summary_v2.md`]

[Delete][`patches/phase7w.md`]

[Delete][`patches/phase7x.md`]

[Delete][`patches/phase7y.md`]

[Move][`patches/phase7am.md`][`Patches_Backup/phase7am.md`]

[End]
19 steps ok | New: 7, Delete: 4, Rename: 0, Move: 1, Duplicate: 0, AddAt: 3, ReplaceWith: 4, DeleteFrom: 0 -> 10 files written, 5 deleted

---

# Summary

**Upload failure (likely cause, not proven).** To upload, the board leaves a "restart key" in RAM. Older bootloaders keep it at address 0x0800. Your running sketch is big enough (about 2000 bytes of RAM) to overwrite that address before the restart happens.
- The new firmware has its own `BOOT!` restart, which cannot be overwritten.
- `upload.ps1` has `-Replug` to get past the old firmware.

**Moved to the FL script:** all menus and values (track, mic, bus, SuperConfig editing), effects, presets and tempo. I used the FL script as the bridge, so there is no new program. The box keeps gestures, track actions, LED animation and SuperConfig values.

**Added**
- Play/Stop all on the Track Bus, without config.
- Push both big sticks for 5 s to reset values.
- Effect choice (Bypass, Delay, Reverb), effect values, presets, colours.
- Tempo source, tempo and tap.

**Changed**
- Left is now off and Right is on everywhere.
- Small knobs set the Wet of their slot.
- In effect config, Left/Right changes the value. Bypass replaces off.
- The intro animation lost the ring spin, to save space.
- **Your saved track settings start from default once**, because they now live in FL.

**Files:** deleted the stale `phase7_summary_v2.md` and old copies in `patches/`, and moved 7am to the backup. I left `arduino/` alone because I haven't seen its contents.

# How to config
Full steps are in `docs/Patcher.Config.md`. In short:
1. In F10, give the Arduino Leonardo input and output the **same port number**.
2. Each FX insert gets a Delay Patcher and a Reverb Patcher.
3. Name the surface controls exactly, then link them to the plugin.

# How to test
Do these in order and stop at the first failure.

## Apply (FL closed)
Save this file as `patches\phase7an.md`.
```powershell
git add -A; git commit -m "before 7an"
python .apply.py patches\phase7an.md . --dry
python .apply.py patches\phase7an.md .
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
```
**Check:** it compiles. Send me the "Global variables" line. It should be below 2002, ideally under 1792.

## Upload
1. Run `powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -Replug`.
2. Unplug the box's USB, press Enter, plug it in.
3. **Check:** it prints "Bootloader on COMx" and then "Uploaded."
4. If it says the board did not enter its bootloader, nothing was changed. Try twice more, then send me the output.
5. Run the same command **without** `-Replug`. **Check:** it uploads. This proves future uploads work.

Then:
```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

## On the box (open FL, set the port numbers first)
| # | Do | Expect |
|---|---|---|
| 1 | Hold Push on track 1, press Down | All rings show the next parameter's colour. If the menu looks dead, check port numbers and Script output |
| 2 | Change Length, restart FL, look again | The value is still there. If not, send the "could not save state" line |
| 3 | Clear all. Record track 1, then track 2 | Track 1 is leader **and** master. FL follows |
| 4 | Track 7 empty, then record and play it | LEDs 1+4 dim red, then blue, then progress |
| 5 | Bus: Play/Stop all. Mute track 1, press Left, then Right | Left mutes the rest. Right unmutes all muted normal tracks |
| 6 | Bus Level, knob full | Insert 15 at 0 dB |
| 7 | Bus config: change a value, push out, turn the knob, hold Right | Back to the value you left with |
| 8 | Same on an effect parameter, then hold Left | Previous value, then default |
| 9 | Change some values, push both big sticks 5 s | Rings flash white, values at default, loops kept |
| 10 | Mute everything, wait 60 s. Then clear all and wait | No dimming, then dimming |
| 11 | SuperConfig: change Brightness and Ring ease, leave, replug | Values are kept |
| 12 | Effects: Patcher.Config.md steps 5 and 6 | Names are listed, presets save and load |
| 13 | Clear all. Bus: Tempo to 100. Record track 1, then track 2 | FL shows 100. Recording starts on a beat and the loops stay in time |
| 14 | Clear all. Tempo to 60, then 170 | Mobius shows the same number. If it stops at 80 or 160, tell me |
| 15 | Clear all. Tap 4 times | Tempo matches your taps |
| 16 | Tempo source back to First loop, record | The loop sets the tempo again |

Tests 13-15 are the least certain, because I haven't verified how Mobius treats a script that sets the transport.

# What to do next
1. Send me the results, the RAM line and Script output.
2. Fix whatever fails, tempo and Patcher names first.
3. Move mode and bus compressor.
4. The Mobius freeze, before opening the box.
