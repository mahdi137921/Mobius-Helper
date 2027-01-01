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
// knob deadzone, brightness %, idle brightness %, intro, knob pickup, ring ease,
// ring tempo flash, stick tempo flash
enum { S_HOLD, S_SUPER, S_CHOLD, S_IDLE, S_PRESS, S_RELEASE, S_DEAD, S_BRIGHT, S_DIM, S_INTRO,
       S_PICK, S_EASE, S_RFLASH, S_SFLASH, S_COUNT };
const byte S_MIN[S_COUNT]  = {3, 5, 10, 0, 30, 1, 0, 10, 0, 0, 0, 0, 0, 0};
const byte S_MAX[S_COUNT]  = {100, 100, 100, 240, 100, 29, 100, 100, 100, 1, 1, 3, 1, 1};
const byte S_STEP[S_COUNT] = {1, 1, 1, 1, 5, 1, 5, 5, 5, 1, 1, 1, 1, 1};
const byte S_DEF[S_COUNT]  = {10, 20, 30, 4, 75, 25, 10, 100, 10, 1, 0, 0, 0, 1};
byte sv[S_COUNT], superBefore[S_COUNT];
bool superOn;
byte superSel;

// Track states, as sent by mobius/SimFeedback.msl
const byte M_EMPTY = 0, M_REC = 1, M_DUB = 2, M_MUTE = 3, M_PLAY = 4, M_WAIT = 5;
byte mode[8], pos[8];
uint16_t posTime[8];          // when the last position arrived
byte posStep[8], posGap[8];   // how far it moved, and in how many ms
byte redoLeft[8];  // undos that can still be redone; a new action clears it
uint32_t recStart[8];
bool fxSend[8], startMuted[8], fxWait[8];
byte fxChan[2];    // 0-2 effect slots; track side 3 = track bus
bool fxConfig[2];

// ---------- per track settings ----------
const byte K_GRID = 0, K_FREE = 1, K_SHOT = 2;
const byte LEN_MAX = 9;  // 0 Auto, 1 = 1/8 bar ... 9 = 32 bars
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
enum { B_AFTER, B_FREE, B_GHOST, B_METRO, B_LEVEL, B_FXQ, B_GRID, B_COUNT };
const byte B_DEF[B_COUNT] = {0, 0, 0, 0, 127, 0, 3};
byte bus[B_COUNT] = {0, 0, 0, 0, 127, 0, 3};  // level 127 = 0 dB
byte busParam;
byte busBefore[B_COUNT];  // values when bus config was entered
byte busSaved[B_COUNT];   // values when bus config was last left
byte beatNo;  // 0 = first beat of the bar
bool metroTouched, levelTouched;
// grid values: 0 off, 1 subcycle, 2 cycle, 3 loop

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

