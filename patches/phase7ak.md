# Phase 7ak: config mode, SuperConfig, track bus (NOT tested, NOT compiled, NOT dry-run)

**Needs:** `brain` upload, `apply_settings.ps1`, `install_bridge.ps1`. Board #1 is not touched.

[New][`firmware/looper_brain/looper_brain.ino`]
```cpp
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

// ---------- SuperConfig settings (EEPROM 64+) ----------
// hold, super hold, config hold (x0.1 s), idle (x15 s), press %, release %,
// knob deadzone, brightness %, idle brightness %, intro
enum { S_HOLD, S_SUPER, S_CHOLD, S_IDLE, S_PRESS, S_RELEASE, S_DEAD, S_BRIGHT, S_DIM, S_INTRO, S_COUNT };
const byte S_MIN[S_COUNT]  = {3, 5, 10, 0, 30, 1, 0, 10, 0, 0};
const byte S_MAX[S_COUNT]  = {100, 100, 100, 240, 100, 29, 100, 100, 100, 1};
const byte S_STEP[S_COUNT] = {1, 1, 1, 1, 5, 1, 5, 5, 5, 1};
const byte S_DEF[S_COUNT]  = {10, 20, 30, 4, 75, 25, 10, 100, 10, 1};
byte sv[S_COUNT], superBefore[S_COUNT];
bool superOn;
byte superSel;

// Track states, as sent by mobius/SimFeedback.msl
const byte M_EMPTY = 0, M_REC = 1, M_DUB = 2, M_MUTE = 3, M_PLAY = 4, M_WAIT = 5;
byte mode[8], pos[8];
byte redoLeft[8];  // undos that can still be redone; a new action clears it
uint32_t recStart[8];
bool fxSend[8], startMuted[8], fxWait[8];
byte fxChan[2];    // 0-2 effect slots; track side 3 = track bus
bool fxConfig[2];

// ---------- per track settings ----------
const byte K_GRID = 0, K_FREE = 1, K_SHOT = 2;
const byte LEN_MAX = 10;  // 0 Auto, 1 = 1/8 bar ... 10 = 64 bars
byte ttype[8], autoRec[8], startBar[8], grid[8], lenSel[8];
bool rev[8];

enum { P_SHOT, P_REV, P_AUTO, P_START, P_LEN, P_GRID, P_SYNC, P_COUNT };
const byte P_MAX[P_COUNT] = {1, 1, 4, 1, LEN_MAX, 3, 1};
byte cfgBefore[8][P_COUNT];
bool cfgOn;
byte cfgParam;
uint32_t paramAt;

// settings Mobius has not been told yet
const byte SY_TYPE = 1, SY_AUTO = 2, SY_LEN = 4, SY_START = 8, SY_GRID = 16, SY_THEN = 32, SY_ALL = 63;
byte dirty[8], sentStart[8];
bool thenSent[8];

// ---------- track bus ----------
enum { B_AFTER, B_FREE, B_GHOST, B_METRO, B_LEVEL, B_FXQ, B_COUNT };
byte bus[B_COUNT] = {0, 0, 0, 0, 102, 0};  // level 102 = 0 dB
byte busParam;
bool metroTouched, levelTouched;
byte dubQ = 3;  // last grid set for all tracks: 0 off, 1 subcycle, 2 cycle, 3 loop

// Notes on channel 1: (track * 8) + action
const byte N_REC = 0, N_DUB = 1, N_MUTE = 2, N_RESET = 3, N_UNDO = 4, N_REDO = 5,
           N_HALVE = 6, N_DOUBLE = 7;

const byte D_NONE = 0, D_UP = 1, D_DOWN = 2, D_LEFT = 3, D_RIGHT = 4, D_PUSH = 5;
byte dir[10], stage[10];  // stage: 0 nothing fired, 1 hold fired, 2 finished
uint32_t since[10];

// Flash groups: 0-7 track rings, 8 mic, 9 track effects
const byte F_NONE = 0, F_ONCE = 1, F_TWICE = 2;
CRGB flashColor[10];
uint32_t flashAt[10];
byte flashKind[10];

uint32_t beatAt, lastTick, lastAct, lastReport;
bool heard;
uint16_t beatMs = 600;
byte ticks;
uint16_t midiIn, midiOut;  // counted for the health log
byte tempoHi;
uint16_t sentTempo;        // last tempo passed to FL, and when
uint32_t tempoAt;

uint32_t recDue[8];             // Record note waiting to be sent
byte halves[8][17], halfAt[8];  // halve history: halves[i][halfAt[i]] = halved now
uint32_t actDue[8];             // halve, undo or redo waiting to be sent
byte actNote[8];
uint32_t pendAt[8];             // action Mobius has not done yet (0 = none)
CRGB pendColor[8];              // the ring blinks with this meanwhile
bool pendMode[8];               // true: a state change ends the wait
bool stopAsked[8];              // record stop pressed, length still rounding up
bool thenDub[8];                // after the record stop: overdub instead of play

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

void sendTempo() {
  tempoAt = millis();
  sendCC(80, sentTempo >> 7);
  sendCC(81, sentTempo & 127);
}

void sendNote(byte channel, byte n) {  // channel counted from 0
  midiOut++;
  MidiUSB.sendMIDI({0x09, (byte)(0x90 | channel), n, 127});
  MidiUSB.sendMIDI({0x08, (byte)(0x80 | channel), n, 0});
}

void pend(byte i, CRGB color, bool byMode) {
  pendColor[i] = color;
  pendMode[i] = byMode;
  pendAt[i] = millis() | 1;
}

void flash(byte group, CRGB color, byte kind = F_ONCE) {
  flashColor[group] = color;
  flashAt[group] = millis();
  flashKind[group] = kind;
}

// ---------- settings sync to Mobius ----------
bool gridLoops() {  // a loop on a Grid track means there is a tempo
  for (byte t = 0; t < 8; t++)
    if (ttype[t] == K_GRID && (mode[t] == M_DUB || mode[t] == M_MUTE || mode[t] == M_PLAY)) return true;
  return false;
}

byte startWanted(byte i) {  // 11 record unit, 12 free start, 13 bar
  if (ttype[i] != K_GRID || !gridLoops()) return 11;
  if (bus[B_FREE]) return 12;
  return startBar[i] ? 13 : 11;
}

void sendSync(byte i, byte f) {
  if (f == SY_TYPE) sendNote(8, i * 8 + ttype[i]);
  else if (f == SY_AUTO) sendNote(8, i * 8 + 3 + autoRec[i]);
  else if (f == SY_LEN) sendNote(2, i * 16 + lenSel[i]);
  else if (f == SY_START) { sentStart[i] = startWanted(i); sendNote(2, i * 16 + sentStart[i]); }
  else if (f == SY_GRID) { if (ttype[i] != K_SHOT) sendNote(3, i * 4 + grid[i]); }
  else if (f == SY_THEN) { thenSent[i] = thenDub[i]; sendNote(5, i * 2 + thenDub[i]); }
}

void flushTrack(byte i) {
  for (byte f = 1; f <= SY_THEN; f <<= 1) if (dirty[i] & f) sendSync(i, f);
  dirty[i] = 0;
}

void syncStep() {  // one setting every 25 ms, so Mobius is not flooded
  static uint32_t at;
  if (millis() - at < 25) return;
  for (byte i = 0; i < 8; i++) {
    if (!dirty[i]) continue;
    for (byte f = 1; f <= SY_THEN; f <<= 1) {
      if (!(dirty[i] & f)) continue;
      dirty[i] &= ~f;
      sendSync(i, f);
      at = millis();
      return;
    }
  }
}

void resync() {  // Mobius has just started to report
  for (byte i = 0; i < 8; i++) { thenDub[i] = false; dirty[i] = SY_ALL; }
  sendCC(83, bus[B_GHOST] ? 127 : 0);
  if (metroTouched) sendCC(85, bus[B_METRO] ? 127 : 0);
  if (levelTouched) sendCC(84, bus[B_LEVEL]);
}

// ---------- MIDI in ----------
// sent by the scripts when they finish. v: 0 done, 1-6 halved that many times,
// 100 a halve was undone, 101 a halve was redone
void actionDone(byte i, byte v) {
  pendAt[i] = 0;
  if (v >= 1 && v <= 6 && halfAt[i] < 16) {
    byte total = min(halves[i][halfAt[i]] + v, 6);
    halves[i][++halfAt[i]] = total;
  } else if (v == 100 && halfAt[i]) halfAt[i]--;
  else if (v == 101 && halfAt[i] < 16) halfAt[i]++;
}

// tell Mobius how many pieces the loop has, then send the action 10 ms later
void queueAct(byte i, byte action, byte h) {
  sendNote(6, i * 8 + min((int)h, 7));
  actNote[i] = action;
  actDue[i] = millis() + 10;
}

void toggleFx(byte i) {
  fxSend[i] = !fxSend[i];
  sendCC(50 + i, fxSend[i] ? 127 : 0);
  flash(i, fxSend[i] ? CRGB(255, 80, 0) : CRGB(255, 255, 255));
}

void setMode(byte i, byte v) {
  if (v == M_REC && mode[i] != M_REC) recStart[i] = millis();
  // Mobius keeps the mute itself; the flag only drives the dim blue ring
  if (mode[i] == M_REC && v != M_REC) startMuted[i] = false;
  if (v != mode[i] && pendMode[i]) pendAt[i] = 0;
  if (v != M_REC) stopAsked[i] = false;
  if (v == M_DUB && thenDub[i]) {  // P7Record turned quantize off: restore it
    thenDub[i] = false;
    dirty[i] |= SY_GRID;
  }
  mode[i] = v;
  if (v == M_EMPTY) {
    halfAt[i] = 0;
    memset(halves[i], 0, sizeof(halves[i]));
    pendAt[i] = 0;
    rev[i] = false;
    fxWait[i] = false;
  }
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
      if (n >= 1 && n <= 8 && v <= M_WAIT) {
        if (!heard || now - lastReport > 3000) resync();
        heard = true;
        lastReport = now;
        setMode(n - 1, v);
      }
      else if (n >= 11 && n <= 18) {
        byte t = n - 11;
        if (fxWait[t] && v < pos[t]) {  // loop start: the queued FX switch
          fxWait[t] = false;
          pendAt[t] = 0;
          toggleFx(t);
        }
        pos[t] = v;
      }
      else if (n == 19) tempoHi = v;
      else if (n >= 71 && n <= 78) actionDone(n - 71, v);
      else if (n == 20) { sentTempo = tempoHi * 128 + v; sendTempo(); }
      else if (n == 21) sendCC(82, 127);  // loop downbeat: restart FL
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

// ---------- storage ----------
void saveTrack(byte i) {
  EEPROM.update(4 + i, lenSel[i]);
  EEPROM.update(16 + i, ttype[i]);
  EEPROM.update(24 + i, autoRec[i]);
  EEPROM.update(32 + i, startBar[i]);
  EEPROM.update(40 + i, grid[i]);
}

byte stored(int at, byte lo, byte hi, byte def) {
  byte v = EEPROM.read(at);
  return (v >= lo && v <= hi) ? v : def;
}

void loadSettings() {
  dubQ = stored(13, 0, 3, 3);
  for (byte i = 0; i < 8; i++) {
    lenSel[i] = stored(4 + i, 0, LEN_MAX, 0);
    ttype[i] = stored(16 + i, 0, 2, i == 6 ? K_SHOT : i == 7 ? K_FREE : K_GRID);
    autoRec[i] = stored(24 + i, 0, 4, 0);
    startBar[i] = stored(32 + i, 0, 1, 0);
    grid[i] = stored(40 + i, 0, 3, dubQ);
    sentStart[i] = 11;
  }
  bus[B_FREE] = stored(12, 0, 1, 0);
  bus[B_AFTER] = stored(14, 0, 1, 0);
  bus[B_FXQ] = stored(15, 0, 1, 0);
  for (byte k = 0; k < S_COUNT; k++) sv[k] = stored(64 + k, S_MIN[k], S_MAX[k], S_DEF[k]);
}

// ---------- track config mode ----------
byte getP(byte i, byte p) {
  switch (p) {
    case P_SHOT: return ttype[i] == K_SHOT;
    case P_REV: return rev[i];
    case P_AUTO: return autoRec[i];
    case P_START: return startBar[i];
    case P_LEN: return lenSel[i];
    case P_GRID: return grid[i];
    default: return ttype[i] == K_FREE;
  }
}

byte defP(byte i, byte p) {
  if (p == P_SHOT) return i == 6;
  if (p == P_SYNC) return i == 7;
  return p == P_GRID ? 3 : 0;
}

bool setP(byte i, byte p, byte v) {  // false: not possible now
  if (getP(i, p) == v) return true;
  byte m = mode[i];
  if (p == P_SHOT || p == P_SYNC) {
    if (m != M_EMPTY || (p == P_SYNC && ttype[i] == K_SHOT)) return false;
    ttype[i] = v ? (p == P_SHOT ? K_SHOT : K_FREE) : K_GRID;
    dirty[i] |= SY_TYPE | SY_GRID;
  } else if (p == P_REV) {
    if (m != M_PLAY && m != M_DUB && m != M_MUTE) return false;
    rev[i] = v;
    sendNote(7, 8 + i);  // P7Reverse
  } else if (p == P_AUTO) {
    autoRec[i] = v;
    dirty[i] |= SY_AUTO;
  } else if (p == P_START) {
    startBar[i] = v;
  } else if (p == P_LEN) {
    lenSel[i] = v;
    dirty[i] |= SY_LEN;
  } else {
    grid[i] = v;
    dirty[i] |= SY_GRID;
  }
  saveTrack(i);
  return true;
}

void toggleConfig() {
  cfgOn = !cfgOn;
  if (!cfgOn) return;
  for (byte i = 0; i < 8; i++)
    for (byte p = 0; p < P_COUNT; p++) cfgBefore[i][p] = getP(i, p);
  cfgParam = 0;
  paramAt = millis();
}

// Up/Down: parameter (all tracks), hold: group. Left/Right: value of one track.
// Hold Left: default, hold Right: value from before config.
void configAction(byte i, byte d, bool hold) {
  if (d == D_UP || d == D_DOWN) {
    if (hold) {  // groups start at 0 (play), 2 (record), 5 (time)
      byte g = cfgParam < 2 ? 0 : cfgParam < 5 ? 1 : 2;
      g = (g + (d == D_DOWN ? 1 : 2)) % 3;
      cfgParam = g == 0 ? 0 : g == 1 ? 2 : 5;
    } else cfgParam = (cfgParam + (d == D_DOWN ? 1 : P_COUNT - 1)) % P_COUNT;
    paramAt = millis();
    return;
  }
  bool right = d == D_RIGHT;
  byte v = getP(i, cfgParam);
  if (hold) v = right ? cfgBefore[i][cfgParam] : defP(i, cfgParam);
  else v = (v + (right ? 1 : P_MAX[cfgParam])) % (P_MAX[cfgParam] + 1);
  if (!setP(i, cfgParam, v)) flash(i, CRGB(255, 0, 0), F_TWICE);
}

// ---------- track actions ----------
void clearTrack(byte i) {
  tapNote(i * 8 + N_RESET);
  startMuted[i] = false;
  redoLeft[i] = 0;
  flash(i, CRGB(255, 0, 0), F_TWICE);
}

// Lengths and tempo are handled by mobius/scripts/P7Record.msl.
void trackUp(byte i) {
  byte m = mode[i];
  bool shot = ttype[i] == K_SHOT;
  bool record = m == M_EMPTY || m == M_REC || m == M_WAIT;
  if (record || !shot) redoLeft[i] = 0;
  if (m == M_EMPTY) {  // settings first, Record 10 ms later
    if (startWanted(i) != sentStart[i]) dirty[i] |= SY_START;
    if (thenSent[i]) { thenDub[i] = false; dirty[i] |= SY_THEN; }
    flushTrack(i);
    if (bus[B_GHOST] && !startMuted[i]) {  // ghost: record muted
      tapNote(i * 8 + N_MUTE);
      startMuted[i] = true;
    }
    recDue[i] = millis() + 10;
  } else if (m == M_REC && ttype[i] == K_GRID) {
    if (!stopAsked[i]) {  // stop: the length rounds up
      stopAsked[i] = true;
      thenDub[i] = bus[B_AFTER] && gridLoops();  // first loop: always play
      if (thenDub[i]) sendSync(i, SY_THEN);
      pend(i, thenDub[i] ? CRGB(255, 190, 0) : CRGB(0, 255, 70), true);
      tapNote(i * 8 + N_REC);
    } else {  // every further press swaps overdub and play
      thenDub[i] = !thenDub[i];
      sendSync(i, SY_THEN);
      pend(i, thenDub[i] ? CRGB(255, 190, 0) : CRGB(0, 255, 70), true);
    }
  } else if (shot && !record) {
    sendNote(7, i);  // RestartOnce: play once from the start
  } else {
    if (!record && (m == M_PLAY || m == M_DUB)) {
      if (pendAt[i] && pendMode[i]) pendAt[i] = 0;  // second press cancels
      else pend(i, m == M_PLAY ? CRGB(255, 190, 0) : CRGB(0, 255, 70), true);
    }
    tapNote(i * 8 + (record ? N_REC : N_DUB));
  }
}

void trackAction(byte i, byte d, bool hold) {
  if (d == D_PUSH && hold) { toggleConfig(); return; }
  if (cfgOn) {
    if (d != D_PUSH) configAction(i, d, hold);
    return;
  }
  bool empty = mode[i] == M_EMPTY;
  if (d == D_PUSH) {
    bool loop = mode[i] == M_PLAY || mode[i] == M_DUB || mode[i] == M_MUTE;
    if (bus[B_FXQ] && loop) {  // wait for the loop start; push again cancels
      fxWait[i] = !fxWait[i];
      if (fxWait[i]) pend(i, CRGB(255, 80, 0), false);
      else pendAt[i] = 0;
    } else toggleFx(i);
  } else if (d == D_DOWN) {
    if (hold) clearTrack(i);
    else if (ttype[i] != K_SHOT || mode[i] != M_MUTE) {  // one-shot Down only stops
      if (empty) startMuted[i] = !startMuted[i];
      tapNote(i * 8 + N_MUTE);  // P7Mute ends an overdub at once, then mutes
    }
  } else if (d == D_LEFT && !empty) {
    if (hold) {
      redoLeft[i] = 0;
      queueAct(i, N_HALVE, halves[i][halfAt[i]]);
    } else {
      queueAct(i, N_UNDO, halves[i][halfAt[i]]);
      if (redoLeft[i] < 16) redoLeft[i]++;
    }
    if (mode[i] != M_REC) pend(i, hold ? CRGB(255, 255, 255) : CRGB(130, 0, 255), false);
  } else if (d == D_RIGHT && !empty && (hold || redoLeft[i])) {
    if (hold) redoLeft[i] = 0;
    else redoLeft[i]--;
    if (hold) tapNote(i * 8 + N_DOUBLE);
    else {  // redoing a halve waits on the halved piece
      byte h = halves[i][halfAt[i]];
      if (halfAt[i] < 16) h = max(h, halves[i][halfAt[i] + 1]);
      queueAct(i, N_REDO, h);
    }
    if (mode[i] != M_REC) pend(i, hold ? CRGB(255, 255, 255) : CRGB(0, 200, 255), false);
  }
}

// ---------- big sticks ----------
void allTracks(bool start) {
  for (byte i = 0; i < 8; i++) {
    bool go = start ? mode[i] == M_MUTE && ttype[i] != K_SHOT : mode[i] == M_PLAY || mode[i] == M_DUB;
    if (go) tapNote(i * 8 + N_MUTE);
  }
}

void busChange(bool up) {
  int v = bus[busParam];
  if (busParam == B_LEVEL) v = constrain(v + (up ? 3 : -3), 0, 127);
  else v = up;
  bus[busParam] = v;
  if (busParam == B_FREE) EEPROM.update(12, v);
  else if (busParam == B_AFTER) EEPROM.update(14, v);
  else if (busParam == B_FXQ) EEPROM.update(15, v);
  else if (busParam == B_GHOST) sendCC(83, v ? 127 : 0);
  else if (busParam == B_METRO) { metroTouched = true; sendCC(85, v ? 127 : 0); }
  else { levelTouched = true; sendCC(84, v); }
}

void bigAction(byte side, byte d, bool hold) {  // 0 mic, 1 track
  if (hold && side == 1 && (d == D_UP || d == D_DOWN)) {  // start / stop all
    allTracks(d == D_UP);
    return;
  }
  if (hold && side == 1 && (d == D_LEFT || d == D_RIGHT)) {  // grid of all tracks
    dubQ = (dubQ + (d == D_RIGHT ? 1 : 3)) % 4;
    EEPROM.update(13, dubQ);
    for (byte i = 0; i < 8; i++) { grid[i] = dubQ; dirty[i] |= SY_GRID; saveTrack(i); }
    const CRGB COL[4] = {CRGB(255, 255, 255), CRGB(130, 0, 255), CRGB(0, 200, 255), CRGB(0, 255, 70)};
    flash(9, COL[dubQ]);
    return;
  }
  if (hold && d != D_PUSH) return;
  if (side == 1 && fxChan[1] == 3 && !hold) {  // track bus: all on this board
    if (d == D_PUSH) fxConfig[1] = !fxConfig[1];
    else if (d == D_UP || d == D_DOWN) busParam = (busParam + (d == D_DOWN ? 1 : B_COUNT - 1)) % B_COUNT;
    else if (fxConfig[1]) busChange(d == D_RIGHT);
    else {
      fxChan[1] = d == D_LEFT ? 2 : 0;
      sendCC(70 + d - 1, 8 + fxChan[1]);
    }
    return;
  }
  byte code = (d == D_PUSH) ? (hold ? 5 : 4) : d - 1;
  byte slots = side ? 4 : 3;
  if (!hold) {
    if (d == D_PUSH) fxConfig[side] = !fxConfig[side];
    else if (d == D_LEFT || d == D_RIGHT) {
      if (fxConfig[side]) flash(8 + side, d == D_LEFT ? CRGB(255, 255, 255) : CRGB(255, 80, 0));
      else fxChan[side] = (fxChan[side] + (d == D_LEFT ? slots - 1 : 1)) % slots;
    }
  }
  if (side == 1 && fxChan[1] == 3) return;
  // value carries the state, so FL can never get out of step with the LEDs
  sendCC((side ? 70 : 60) + code, 8 + (fxConfig[side] ? 4 : 0) + fxChan[side]);
}

// ---------- SuperConfig ----------
void setS(byte k, int v) { sv[k] = constrain(v, (int)S_MIN[k], (int)S_MAX[k]); }

void toggleSuper() {
  superOn = !superOn;
  if (superOn) {
    memcpy(superBefore, sv, S_COUNT);
    superSel = 0;
    cfgOn = false;
  } else {
    for (byte k = 0; k < S_COUNT; k++) EEPROM.update(64 + k, sv[k]);
  }
}

// Mic stick: Up/Down setting (hold: group), Left/Right value,
// hold Left default, hold Right value from before. Push either big stick: exit.
void superAction(byte s, byte d, bool hold) {
  if (s < 8) return;
  if (d == D_PUSH) { toggleSuper(); return; }
  if (s != 8) return;
  if (d == D_UP || d == D_DOWN) {
    if (hold) {  // groups start at 0 (timing), 4 (sticks and knobs), 7 (LEDs)
      byte g = superSel < 4 ? 0 : superSel < 7 ? 1 : 2;
      g = (g + (d == D_DOWN ? 1 : 2)) % 3;
      superSel = g == 0 ? 0 : g == 1 ? 4 : 7;
    } else superSel = (superSel + (d == D_DOWN ? 1 : S_COUNT - 1)) % S_COUNT;
  } else if (hold) setS(superSel, d == D_LEFT ? S_DEF[superSel] : superBefore[superSel]);
  else setS(superSel, sv[superSel] + (d == D_RIGHT ? S_STEP[superSel] : -S_STEP[superSel]));
}

// hold mic stick Left and track stick Right together
void superCombo() {
  static uint32_t at;
  static bool done;
  if (dir[8] != D_LEFT || dir[9] != D_RIGHT) { at = 0; done = false; return; }
  stage[8] = stage[9] = 2;  // neither stick does its own action
  if (!at) at = millis() | 1;
  else if (!done && millis() - at >= sv[S_CHOLD] * 100UL) { done = true; toggleSuper(); }
}

// ---------- gestures ----------
void act(byte s, byte d, bool hold) {
  if (superOn) superAction(s, d, hold);
  else if (s < 8) trackAction(s, d, hold);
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
    for (byte i = 0; i < 8; i++) clearTrack(i);  // super hold: clear all
    tapNote(64);  // stop the transport, so the next first loop is free again
  }
}

void updatePots() {
  int dead = 2 + sv[S_DEAD] * 2 / 5;
  for (byte i = 0; i < 16; i++) {
    const Pot &p = POTS[i];
    int r = raw[p.ch];
    if (potValue[i] != 255 && abs(r - potLast[i]) < dead && r > 4 && r < 1019) continue;
    potLast[i] = r;
    long v = map(r, p.minRaw, p.maxRaw, -1, 128);
    v = constrain(v, 0, 127);
    if (v == potValue[i]) continue;
    potValue[i] = v;
    lastAct = millis();
    if (i == 0 && superOn) setS(superSel, map(v, 0, 127, S_MIN[superSel], S_MAX[superSel]));
    else if (i == 1 && fxChan[1] == 3) {  // right big knob on the bus: level only
      if (busParam == B_LEVEL) { bus[B_LEVEL] = v; levelTouched = true; sendCC(84, v); }
    } else sendCC(20 + i, v);
  }
}

// ---------- LEDs (numbers below are LED number - 1) ----------
const CRGB VAL[LEN_MAX + 1] = {
  CRGB(255, 255, 255), CRGB(130, 0, 255), CRGB(0, 40, 255), CRGB(0, 200, 255),
  CRGB(0, 255, 70), CRGB(130, 255, 0), CRGB(255, 190, 0), CRGB(255, 80, 0),
  CRGB(255, 0, 0), CRGB(255, 0, 110), CRGB(255, 255, 255)};

void renderConfig(uint32_t now) {
  const CRGB PCOL[P_COUNT] = {
    CRGB(255, 255, 255), CRGB(130, 0, 255), CRGB(255, 0, 0), CRGB(255, 80, 0),
    CRGB(0, 40, 255), CRGB(255, 190, 0), CRGB(0, 255, 70)};
  const byte GRIDCOL[4] = {0, 1, 3, 4};  // white, purple, cyan, green
  uint32_t t = now - paramAt;
  for (byte i = 0; i < 8; i++) {
    CRGB *ring = leds + i * 4;
    fill_solid(ring, 4, CRGB::Black);
    if (t < 350) {  // new parameter: its colour, then black
      if (t < 200) fill_solid(ring, 4, PCOL[cfgParam]);
      continue;
    }
    byte v = getP(i, cfgParam), n = 0;
    CRGB c = PCOL[cfgParam];
    if (cfgParam == P_REV) {
      if (v) ring[3 - (now / 120) % 4] = c;
      continue;
    }
    if (cfgParam == P_SHOT) n = v ? 4 : 0;
    else if (cfgParam == P_AUTO) n = v;
    else if (cfgParam == P_START) n = v ? 4 : 1;
    else if (cfgParam == P_SYNC) n = v ? 1 : 4;
    else if (cfgParam == P_GRID) { n = 4; c = VAL[GRIDCOL[v]]; }
    else { n = (v < LEN_MAX || now % 400 < 200) ? 4 : 0; c = VAL[v]; }
    fill_solid(ring, n, c);
  }
}

void renderSuper() {  // top LEDs, left to right: which setting. Rings: its value
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  CRGB c = superSel < 4 ? CRGB(0, 200, 255) : superSel < 7 ? CRGB(255, 80, 0) : CRGB(130, 0, 255);
  byte n = (long)(sv[superSel] - S_MIN[superSel]) * 32 / (S_MAX[superSel] - S_MIN[superSel]);
  fill_solid(leds, n, c);
  if (!n) { leds[0] = c; leds[0].nscale8(30); }
  leds[41 - superSel] = CRGB(255, 255, 255);
}

void render() {
  uint32_t now = millis();
  bool idle = sv[S_IDLE] && now - lastAct > sv[S_IDLE] * 15000UL;
  FastLED.setBrightness((idle ? sv[S_DIM] : sv[S_BRIGHT]) * 255 / 100);
  if (superOn) {
    renderSuper();
    FastLED.show();
    return;
  }
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  byte pulse = (now - beatAt) % beatMs < beatMs / 4 ? 255 : 150;
  bool leader = gridLoops();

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
    if (m == M_REC && !leader) {  // no tempo yet: slow breathing, no pulse to follow
      fill_solid(ring, 4, CRGB(255, 0, 0));
      byte level = beatsin8(15, 8, 255, recStart[i], 192);
      for (byte j = 0; j < 4; j++) ring[j].nscale8(level);
      continue;
    }
    uint32_t len = 4UL * beatMs;
    // cycleCount can't tell the halve level: a synced loop has one cycle per beat
    byte h = m == M_REC ? 0 : halves[i][halfAt[i]];
    byte at = (uint16_t)pos[i] * (1 << h) % 128;
    byte step = (m == M_REC ? (now - recStart[i]) % len * 8 / len : at * 8 / 128) + 1;
    CRGB base = m == M_REC ? CRGB(255, 0, 0) : m == M_DUB ? CRGB(255, 190, 0)
              : m == M_MUTE ? CRGB(0, 40, 255) : CRGB(0, 255, 70);
    if (pendAt[i] && now - pendAt[i] > 180000UL) pendAt[i] = 0;
    if (pendAt[i] && now % 160 < 80) base = pendColor[i];
    for (byte j = 0; j < 4; j++) {
      byte level = step >= 2 * j + 2 ? 255 : step == 2 * j + 1 ? 100 : 0;
      ring[j] = base;
      ring[j].nscale8(level).nscale8(m == M_MUTE ? 255 : pulse);
    }
  }

  if (cfgOn) renderConfig(now);

  const byte SMALL[2][3] = {{39, 38, 37}, {36, 35, 34}};
  const byte KNOB[2] = {41, 32}, JOY[2] = {40, 33};
  for (byte s = 0; s < 2; s++) {
    for (byte j = 0; j < 3; j++) leds[SMALL[s][j]] = j == fxChan[s] ? CRGB(0, 180, 255) : CRGB(25, 35, 45);
    leds[KNOB[s]] = fxConfig[s] ? CRGB(255, 0, 200) : CRGB(0, 180, 255);
    leds[JOY[s]] = fxConfig[s] && now % 600 < 300 ? CRGB(255, 0, 200) : CRGB(60, 60, 60);
  }
  if (fxChan[1] == 3) {  // bus: stick LED = parameter, 3 small LEDs = value
    const CRGB BCOL[B_COUNT] = {CRGB(255, 190, 0), CRGB(255, 80, 0), CRGB(0, 40, 255),
                                CRGB(255, 0, 0), CRGB(0, 255, 70), CRGB(130, 0, 255)};
    byte n = busParam == B_LEVEL ? (bus[B_LEVEL] * 3 + 63) / 127 : bus[busParam] * 3;
    leds[KNOB[1]] = CRGB(255, 255, 255);
    leds[JOY[1]] = BCOL[busParam];
    if (fxConfig[1] && now % 600 < 300) leds[JOY[1]] = CRGB::Black;
    for (byte j = 0; j < 3; j++) leds[SMALL[1][j]] = j < n ? BCOL[busParam] : CRGB(25, 35, 45);
  }

  for (byte g = 0; g < 10; g++) {
    byte kind = flashKind[g];
    if (!kind) continue;
    uint32_t t = now - flashAt[g];
    if (t >= 600) { flashKind[g] = F_NONE; continue; }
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
  loadSettings();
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
      for (byte g = 0; g < 8; g++) flash(g, CRGB(0, 255, 80));  // connected
    }
    lastFrame = millis();
    for (byte s = 0; s < 10; s++) gesture(s);
    superCombo();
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
  else if (sentTempo && millis() - tempoAt > 2000) sendTempo();  // for a restarted FL
  syncStep();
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
    Serial.print(F(" tempoFromMobius=")); Serial.println(sentTempo ? sentTempo / 100 + 60 : 0);
    worst = midiIn = midiOut = 0;
  }
}
```

