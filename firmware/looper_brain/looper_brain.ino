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
byte cycles[8];    // Mobius cycleCount: equal pieces in the loop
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

// track config mode and what it sets (saved in EEPROM 4-12)
const byte LEN_MAX = 10;  // 0 Auto, 1 = 1/8 bar ... 10 = 64 bars
byte lenSel[8], lenBefore[8];
bool freeStart, freeBefore, cfgOn;
byte cfgParam;            // 0 Length, 1 Free Start
byte dubQ = 3;            // overdub waits for: 0 nothing, 1 subcycle, 2 cycle, 3 loop
uint32_t recDue[8];       // Record note waiting to be sent
byte doubled[8];          // how many times each loop was doubled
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

void sendSetting(byte n) {  // channel 3: preset length and free start
  midiOut++;
  MidiUSB.sendMIDI({0x09, 0x92, n, 127});
  MidiUSB.sendMIDI({0x08, 0x82, n, 0});
}

void sendDubQ(byte i) {  // channel 4: overdub quantize of one track
  midiOut++;
  byte n = i * 4 + dubQ;
  MidiUSB.sendMIDI({0x09, 0x93, n, 127});
  MidiUSB.sendMIDI({0x08, 0x83, n, 0});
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
  sendNote(6, i * 8 + min((int)h, 7));  // halve level only: doubles don't count
  actNote[i] = action;
  actDue[i] = millis() + 10;
}

// ---------- MIDI in ----------
void saveSettings() {
  EEPROM.update(0, 0x4D);
  EEPROM.update(1, holdMs / 20);
  EEPROM.update(2, pressPct);
  EEPROM.update(3, releasePct);
}

void loadSettings() {
  for (byte i = 0; i < 8; i++) if (EEPROM.read(4 + i) <= LEN_MAX) lenSel[i] = EEPROM.read(4 + i);
  freeStart = EEPROM.read(12) == 1;
  if (EEPROM.read(13) < 4) dubQ = EEPROM.read(13);
  if (EEPROM.read(0) != 0x4D) return;  // 0x4D: ignores the old 90/10 values
  holdMs = EEPROM.read(1) * 20;
  pressPct = EEPROM.read(2);
  releasePct = EEPROM.read(3);
}