bool playing() {  // any loop at all, muted too: the box is not idle
  for (byte t = 0; t < 8; t++)
    if (mode[t] != M_EMPTY) return true;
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
  sendCC(86, sv[S_PICK] ? 127 : 0);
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
    if (p.byte1 == 0xFA) { ticks = 0; beatNo = 3; }
    else if (p.byte1 == 0xF8) {
      if (now - lastTick < 5) continue;  // duplicate tick
      if (now - lastTick > 500) ticks = 0;
      lastTick = now;
      if (ticks == 0) {
        uint32_t d = now - beatAt;
        if (d > 200 && d < 2000) beatMs = d;
        beatAt = now;
        beatNo = (beatNo + 1) % 4;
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
        uint16_t gap = (uint16_t)now - posTime[t];
        posGap[t] = gap > 255 ? 255 : gap;
        posStep[t] = (v - pos[t]) & 127;
        posTime[t] = now;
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
  bus[B_GRID] = stored(13, 0, 3, 3);
  for (byte i = 0; i < 8; i++) {
    lenSel[i] = min(stored(4 + i, 0, 10, 0), LEN_MAX);  // an old 64 becomes 32
    ttype[i] = stored(16 + i, 0, 2, i == 6 ? K_SHOT : i == 7 ? K_FREE : K_GRID);
    autoRec[i] = stored(24 + i, 0, 4, 0);
    startBar[i] = stored(32 + i, 0, 1, 0);
    grid[i] = stored(40 + i, 0, 3, bus[B_GRID]);
    sentStart[i] = 11;
  }
  bus[B_FREE] = stored(12, 0, 1, 0);
  bus[B_AFTER] = stored(14, 0, 1, 0);
  bus[B_FXQ] = stored(15, 0, 1, 0);
  memcpy(busSaved, bus, B_COUNT);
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
  else if (right) { if (v < P_MAX[cfgParam]) v++; }  // values stop at both ends
  else if (v) v--;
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
    // muted: RestartOnce. Already playing: only jump to the start (P7Again),
    // because a second RestartOnce logs event errors in Mobius
    sendNote(7, m == M_PLAY ? 16 + i : i);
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

void setGridAll(byte v) {
  EEPROM.update(13, v);
  for (byte i = 0; i < 8; i++) { grid[i] = v; dirty[i] |= SY_GRID; saveTrack(i); }
}

// with pickup on, a knob must reach or pass the current value first
bool pickup(int from, int to, int cur, byte slack) {
  return !sv[S_PICK] || abs(to - cur) <= slack || (long)(from - cur) * (to - cur) <= 0;
}

void busSet(int v) {
  if (busParam == B_LEVEL) v = constrain(v, 0, 127);
  else if (busParam == B_GRID) v = constrain(v, 0, 3);
  else v = v > 0;
  if (v == bus[busParam]) return;
  bus[busParam] = v;
  if (busParam == B_FREE) EEPROM.update(12, v);
  else if (busParam == B_AFTER) EEPROM.update(14, v);
  else if (busParam == B_FXQ) EEPROM.update(15, v);
  else if (busParam == B_GHOST) sendCC(83, v ? 127 : 0);
  else if (busParam == B_METRO) { metroTouched = true; sendCC(85, v ? 127 : 0); }
  else if (busParam == B_GRID) setGridAll(v);
  else { levelTouched = true; sendCC(84, v); }
}

void busChange(bool up) {
  int step = busParam == B_LEVEL ? 6 : 1;
  if (busParam == B_LEVEL || busParam == B_GRID) busSet(bus[busParam] + (up ? step : -step));
  else busSet(up);
}

void busKnob(byte from, byte to) {  // on/off: lower half off, upper half on
  // knob travel split evenly between the values
  byte n = busParam == B_LEVEL ? 128 : busParam == B_GRID ? 4 : 2;
  int v = (uint16_t)to * n / 128;
  if (pickup((uint16_t)from * n / 128, v, bus[busParam], n == 128 ? 3 : 0)) busSet(v);
}

void bigAction(byte side, byte d, bool hold) {  // 0 mic, 1 track
  if (hold && side == 1 && (d == D_UP || d == D_DOWN)) {  // start / stop all
    allTracks(d == D_UP);
    return;
  }
  // hold Left: default. Hold Right: in config the value from entry,
  // outside config the value from when config was last left
  if (hold && (d == D_LEFT || d == D_RIGHT)) {
    bool right = d == D_RIGHT;
    if (side == 1 && fxChan[1] == 3)
      busSet(!right ? B_DEF[busParam] : fxConfig[1] ? busBefore[busParam] : busSaved[busParam]);
    else  // effect parameters live in FL
      sendCC((side ? 76 : 66) + right, 8 + (fxConfig[side] ? 4 : 0) + fxChan[side]);
    return;
  }
  if (hold && d != D_PUSH) return;
  if (side == 1 && fxChan[1] == 3 && !hold) {  // track bus: all on this board
    if (d == D_PUSH) {
      fxConfig[1] = !fxConfig[1];
      if (fxConfig[1]) memcpy(busBefore, bus, B_COUNT);
      else memcpy(busSaved, bus, B_COUNT);
    }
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

// the knob travel is split evenly between all values of a setting
int knobS(byte k, byte v) {
  byte n = (S_MAX[k] - S_MIN[k]) / S_STEP[k] + 1;
  return S_MIN[k] + (int)((uint16_t)v * n / 128) * S_STEP[k];
}

void toggleSuper() {
  superOn = !superOn;
  if (superOn) {
    memcpy(superBefore, sv, S_COUNT);
    cfgOn = false;
  } else {
    sendCC(86, sv[S_PICK] ? 127 : 0);
    for (byte k = 0; k < S_COUNT; k++) EEPROM.update(64 + k, sv[k]);
  }
}

// Mic stick: Up/Down setting (hold: group), Left/Right value,
// hold Left default, hold Right value from before. Push either big stick: exit.
void superAction(byte s, byte d, bool hold) {
  if (s < 8) return;
  if (d == D_PUSH) { toggleSuper(); return; }  // either big stick
  if (s != 8) return;
  if (d == D_UP || d == D_DOWN) {
    if (hold) {  // groups: 0 timing, 4 sticks and knobs, 7 LEDs, 10 feel
      byte g = superSel < 4 ? 0 : superSel < 7 ? 1 : superSel < 10 ? 2 : 3;
      g = (g + (d == D_DOWN ? 1 : 3)) % 4;
      superSel = g == 0 ? 0 : g == 1 ? 4 : g == 2 ? 7 : 10;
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
  else if (cfgOn && d == D_PUSH && s < 8) toggleConfig();  // a track stick leaves config
  else if (s < 8) trackAction(s, d, hold);
  else bigAction(s - 8, d, hold);
  Serial.print(F("stick ")); Serial.print(s + 1);
  Serial.print(F(" dir ")); Serial.print(d);
  Serial.println(hold ? F(" hold") : F(" press"));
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
    for (byte i = 0; i < 8; i++) clearTrack(i);  // super hold: clear all
    tapNote(64);  // stop the transport, so the next first loop is free again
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
    byte old = potValue[i] == 255 ? v : potValue[i];
    potValue[i] = v;
    lastAct = millis();
    if (i == 0 && superOn) {
      int to = knobS(superSel, v);
      if (pickup(knobS(superSel, old), to, sv[superSel], 0)) setS(superSel, to);
    } else if (i == 1 && fxChan[1] == 3) busKnob(old, v);  // right big knob on the bus
    else sendCC(20 + i, v);
  }
}

// ---------- LEDs (numbers below are LED number - 1) ----------
const CRGB VAL[LEN_MAX + 1] = {
  CRGB(255, 255, 255), CRGB(130, 0, 255), CRGB(0, 40, 255), CRGB(0, 200, 255),
  CRGB(0, 255, 70), CRGB(130, 255, 0), CRGB(255, 190, 0), CRGB(255, 80, 0),
  CRGB(255, 0, 0), CRGB(255, 0, 110)};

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
    else { n = 4; c = VAL[v]; }
    fill_solid(ring, n, c);
  }
}

void renderSuper() {  // top LEDs, left to right: which setting. Rings: its value
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  CRGB c = superSel < 4 ? CRGB(0, 200, 255) : superSel < 7 ? CRGB(255, 80, 0)
         : superSel < 10 ? CRGB(130, 0, 255) : CRGB(0, 255, 70);
  byte n = (long)(sv[superSel] - S_MIN[superSel]) * 32 / (S_MAX[superSel] - S_MIN[superSel]);
  fill_solid(leds, n, c);
  if (!n) { leds[0] = c; leds[0].nscale8(30); }
  // 10 top LEDs: settings 11-13 reuse the first three, in pink
  if (superSel < 10) leds[41 - superSel] = CRGB(255, 255, 255);
  else leds[51 - superSel] = CRGB(255, 0, 110);
}

void render() {
  uint32_t now = millis();
  if (superOn || cfgOn || playing()) lastAct = now;  // not idle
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
    // waiting one-shot: outer LEDs breathe, dim red if empty, blue if loaded
    if (ttype[i] == K_SHOT && (m == M_EMPTY || (m == M_MUTE && !pendAt[i]))) {
      ring[0] = m == M_EMPTY ? CRGB(255, 0, 0) : CRGB(0, 40, 255);
      ring[0].nscale8(m == M_EMPTY ? beatsin8(15, 8, 60) : beatsin8(15, 20, 255));
      ring[3] = ring[0];
      continue;
    }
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
    // estimate the position between Mobius reports (1024 = the whole loop)
    uint16_t el = (uint16_t)now - posTime[i];
    if (el > posGap[i]) el = posGap[i];
    uint32_t p = pos[i] * 8;
    if (posGap[i] && posStep[i] < 64) p += (uint32_t)posStep[i] * 8 * el / posGap[i];
    uint16_t fill = m == M_REC ? (now - recStart[i]) % len * 1024 / len : (p << h) % 1024;
    const uint16_t EASE[4] = {0, 64, 128, 256};
    int w = EASE[sv[S_EASE]];  // how early the next LED starts to fade in
    CRGB base = m == M_REC ? CRGB(255, 0, 0) : m == M_DUB ? CRGB(255, 190, 0)
              : m == M_MUTE ? CRGB(0, 40, 255) : CRGB(0, 255, 70);
    if (pendAt[i] && now - pendAt[i] > 180000UL) pendAt[i] = 0;
    if (pendAt[i] && now % 160 < 80) base = pendColor[i];
    for (byte j = 0; j < 4; j++) {
      int d = (int)fill - j * 256 + w;
      byte level = d < 0 ? 0 : d >= w ? 255 : (long)d * 255 / w;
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
                                CRGB(255, 0, 0), CRGB(0, 255, 70), CRGB(130, 0, 255),
                                CRGB(255, 255, 255)};
    byte n = busParam == B_LEVEL ? (bus[B_LEVEL] * 3 + 63) / 127
           : busParam == B_GRID ? bus[B_GRID] : bus[busParam] * 3;
    leds[KNOB[1]] = CRGB(255, 255, 255);
    leds[JOY[1]] = BCOL[busParam];
    if (fxConfig[1] && now % 600 < 300) leds[JOY[1]] = CRGB::Black;
    for (byte j = 0; j < 3; j++) leds[SMALL[1][j]] = j < n ? BCOL[busParam] : CRGB(25, 35, 45);
  }

  if (sv[S_SFLASH] && leader && now - beatAt < 120) {  // red beat, blue bar
    for (byte s = 0; s < 2; s++)
      if (!fxConfig[s] && !(s == 1 && fxChan[1] == 3))
        leds[JOY[s]] = beatNo ? CRGB(255, 0, 0) : CRGB(0, 40, 255);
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