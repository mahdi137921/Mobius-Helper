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