[Edit][ReplaceWith][`firmware/looper_brain/config.h`]
```cpp
const uint16_t DEFAULT_HOLD_MS = 1000;
const byte DEFAULT_PRESS_PCT = 75;
const byte DEFAULT_RELEASE_PCT = 25;
```
```cpp
// hold times, press/release and brightness are SuperConfig settings
```

[Edit][ReplaceWith][`firmware/looper_brain/config.h`]
```cpp
const uint16_t SUPER_MS = 2000;
```
```cpp
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
  if trackNumber < 7 and loopFrames > 0 {
```
```text
  if speedStepRange != 2 and speedStepRange != 3 and loopFrames > 0 {
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
var lead = 0
if trackNumber < 7 and total == mine { lead = 1 }
var loose = lead
if trackNumber >= 7 { loose = 1 }
```
```text
// speedStepRange holds the track type: 2 Free, 3 One-shot, else Grid
var kind = 1
if speedStepRange == 2 { kind = 2 }
if speedStepRange == 3 { kind = 3 }
var lead = 0
if kind == 1 and total == mine { lead = 1 }
var loose = lead
if kind > 1 { loose = 1 }
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
if mode != "Record" and mode != "Synchronize" {
```
```text
if mode != "Record" and mode != "Synchronize" and mode != "Threshold" {
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
    if mode == "Synchronize" {
      ms = beat / 441
      ms = ms * 10
      wait msec ms
    }
```
```text
    // a Bar start can wait up to four beats
    ms = beat / 441
    ms = ms * 10
    if mode == "Synchronize" { wait msec ms }
    if mode == "Synchronize" { wait msec ms }
    if mode == "Synchronize" { wait msec ms }
    if mode == "Synchronize" { wait msec ms }
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
else {
  ending = 1
}
```
```text
else {
  // pressed again while still waiting for sound
  if mode == "Threshold" { Record }
  else { ending = 1 }
}
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
  if trackNumber >= 7 {
    recordUnit = "none"
    Record
    // one-shot: stay quiet until it is played
    if trackNumber == 7 {
```
```text
  if kind > 1 {
    recordUnit = "none"
    Record
    // one-shot: stay quiet until it is played
    if kind == 3 {
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Value $set "recordAlign" "pad" "enum" 0
```
```powershell
  Set-Value $set "speedStepRange" "1" "int"                # track type: Grid
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Value $shot "quantize" "off" "enum" 0
```
```powershell
Set-Value $shot "speedStepRange" "3" "int"
Set-Value $free "speedStepRange" "2" "int"
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
$settings["P7Slip1"]
```
```powershell
$settings["P7Slip2"] = 'recordStart = "bar"'
$settings["P7Type0"] = "speedStepRange = 1`nmasterAcceptance = `"default`"`nleaderAcceptance = `"default`""
$settings["P7Type1"] = "speedStepRange = 2`nrecordUnit = `"none`"`nmasterAcceptance = `"never`"`nleaderAcceptance = `"never`""
$settings["P7Type2"] = "speedStepRange = 3`nrecordUnit = `"none`"`nmasterAcceptance = `"never`"`nleaderAcceptance = `"never`"`nquantize = `"off`""
for ($n = 0; $n -le 4; $n++) { $settings["P7Auto$n"] = "recordThreshold = $n" }
$settings["P7Tempo100"] = "transportTempo = 100"   # probe for the next phase (Y key)
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Binding ($t * 16 + 12) "P7Slip1" ($t + 1) 3
```
```powershell
  Set-Binding ($t * 16 + 13) "P7Slip2" ($t + 1) 3
  Set-Binding $t "RestartOnce" ($t + 1) 8
  Set-Binding ($t + 8) "P7Reverse" ($t + 1) 8
  for ($n = 0; $n -le 2; $n++) { Set-Binding ($t * 8 + $n) "P7Type$n" ($t + 1) 9 }
  for ($n = 0; $n -le 4; $n++) { Set-Binding ($t * 8 + 3 + $n) "P7Auto$n" ($t + 1) 9 }
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
Set-Binding 49 "RestartOnce" 7    # one-shot: Up on a recorded loop plays it once
```
```powershell
Set-Binding 49 "Overdub" 7        # one-shot play now uses channel 8
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
foreach ($t in 0..5) {
```
```powershell
foreach ($t in 0..6) {
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
$system.Save($systemPath)
```
```powershell
if (-not $base.SelectSingleNode("Binding[@trigger='key'][@value='89']")) {
  $b = $system.CreateElement("Binding")   # Y key = tempo probe
  $b.SetAttribute("symbol", "P7Tempo100")
  $b.SetAttribute("trigger", "key")
  $b.SetAttribute("value", "89")
  [void]$base.AppendChild($b)
}
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
'^P7(Len|Slip|Q)\d+$'
```
```powershell
'^P7(Len|Slip|Q|Type|Auto)\d+$'
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
event.midiChan in (0, 2, 3, 5, 6):
```
```python
event.midiChan in (0, 2, 3, 5, 6, 7, 8):
```

[Edit][AddAt][`fl/device_LooperController.py`][Before]
```python
def OnIdle():
```
```python
MIC_OUT, MASTER = 21, 0


def ghost(on):
    # ghost record: the mic no longer reaches Master, Mobius still hears it
    mixer.setRouteToLevel(MIC_OUT, MASTER, 0.0 if on else UNITY)
    mixer.afterRoutingChanged()
    ui.setHintMsg("Ghost record %s" % ("on" if on else "off"))


def bus_level(value):
    mixer.setTrackVolume(TRACK_FX_IN, value / 127)
    ui.setHintMsg("Track bus level %d" % value)


def metronome(on):
    if bool(ui.isMetronomeEnabled()) != on:
        transport.globalTransport(midi.FPT_Metronome, 1)


```

[Edit][AddAt][`fl/device_LooperController.py`][Before]
```python
    elif n in (20, 21):
```
```python
    elif n == 83:
        event.handled = True
        ghost(event.data2 > 0)
    elif n == 84:
        event.handled = True
        bus_level(event.data2)
    elif n == 85:
        event.handled = True
        metronome(event.data2 > 0)
```

[New][`PROJECT.md`]
`````markdown
# DIY RC-505-style looper controller

State as of 1 January 2027. Mobius **build 47**, phase **7ak** (not tested yet).
Read this whole file and `docs/phase7.md` before changing anything.

## 1. Goal
A home-built hardware looper controller like a BOSS RC-505: Mobius 3 (VST in FL
Studio) with 8 tracks, mic and track effects in FL, 42 RGB LEDs.
**Mobius leads the tempo, FL follows.**

## 2. How to work with me
- Explain menu steps from the beginning. Say where each menu is.
- Don't guess menu names, APIs or parameter names. Check the docs, or say it is unverified.
- Do what I asked. I want 8 separate FL mixer tracks.
- Test one thing at a time, with a clear check for each step.
- Say whether code has been tested.
- Don't spend tokens on things that aren't needed. No memory, no tasks, don't run
  commands just to read files.
- Loop length rules belong in Mobius scripts, not on the board.
- Upload with `upload.ps1` (arduino-cli), not the Arduino IDE.
- **Never risk a board.** The box is glued shut.
- Old patches are moved (`[Move]`) to `Patches_Backup/`, not deleted.
- `MobiusAppDataFolderMirror/` is a copy of the live Mobius folder. Don't patch it.
- Don't remove features to work around the freeze without asking.
- Never edit `symbols.xml`, `static.xml` or `help.xml`.

## 3. Architecture
```
controls -> Pro Micro #1 --serial adapter--> PC bridge --USB serial--> Pro Micro #2
Pro Micro #2 --USB MIDI--> FL Studio + Mobius
Pro Micro #2 <--USB MIDI-- Mobius state and tempo, FL clock (LED beat pulse)
Pro Micro #2 --pin 6-----> 42 LEDs
```
One MIDI device shared by two apps (Windows MIDI Services, Windows 11 24H2 or later).

## 4. Files
| Path | Purpose |
|---|---|
| `firmware/looper_brain/` | #2: MIDI, gestures, config, SuperConfig, track bus, LEDs |
| `firmware/input_board/` | #1: scans controls |
| `bridge/` | Temporary: passes #1 data to #2 while FL runs; installer |
| `fl/device_LooperController.py` | Note filter, tempo, FX, ghost, bus level, metronome, SimFeedback trigger |
| `mobius/SimFeedback.msl` | State and position reports. Keep it tiny |
| `mobius/scripts/` | Record, halve, double, undo, redo, reverse, mute |
| `mobius/apply_settings.ps1` | Writes settings, bindings, one-line scripts into Mobius |
| `patches/` | Latest patch for `.apply.py`; older in `Patches_Backup/` (not in git) |
| `docs/` | `phase7.md` (decisions), `phase7_summary_v2.md` (design) |
| `Developer.Message.md`, `crash_tracelog.txt` | Kept until the crash is fixed |
| `upload.ps1`, `flash_serial.ps1`, `bootloader/` | Upload |
| `programmer/`, `flash_isp.ps1`, `dump/` | ISP recovery and original firmware of #1 |

Live Mobius folder: `%LOCALAPPDATA%\Circular Labs\Mobius`.

## 5. Status
### Confirmed
- LEDs, controls, upload to #1, 8 tracks on separate FL inserts, box audio into Mobius.
- FL follows the Mobius tempo. Recording with `P7Record`.
- 7ag-7aj: ring fill, pending blink, stop then overdub, halve / undo timing.

### In 7ak, not tested
- Config mode (7 parameters), SuperConfig, track bus, start/stop all, breathing ring.

### Not built
- Set tempo, tap, tempo source (waiting for the `Y` key probe).
- Action grid in bars (grid is Off / Subcycle / Cycle / Loop).
- Length rounding modes, knob pickup, ring ease, stick flash.
- Effect presets, parameter colours, force snap, move mode, bus compressor.

### Known problems
- Mobius 47 freezes at times. Not fixed, parked (`docs/phase7.md`, "Crash work").
- Build 45 is not usable. Stay on 47.
- `Move` corrections assume a 256 sample buffer in FL.

## 6. Hardware
2 big knobs, 6 small knobs, 8 sliders, 10 4-way sticks with push, 42 LEDs.
```
[BIG KNOB L]                                              [BIG KNOB R]
 [42]                                                      [33]
 [stick] [knob][knob][knob]          [knob][knob][knob] [stick]
  [41]    [40]  [39]  [38]            [37]  [36]  [35]    [34]
   slider x8
   LED ring x8   (track 1 = LEDs 1-4 ... track 8 = LEDs 29-32)
   stick x8
```
Ring order: lower left, top left, top right, lower right.
- #1: ATmega32U4, no USB port. Mux select pins 2-5. A0 track sticks, A2 big
  sticks, A1 knobs and sliders, pin 6 pushes.
- #2: LED data on pin 6, strip on its own 5 V 2 A supply (limit 1800 mA).
- #1 is powered only by the serial adapter. Never add a second 5 V source.
- Keep `checkBoot()` on #1. A crashing sketch on #2 may need the box opened.

## 7. MIDI (one device)
| Direction | Channel | Message |
|---|---|---|
| To Mobius | 1 | Note (track-1)*8 + action: 0 Record, 1 Overdub, 2 Mute, 3 Reset, 4 Undo, 5 Redo, 6 Halve, 7 Double. 64 transport stop |
| To Mobius | 3 | Note (track-1)*16 + n: 0-10 length, 11 start on unit, 12 free start, 13 bar start |
| To Mobius | 4 | Note (track-1)*4 + grid: off, subcycle, cycle, loop |
| To Mobius | 6 | Note (track-1)*2 + after record stop: play, overdub |
| To Mobius | 7 | Note (track-1)*8 + halve level |
| To Mobius | 8 | Notes 0-7 RestartOnce, 8-15 Reverse |
| To Mobius | 9 | Note (track-1)*8 + n: 0-2 type (Grid, Free, One-shot), 3-7 auto record 0-4 |
| To FL | 2 | CC 20-21 big knobs, 22-27 sends, 28-35 faders, 50-57 FX, 60-65 / 70-75 big sticks, 80/81 tempo, 82 restart, 83 ghost, 84 bus level, 85 metronome |
| From Mobius | 16 | CC 1-8 state, 11-18 position, 19/20 tempo, 21 downbeat, 71-78 script done |
| From FL | - | MIDI clock |
| FL to Mobius | 5 | Note 60 every 0.1 s runs SimFeedback (channel "Mobius Trigger", port 10) |

Track state: 0 empty, 1 record, 2 overdub, 3 mute, 4 play, 5 waiting.
Big stick CC order: Up, Down, Left, Right, Push, Push hold.
FL (F10): Arduino Leonardo input = controller type Looper Controller, output has
Send master sync on, External clock sync = none.

Script storage in unused track parameters: `slipTime` length, `speedStepRange`
type, `windowEdgeAmount` halve pieces, `windowSlideAmount` after stop.

## 8. Serial protocols
- #1 to #2: `A5 5A`, 36 x uint16, uint16 push bits, sum byte, 57600.
  #2 also takes `i` (replies `LOOPER`) and `r` (raw values).
- #2 to PC: stick events and a health line once a second.
- Bootloader: `S`, `P` + address + 128 data + checksum, `X`; replies `K`/`E`.
  A running sketch reboots into it on `BOOT!`.

## 9. FL mixer
| Insert | Name | Sends to |
|---|---|---|
| 1-8 | Track 1-8 | 10 and 11 (script sets the levels) |
| 9 | Mobius | Tracks |
| 10 | Track In | 15 |
| 11 | Track FX In (track bus) | 12 |
| 12-14 | Track FX 1-3 | next one, 14 to 15 |
| 15 | Track Out | Master |
| 16 | Mic | 17 |
| 17 | Mic In | 18 |
| 18-20 | Mic FX 1-3 | next one, 20 to 21 |
| 21 | Mic Out | Master, Mobius |

## 10. Applying changes (FL closed)
| Changed | Run |
|---|---|
| `firmware/looper_brain/` | `powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain` |
| `firmware/input_board/` | `powershell -ExecutionPolicy Bypass -File .\upload.ps1 input` |
| `bridge/` or `fl/` | `powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1` |
| `mobius/` | `powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1` |

## 11. Debugging
- Bridge log: `%LOCALAPPDATA%\LooperBridge.log`.
- Live board output: close FL, then `.\bridge\looper_bridge.ps1 -Test`.
- FL script errors: View > Script output.
- Mobius errors: `tracelog.txt` in the live Mobius folder.
- Scripts cannot read `syncTempo` (use `transportTempo`). Don't forward MIDI
  clock back to FL.
- MSL: don't start a calculation with a number or a bracket.
- MSL: after `wait cycle`, `loopFrame` can read as the loop's end.
- Keep `SimFeedback` free of variables and maths.
- `Divide`, `InstantMultiply` and `Move` run one audio block after the call.
  `Undo` and `Redo` run at once.
- A synced loop has one cycle per beat.

## 12. References
- Mobius: https://mobius-looper.github.io/doc-main/
- MSL: https://mobius-looper.github.io/doc-script/
- FL API: https://il-group.github.io/FL-Studio-API-Stubs/

## 13. Final phase: open the box (later)
0. Fix the Mobius freeze first.
1. Commit, and check everything works with the bridge.
2. Unplug the hub, open the box.
3. Wire #1 TXO to #2 RXI (pin 0), and GND to GND. Do not join VCC.
4. Keep the serial adapter connected: it powers #1 and uploads to it.
5. In `looper_brain.ino`, read frames from `Serial1` (57600). Keep `r` on USB.
6. Delete `bridge/`.
7. Make reset and ISP pins reachable; close with screws.
8. Test all controls and LEDs before closing.
`````

[New][`docs/phase7.md`]
```markdown
# Phase 7: decisions

Base design: `phase7_summary_v2.md`. Where this file differs, this file wins.
Status: `PROJECT.md`.

## Answers
| Q | Decision |
|---|---|
| 1 | Length rounds up, done in Mobius. Other rounding modes later. Length is per track. |
| 2 | Up on a muted loop overdubs while muted. Down on an empty track arms a muted record. |
| 3 | SuperConfig: hold mic stick Left and track stick Right together. |
| 4 | A track can loop on its own (Sync = Free, default track 8). It never leads. |
| 5 | Plugin ports: 1 input, 8 outputs. |
| 6 | Tempo knob 1 BPM per step, 53-180. Tap and stick may go outside. |
| 7 | Repeat speed removed. |
| 8 | LED limit 1800 mA. |
| 9 | Above 10 steps the colours repeat. |
| 11 | Mobius leads; its script sends the tempo and FL sets it. |
| 12 | 1 bar = 4 beats. |
| 13 | Super hold Down on any track stick clears all. |
| 14 | Reverse stays. Overdubbing in reverse is allowed. |

## Track sticks
| Action | Result |
|---|---|
| Up (at 50%) | Empty: record. Recording: stop. Loop: overdub on/off. One-shot: play once |
| Down | Mute on/off. Empty: arm muted record. One-shot: stop |
| Hold Down / super hold | Clear this track / clear all |
| Left / Right | Undo / redo |
| Hold Left / Right | Halve / double |
| Push | FX on/off |
| Hold Push | Config mode (all tracks) |

## Big sticks
| Action | Result |
|---|---|
| Left / Right | Slot (track side: 3 effects and the track bus) |
| Up / Down | Effect or parameter |
| Push | Config on/off |
| Track stick hold Up / Down | Start all / stop all |
| Track stick hold Left / Right | Grid of all tracks |

## Config mode (7ak)
| Group | Parameter | Values (default first) | Colour | Limit |
|---|---|---|---|---|
| Play | One-shot | Off, On (track 7: On) | White | Empty track only |
| Play | Reverse | Off, On | Purple | Needs a loop |
| Record | Auto record | Off, 1-4 | Red | |
| Record | Start | Beat, Bar | Orange | First loop ignores it |
| Record | Length | Auto, 1/8 ... 64 | Value colour | Not with auto record |
| Time | Grid | Loop, Off, Subcycle, Cycle | Value colour | Overdub only |
| Time | Sync | Grid, Free (track 8: Free) | Green | Empty track only |

## SuperConfig (7ak)
Settings 1-10, shown on the top LEDs from the left: Hold, Super hold, Config
hold, Idle, Press, Release, Knob deadzone, Brightness, Idle brightness, Intro.

## Track bus (7ak)
After record (play / overdub first, followers only), Free Start, Ghost record,
Metronome, Level, FX quantize (loop start).

## Halve, undo, redo
- Halve keeps the **first** piece and repeats it. The length never changes.
- Halve, undo and redo wait on a grid one level coarser than the halved piece.
- Doubles don't count towards the halve level.
- `Move` restores the position: +768 samples after halve, +256 after undo/redo
  (256 buffer).
- Halve holds made while waiting add up. Smallest piece about 1000 samples.
- Redo works only straight after undo.

## Effect colours (for the effects phase)
| Item | Delay (effect: purple) | Reverb (effect: blue) |
|---|---|---|
| Preset | White | White |
| Type | Purple | Purple |
| Size | - | Pink |
| Time | Red | Red |
| Feedback / Decay | Orange | Orange |
| Level | Yellow | Yellow |
| Dry | Green | Green |
| Wet | Blue | Blue |

## Rings
- Four LEDs always. Halving fills twice as fast.
- A waiting action blinks: overdub yellow, stop/play green, undo purple, redo
  cyan, halve/double white, FX orange.
- Recording with no tempo: slow breathing red (never a beat-like flash).
- Recording with a tempo: one LED per beat, round again.

## Crash work (parked until before the box is opened)
Mobius stops responding ("late on a refresh request"). Stay on build 47.

| Tried | Result |
|---|---|
| Sticks without waiting scripts | No freeze in a short test |
| `SimFeedback` off | No freeze, but unusable |
| Timed waits, no variables, FL trigger, reinstall | Still froze |
| Build 45 | Unusable |
| `-NoSettingScripts` | Still froze |
| `-PlainRecord` | No tempo control |
| `-NoWaitForLoopFeature` | No result yet |

7ak sends setting scripts only when a value changes and once when Mobius starts,
not before every record. Note whether the freeze gets rarer or worse.
Report for the developer: `Developer.Message.md`.
```

[Move][`patches/phase7aj.md`][`Patches_Backup/phase7aj.md`]

[End]
23 steps ok | New: 3, Delete: 0, Rename: 0, Move: 1, Duplicate: 0, AddAt: 7, ReplaceWith: 12, DeleteFrom: 0 -> 8 files written, 1 deleted

---

# 1. What this patch does

- **Breathing ring** for the first record (about 4 s per breath, not linked to any tempo).
- **Config mode:** One-shot, Reverse, Auto record, Start, Length, Grid, Sync. One-shot and Free can now be on any track.
- **SuperConfig:** 10 settings, saved on the board.
- **Track bus:** 4th slot of the right big stick.
- **Start all / stop all** on the right big stick.
- **Fewer scripts around recording:** settings are sent when they change, not before each record.
- **Files:** `PROJECT.md` and `docs/phase7.md` rewritten, `phase7aj.md` moved to `Patches_Backup`.

**Not in this patch.** Phase 7 is therefore not fully finished:

| Missing | Why |
|---|---|
| Set tempo, tap, tempo source | I don't know if a script can set `transportTempo`. The `Y` key tests it |
| Effect presets, parameter colours, force snap, move mode | They need FL plugin control that hasn't been tested |
| Bus compressor | No plugin chosen, so no parameter names |
| Grid in bars, other length rounding modes | Needs new script timing, which is risky with the freeze |
| Knob pickup, ring ease, stick flash | Left for later |

**Unverified guesses in the code** (the tests below check each one):

- Scripts can set `speedStepRange`, `recordThreshold`, `masterAcceptance` and `recordStart = "bar"`.
- FL accepts `ui.isMetronomeEnabled()`, `FPT_Metronome` and `mixer.setTrackVolume` as used here.

I did not delete `install_board.ps1`, `arduino/` or `Mobius Saved Preset.vstpreset`. I haven't seen what they contain.

---

# 2. How to apply and configure

## 2.1 Apply

1. Close FL Studio and the Arduino IDE.
2. Save this file as `patches\phase7ak.md`.
3. Open PowerShell in the project folder.

```powershell
git add -A
git commit -m "before 7ak"
python .apply.py patches\phase7ak.md . --dry
python .apply.py patches\phase7ak.md .
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
```

4. The dry run must print the summary line shown under `[End]`.
5. **Upload only if the compile passes.** If it fails, send me the error.

```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

6. Start FL and open your project. There is nothing to set by hand in Mobius.
7. In FL, press **F9** for the mixer. Check that insert 21 still sends to Master. Ghost record sets this send to 0 dB or silent.

## 2.2 Config mode (track sticks)

| Do this | Result |
|---|---|
| Hold Push on any track stick | Enter or leave config |
| Up / Down | Previous / next parameter, for all rings |
| Hold Up / Down | Previous / next group |
| Left / Right | Change the value of that track |
| Hold Left | Default |
| Hold Right | Value from before you entered |

On each new parameter the rings show its colour, go black, then show the value.

| Parameter | Colour | Ring shows |
|---|---|---|
| One-shot | White | Off: dark. On: 4 LEDs |
| Reverse | Purple | Off: dark. On: backwards chase |
| Auto record | Red | 0 to 4 LEDs |
| Start | Orange | 1 LED = Beat, 4 = Bar |
| Length | Blue, then value colour | Auto white, 1/8 purple, 1/4 blue, 1/2 cyan, 1 green, 2 lime, 4 yellow, 8 orange, 16 red, 32 pink, 64 blinking white |
| Grid | Yellow, then value colour | White Off, purple Subcycle, cyan Cycle, green Loop |
| Sync | Green | 4 LEDs = Grid, 1 = Free |

A ring that blinks red twice means the change isn't possible now. One-shot and Sync need an empty track. Reverse needs a loop.

## 2.3 SuperConfig

1. Push the **left** big stick Left and the **right** big stick Right.
2. Hold both for 3 seconds. The second stick must join within 1 second.
3. Let go.

| Do this | Result |
|---|---|
| Left stick Up / Down | Previous / next setting |
| Left stick hold Up / Down | Previous / next group |
| Left stick Left / Right | Change the value |
| Left big knob | Set the value directly |
| Left stick hold Left / Right | Default / value from before |
| Push either big stick, or repeat the combination | Save and leave |

The one white top LED shows the setting, counted from the left. The rings show the value as a bar.

| Top LED | Setting | Range | Default |
|---|---|---|---|
| 1 | Hold time | 0.3 to 10 s | 1 s |
| 2 | Super hold time | 0.5 to 10 s | 2 s |
| 3 | SuperConfig hold time | 1 to 10 s | 3 s |
| 4 | Idle after | 0 (never) to 60 min, 15 s steps | 60 s |
| 5 | Stick press | 30 to 100 | 75 |
| 6 | Stick release | 1 to 29 | 25 |
| 7 | Knob deadzone | 0 to 100 | 10 |
| 8 | Brightness | 10 to 100 | 100 |
| 9 | Idle brightness | 0 to 100 | 10 |
| 10 | Intro animation | Off, On | On |

Bar colour: cyan for settings 1-4, orange for 5-7, purple for 8-10.

## 2.4 Track bus

1. Move the **right** big stick Left or Right until the white top LED above it lights and no small LED is blue.
2. **Up / Down** picks a parameter. The stick LED shows its colour.
3. **Push** enters config. The stick LED blinks.
4. **Left / Right** changes the value. The 3 small LEDs show it.
5. **Push** leaves config. Left / Right then changes slot again.

| Parameter | Colour | Values |
|---|---|---|
| After record | Yellow | Off = play, On = overdub |
| Free Start | Orange | Off, On |
| Ghost record | Blue | Off, On |
| Metronome | Red | Off, On |
| Level | Green | Right big knob, or Left / Right |
| FX quantize | Purple | Off, On (waits for the loop start) |

---

# 3. How to test

Do these in order. Stop at the first failure and send me the result and `tracelog.txt`.

| # | Do this | Expected |
|---|---|---|
| 1 | Start FL and wait 5 s | Intro, then green flash. No script errors in Mobius |
| 2 | Clear all. Up on track 1 | Ring breathes slowly red |
| 3 | Up again | Loop plays, FL takes the tempo |
| 4 | Up on track 2, then Up after about a bar | Stops on the beat, plays |
| 5 | Up, Down, Left, Right, hold Left on track 2 | Overdub, mute, undo, redo, halve work as before |
| 6 | Track 8 empty: record, overdub | Free loop, FL tempo unchanged |
| 7 | Track 7: record, stop, Up | Quiet after the stop, then plays once |
| 8 | Hold Push, Up/Down through all parameters | Colours and values as in 2.2 |
| 9 | Config: One-shot On for empty track 3. Leave. Record, stop, Up | Behaves like test 7 |
| 10 | Config: One-shot Off for track 7. Record on it | Behaves like a normal track |
| 11 | Reverse On for a playing track, later Off | Audio reverses, position stays in time |
| 12 | Auto record 1 on empty track 4, Up, stay quiet, then clap | Red scan, records on the clap |
| 13 | Start = Bar on track 5, with a loop playing. Up | Recording starts on a bar |
| 14 | Length = 1 bar on track 6, with Start = Bar there too | Stops by itself after 1 bar |
| 15 | Grid = Off on track 1 | Overdub starts at once |
| 16 | Right big stick hold Down, then hold Up | All stop, then all return |
| 17 | SuperConfig: brightness 40, leave, unplug #2's USB and plug it in | Still dim |
| 18 | Bus: Ghost On, speak, record | Mic silent in speakers. The loop records muted |
| 19 | Bus: Ghost Off | Mic audible. The muted loop stays muted |
| 20 | Bus: Metronome, then Level | FL metronome toggles; insert 11 fader moves |
| 21 | Bus: After record On, record a follower, stop | Goes into overdub |
| 22 | Bus: FX quantize On, Push a playing track | Orange blink, switches at loop start |
| 23 | Clear all. In Mobius, press `Y` on the keyboard | Note whether the transport tempo shows 100 |

For test 23 the Mobius window must have keyboard focus.

**If many things fail at once,** look at Mobius first. A script that didn't load shows as an error there.

**To go back:**

```powershell
git reset --hard HEAD
```

Then run the three upload and apply commands from 2.1 again. The new one-line scripts and bindings stay in the live Mobius folder. To remove them, restore the files from the newest folder in `%LOCALAPPDATA%\Circular Labs\Mobius\Backups`.

---

# 4. What to do next

1. Run the tests and report them by number.
2. Test 23 decides the next patch. If the tempo changes, I can add tempo source, set tempo and tap.
3. After that: the effects work (presets, parameter colours, move mode). Start with one test of reading and writing a single plugin from FL.
4. Then the crash, and opening the box.

Start the next chat with:

> Read PROJECT.md and docs/phase7.md. Mobius 47, phase 7ak applied. Never risk a board. No memory, no tasks, give me only the next patch (.md).
> Test results: 1) ... 2) ...
> Test 23 (Y key): ...