void setMode(byte i, byte v) {
  if (v == M_REC && mode[i] != M_REC) recStart[i] = millis();
  // Mobius keeps the mute itself; the flag only drives the dim blue ring
  if (mode[i] == M_REC && v != M_REC) startMuted[i] = false;
  if (v != mode[i] && pendMode[i]) pendAt[i] = 0;
  if (v != M_REC) stopAsked[i] = false;
  if (v == M_DUB && thenDub[i]) {  // P7Record turned quantize off: restore it
    thenDub[i] = false;
    sendDubQ(i);
  }
  mode[i] = v;
  if (v == M_EMPTY) {
    doubled[i] = halfAt[i] = 0;
    memset(halves[i], 0, sizeof(halves[i]));
    pendAt[i] = 0;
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
      if (n >= 1 && n <= 8 && v <= M_WAIT) setMode(n - 1, v);
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
      else if (n >= 31 && n <= 38) cycles[n - 31] = v;
      else if (n >= 41 && n <= 48) {
        if (v) doubled[n - 41]++;
        else if (doubled[n - 41]) doubled[n - 41]--;
      }
      else if (n == 19) tempoHi = v;
      else if (n >= 71 && n <= 78) actionDone(n - 71, v);
      else if (n == 20) { sentTempo = tempoHi * 128 + v; sendTempo(); }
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

void saveConfig() {
  for (byte i = 0; i < 8; i++) EEPROM.update(4 + i, lenSel[i]);
  EEPROM.update(12, freeStart);
}

void toggleConfig() {
  cfgOn = !cfgOn;
  if (cfgOn) {
    memcpy(lenBefore, lenSel, 8);
    freeBefore = freeStart;
    cfgParam = 0;
  }
}

// Up/Down: parameter (all tracks). Left/Right: value. Hold Left: default,
// hold Right: value from before config.
void configAction(byte i, byte d, bool hold) {
  if (d == D_UP || d == D_DOWN) {
    if (hold) return;
    cfgParam ^= 1;
    for (byte g = 0; g < 8; g++) flash(g, cfgParam ? CRGB(255, 80, 0) : CRGB(255, 255, 255));
    return;
  }
  bool right = d == D_RIGHT;
  if (cfgParam == 0) {
    if (hold) lenSel[i] = right ? lenBefore[i] : 0;
    else lenSel[i] = (lenSel[i] + (right ? 1 : LEN_MAX)) % (LEN_MAX + 1);
    sendSetting(i * 16 + lenSel[i]);
  } else {  // Free Start is one setting for all tracks
    freeStart = hold ? (right && freeBefore) : right;
  }
  saveConfig();
}

// Lengths and tempo are handled by mobius/scripts/P7Record.msl.
void trackUp(byte i) {
  bool record = mode[i] == M_EMPTY || mode[i] == M_REC || mode[i] == M_WAIT;
  // on the one-shot track, N_DUB plays the loop once and changes nothing
  if (record || i != ONE_SHOT) redoLeft[i] = 0;
  if (mode[i] == M_EMPTY) {  // settings first, Record 10 ms later
    sendSetting(i * 16 + lenSel[i]);
    bool loops = false;  // with no loop there is no leader to follow
    for (byte t = 0; t < 6; t++) loops |= mode[t] != M_EMPTY;
    sendSetting(i * 16 + 11 + (freeStart && loops));
    if (i != ONE_SHOT) sendDubQ(i);
    sendNote(5, i * 2);  // forget "overdub after the stop"
    recDue[i] = millis() + 10;
  } else if (mode[i] == M_REC && i < ONE_SHOT) {
    if (!stopAsked[i]) {  // stop: the length rounds up
      stopAsked[i] = true;
      thenDub[i] = false;  // later: the track bus picks this default
      pend(i, CRGB(0, 255, 70), true);
      tapNote(i * 8 + N_REC);
    } else {              // pressed again meanwhile: overdub after the stop
      thenDub[i] = !thenDub[i];  // every further press swaps overdub and play
      sendNote(5, i * 2 + thenDub[i]);
      pend(i, thenDub[i] ? CRGB(255, 190, 0) : CRGB(0, 255, 70), true);
    }
  } else {
    if (!record && i != ONE_SHOT && (mode[i] == M_PLAY || mode[i] == M_DUB)) {
      if (pendAt[i] && pendMode[i]) pendAt[i] = 0;  // second press cancels
      else pend(i, mode[i] == M_PLAY ? CRGB(255, 190, 0) : CRGB(0, 255, 70), true);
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
  if (d == D_PUSH && !hold) {
    fxSend[i] = !fxSend[i];
    sendCC(50 + i, fxSend[i] ? 127 : 0);
    flash(i, fxSend[i] ? CRGB(255, 80, 0) : CRGB(255, 255, 255));
  } else if (d == D_DOWN) {
    if (hold) clearTrack(i);
    else if (i != ONE_SHOT || mode[i] != M_MUTE) {  // one-shot Down only stops
      if (empty) startMuted[i] = !startMuted[i];
      // P7Mute ends an overdub at once, then mutes
      tapNote(i * 8 + N_MUTE);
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

void bigAction(byte side, byte d, bool hold) {  // 0 mic, 1 track
  if (hold && side == 1 && (d == D_LEFT || d == D_RIGHT)) {  // overdub quantize
    dubQ = (dubQ + (d == D_RIGHT ? 1 : 3)) % 4;
    EEPROM.update(13, dubQ);
    for (byte i = 0; i < 8; i++) if (i != ONE_SHOT) sendDubQ(i);
    const CRGB COL[4] = {CRGB(255, 255, 255), CRGB(130, 0, 255),
                         CRGB(0, 200, 255), CRGB(0, 255, 70)};
    flash(9, COL[dubQ]);
    return;
  }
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
      if (cfgOn) configAction(s, D_UP, false);
      else trackUp(s);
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
  } else if (stage[s] == 1 && !cfgOn && s < 8 && d == D_DOWN && now - since[s] >= SUPER_MS) {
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
  bool leader = false;  // a finished loop on tracks 1-6 means there is a tempo
  for (byte t = 0; t < 6; t++) leader |= mode[t] == M_DUB || mode[t] == M_MUTE || mode[t] == M_PLAY;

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
    if (m == M_REC && !leader) {  // no tempo yet: the whole ring flashes
      if (now % 400 < 200) fill_solid(ring, 4, CRGB(255, 0, 0));
      continue;
    }
    uint32_t len = 4UL * beatMs;
    // cycleCount can't tell the halve level: a synced loop has one cycle per beat
    byte h = m == M_REC ? 0 : halves[i][halfAt[i]];
    byte used = 4;  // always the whole ring; each halve makes it fill twice as fast
    byte at = (uint16_t)pos[i] * (1 << h) % 128;
    byte step = (m == M_REC ? (now - recStart[i]) % len * 8 / len : at * 2 * used / 128) + 1;
    CRGB base = m == M_REC ? CRGB(255, 0, 0) : m == M_DUB ? CRGB(255, 190, 0)
              : m == M_MUTE ? CRGB(0, 40, 255) : CRGB(0, 255, 70);
    if (pendAt[i] && now - pendAt[i] > 180000UL) pendAt[i] = 0;
    if (pendAt[i] && now % 160 < 80) base = pendColor[i];
    for (byte j = 0; j < used; j++) {
      byte level = step >= 2 * j + 2 ? 255 : step == 2 * j + 1 ? 100 : 0;
      ring[j] = base;
      ring[j].nscale8(level).nscale8(m == M_MUTE ? 255 : pulse);
    }
  }

  if (cfgOn) {  // rings show the value. Length: colour = value, 64 bars blinks white
    const CRGB COL[LEN_MAX + 1] = {
      CRGB(255, 255, 255), CRGB(130, 0, 255), CRGB(0, 40, 255), CRGB(0, 200, 255),
      CRGB(0, 255, 70), CRGB(130, 255, 0), CRGB(255, 190, 0), CRGB(255, 80, 0),
      CRGB(255, 0, 0), CRGB(255, 0, 110), CRGB(255, 255, 255)};
    for (byte i = 0; i < 8; i++) {
      CRGB *ring = leds + i * 4;
      fill_solid(ring, 4, CRGB::Black);
      if (cfgParam) {
        if (freeStart) fill_solid(ring, 4, CRGB(255, 80, 0));
        else ring[0] = CRGB(255, 80, 0);
      } else if (lenSel[i] < LEN_MAX || now % 400 < 200) fill_solid(ring, 4, COL[lenSel[i]]);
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
  bool loops = false;
  for (byte i = 0; i < 6; i++) loops |= mode[i] != M_EMPTY;
  if (!loops) sentTempo = 0;
  else if (sentTempo && millis() - tempoAt > 2000) sendTempo();  // for a restarted FL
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