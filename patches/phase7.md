# Phase 7 (stage A): new stick actions, FX routing, clean-up, tests

Not compiled, not run. Save as `patches\phase7.md`. Read "What to do next" after `[End]`.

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

uint16_t holdMs = DEFAULT_HOLD_MS;
byte pressPct = DEFAULT_PRESS_PCT, releasePct = DEFAULT_RELEASE_PCT;

// Track states, as sent by mobius/SimFeedback.msl
const byte M_EMPTY = 0, M_REC = 1, M_DUB = 2, M_MUTE = 3, M_PLAY = 4, M_WAIT = 5;
byte mode[8], pos[8];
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
  // muted record: mute as soon as the recording has ended
  if (mode[i] == M_REC && (v == M_PLAY || v == M_DUB) && startMuted[i]) {
    if (v == M_DUB) tapNote(i * 8 + N_DUB);
    tapNote(i * 8 + N_MUTE);
    startMuted[i] = false;
  }
  mode[i] = v;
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
      if (n >= 1 && n <= 8 && v <= M_WAIT) setMode(n - 1, v);
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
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
  flash(i, CRGB(255, 0, 0), F_TWICE);
}

void trackUp(byte i) {
  bool record = mode[i] == M_EMPTY || mode[i] == M_REC || mode[i] == M_WAIT;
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
    else if (empty) startMuted[i] = !startMuted[i];
    else {
      if (mode[i] == M_DUB) tapNote(i * 8 + N_DUB);  // stop overdub before muting
      tapNote(i * 8 + N_MUTE);
    }
  } else if (d == D_LEFT && !empty) {
    tapNote(i * 8 + (hold ? N_HALVE : N_UNDO));
    if (hold) flash(i, CRGB::Black, F_HALVE);
    else flash(i, CRGB(130, 0, 255), F_TWICE);
  } else if (d == D_RIGHT && !empty) {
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
    byte step = (m == M_REC ? (now - recStart[i]) % len * 8 / len : pos[i] / 16) + 1;
    CRGB base = m == M_REC ? CRGB(255, 0, 0) : m == M_DUB ? CRGB(255, 190, 0)
              : m == M_MUTE ? CRGB(0, 40, 255) : CRGB(0, 255, 70);
    for (byte j = 0; j < 4; j++) {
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
}
```

[Edit][ReplaceWith][`firmware/looper_brain/config.h`]
```cpp
// Calibration, copied from looper-config.json
```
```cpp
// Calibration of this box, and default settings
```

[Edit][ReplaceWith][`firmware/looper_brain/config.h`]
```cpp
const byte DEFAULT_PRESS_PCT = 90;
const byte DEFAULT_RELEASE_PCT = 10;
#define MAX_MA 1000  // set to suit the LED supply
```
```cpp
const byte DEFAULT_PRESS_PCT = 75;
const byte DEFAULT_RELEASE_PCT = 25;
const byte UP_PCT = 50;           // track Up (record) fires here
const uint16_t SUPER_MS = 2000;   // super hold Down: clear all
#define MAX_MA 1800               // LEDs have their own 2 A supply
```

[New][`fl/device_LooperController.py`]
```python
# name=Looper Controller
# Keeps FL from playing the looper notes, switches each track between its dry
# and FX route, and drives the effects from the two big sticks and big knobs.
import general
import midi
import mixer
import plugins
import ui

TRACKS = ((18, 19, 20), (12, 13, 14))  # side 0 = mic, side 1 = track
NAMES = ("Mic FX", "Track FX")
TRACK_IN, TRACK_FX_IN = 10, 11
UNITY = 0.8  # FL API: 0.8 is the default send level

chan = [0, 0]
config = [False, False]
slot_of = {}    # insert -> selected slot
param_of = {}   # (insert, slot) -> selected parameter
last_knob = [None, None]


def track_fx(track, on):
    # both routes must already exist on the track
    mixer.setRouteToLevel(track, TRACK_IN, 0.0 if on else UNITY)
    mixer.setRouteToLevel(track, TRACK_FX_IN, UNITY if on else 0.0)
    mixer.afterRoutingChanged()
    ui.setHintMsg("Track %d FX %s" % (track, "on" if on else "off"))


def used_slots(track):
    return [s for s in range(10) if plugins.isValid(track, s)]


def current(side):
    track = TRACKS[side][chan[side]]
    slots = used_slots(track)
    if not slots:
        return track, None
    if slot_of.get(track) not in slots:
        slot_of[track] = slots[0]
    return track, slot_of[track]


def step_param(track, slot, start, step):
    count = min(plugins.getParamCount(track, slot), 4096)
    for i in range(1, count + 1):
        p = (start + step * i) % count
        if plugins.getParamName(p, track, slot):
            return p
    return None


def current_param(track, slot):
    if (track, slot) not in param_of:
        param_of[(track, slot)] = step_param(track, slot, -1, 1)
    return param_of[(track, slot)]


def show(side, note=""):
    track, slot = current(side)
    text = "%s %d" % (NAMES[side], chan[side] + 1)
    if slot is None:
        ui.setHintMsg(text + ": no plugin in this insert")
        return
    text += " | " + plugins.getPluginName(track, slot)
    p = current_param(track, slot)
    if p is not None:
        value = plugins.getParamValue(p, track, slot)
        text += " | %s %d%%" % (plugins.getParamName(p, track, slot), round(value * 100))
    if config[side]:
        text += " [config]"
    ui.setHintMsg(text + note)


def set_enabled(track, slot, on):
    event_id = mixer.getTrackPluginId(track, slot) + midi.REC_Plug_Mute
    general.processRECEvent(event_id, 1 if on else 0,
                            midi.REC_UpdateValue | midi.REC_UpdateControl)


def stick(side, code, state):
    config[side] = bool(state & 4)
    chan[side] = min(state & 3, 2)
    track, slot = current(side)
    note = ""
    if slot is not None and code in (0, 1):
        step = -1 if code == 0 else 1
        if config[side]:
            p = current_param(track, slot)
            if p is not None:
                param_of[(track, slot)] = step_param(track, slot, p, step)
        else:
            slots = used_slots(track)
            slot_of[track] = slots[(slots.index(slot) + step) % len(slots)]
    elif slot is not None and code in (2, 3) and config[side]:
        set_enabled(track, slot, code == 2)
        note = " : ON" if code == 2 else " : OFF"
    show(side, note)


def knob(side, value):
    first = last_knob[side] is None
    last_knob[side] = value
    if first:  # the position sent at power-up must not move a parameter
        return
    track, slot = current(side)
    if slot is not None:
        p = current_param(track, slot)
        if p is not None:
            plugins.setParamValue(value / 127, p, track, slot)
    show(side)


def OnMidiMsg(event):
    if event.midiId in (0x80, 0x90) and event.midiChan == 0:
        event.handled = True
        return
    if event.midiId != 0xB0 or event.midiChan != 1:
        return
    n = event.data1
    if n in (20, 21):
        event.handled = True
        knob(n - 20, event.data2)
    elif 50 <= n <= 57:
        event.handled = True
        track_fx(n - 49, event.data2 > 0)
    elif 60 <= n <= 65 or 70 <= n <= 75:
        event.handled = True
        side = 0 if n < 70 else 1
        stick(side, n - (60 if side == 0 else 70), event.data2)
```

[New][`mobius/SimFeedback.msl`]
```
#name SimFeedback
#meta periodic 1

// every 0.1 s, report each track on MIDI channel 16 (15 counting from 0)
// CC 1-8 = state, CC 11-18 = loop position
// state: 0 empty, 1 record, 2 overdub, 3 mute, 4 play, 5 waiting
in all {
  var code = 4
  if mode == "Reset" { code = 0 }
  else if mode == "Record" { code = 1 }
  else if mode == "Overdub" { code = 2 }
  else if mode == "Mute" { code = 3 }
  else if mode == "Synchronize" or mode == "Threshold" { code = 5 }

  var pos = 0
  if loopFrames > 0 { pos = ScaleRange(loopFrame loopFrames 127) }

  MidiOut("control" 15 trackNumber code)
  MidiOut("control" 15 (trackNumber + 10) pos)
}
```

[New][`MobiusAppDataFolder/scripts/SimFeedback.msl`]
```
#name SimFeedback
#meta periodic 1

// every 0.1 s, report each track on MIDI channel 16 (15 counting from 0)
// CC 1-8 = state, CC 11-18 = loop position
// state: 0 empty, 1 record, 2 overdub, 3 mute, 4 play, 5 waiting
in all {
  var code = 4
  if mode == "Reset" { code = 0 }
  else if mode == "Record" { code = 1 }
  else if mode == "Overdub" { code = 2 }
  else if mode == "Mute" { code = 3 }
  else if mode == "Synchronize" or mode == "Threshold" { code = 5 }

  var pos = 0
  if loopFrames > 0 { pos = ScaleRange(loopFrame loopFrames 127) }

  MidiOut("control" 15 trackNumber code)
  MidiOut("control" 15 (trackNumber + 10) pos)
}
```

[New][`mobius/phase7.mcl`]
```
session active
resetMode content
loopCount 1

bindings Base
type note channel 1 value 6 scope 1 symbol Divide
type note channel 1 value 7 scope 1 symbol InstantMultiply
type note channel 1 value 14 scope 2 symbol Divide
type note channel 1 value 15 scope 2 symbol InstantMultiply
type note channel 1 value 22 scope 3 symbol Divide
type note channel 1 value 23 scope 3 symbol InstantMultiply
type note channel 1 value 30 scope 4 symbol Divide
type note channel 1 value 31 scope 4 symbol InstantMultiply
type note channel 1 value 38 scope 5 symbol Divide
type note channel 1 value 39 scope 5 symbol InstantMultiply
type note channel 1 value 46 scope 6 symbol Divide
type note channel 1 value 47 scope 6 symbol InstantMultiply
type note channel 1 value 54 scope 7 symbol Divide
type note channel 1 value 55 scope 7 symbol InstantMultiply
type note channel 1 value 62 scope 8 symbol Divide
type note channel 1 value 63 scope 8 symbol InstantMultiply
```

[New][`mobius/tests/P7Halve.msl`]
```
#name P7Halve
wait cycle
Divide
```

[New][`mobius/tests/P7Double.msl`]
```
#name P7Double
wait cycle
InstantMultiply
```

[New][`mobius/tests/P7Reverse.msl`]
```
#name P7Reverse
// after flipping direction, jump to the mirrored position
Reverse
wait last
Move(loopFrames - loopFrame)
```

[Edit][ReplaceWith][`MobiusAppDataFolder/devices.xml`]
```xml
<PluginConfig defaultAuxInputs="2" defaultAuxOutputs="7"/>
```
```xml
<PluginConfig defaultAuxInputs="0" defaultAuxOutputs="7"/>
```

[New][`docs/phase7.md`]
`````markdown
# Phase 7: instructions

Base design: `phase7_summary_v2.md`. Where this file differs, this file wins.

## 1. Your answers, applied

| Q | Decision |
|---|---|
| 1 | Length rounds up, no trimming. Rounding mode is selectable on the track bus. "Choose length" is also a per-track parameter. |
| 2 | Up on a muted loop overdubs while muted. Down on an empty track arms a muted record. |
| 3 | SuperConfig: hold mic stick Left and track stick Right together for 3 s. |
| 4 | A track can loop on its own (Sync = Free). It never becomes leader and can be overdubbed before anything else exists. The first **Grid** track leads; if that is too hard, track 1 leads. One loop per track. |
| 5 | Plugin ports: 1 input, 8 outputs. |
| 6 | Tempo knob: 1 BPM per step, 53-180. Tap and stick may go outside that range. |
| 7 | Repeat speed removed. |
| 8 | LED limit 1800 mA. |
| 9 | Above 10 steps the colours repeat. |
| 10 | Colours in section 2. |
| 11 | Try tempo option C (FL follows Mobius clock), else B (script sets FL tempo). |
| 12 | 1 bar = 4 beats. |
| 13 | Super hold Down on any of the 8 track sticks clears all. |
| 14 | Reverse stays. Overdubbing in reverse is allowed. |

## 2. Effect colours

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

## 3. What stage A does (this patch)

| Stick action (tracks) | Result |
|---|---|
| Up (at 50%) | Empty: record. Recording: play. Loop: overdub on/off |
| Down | Mute on/off. While dubbing: stop dub, then mute. Empty: arm muted record |
| Hold Down (1 s) | Clear this track |
| Keep holding (2 s) | Clear all |
| Left / Right | Undo / redo |
| Hold Left / Right | Halve / double (immediate, not quantized yet) |
| Push | FX on/off: moves the track between insert 10 and insert 11 |

Also: waiting state shows a red scan, press/release is 75/25, LED limit 1800 mA.

## 4. Not built yet (stage B, after the tests)

Track config mode, SuperConfig, move mode, effect presets and parameter colours, track
bus, Ghost record, one-shot, reverse on a stick, quantized halve/double, length rules,
free-track setting, tempo control, hold actions on the big sticks, visualizer (phase 8).

These depend on Mobius and FL behaviour that the documentation I found did not settle.

## 5. Setup (close FL first)

### 5.1 Plugin ports
1. Check where Mobius really keeps its files: `C:\Users\Crysys\AppData\Local\Circular Labs\Mobius`.
   If `MobiusAppDataFolder` in the project is only a copy, copy `devices.xml` and
   `scripts\SimFeedback.msl` from it to that folder.
2. Start FL. **Check:** Mobius has 1 stereo input and 8 stereo outputs.

### 5.2 Mobius settings and bindings
1. Open the Mobius window. Menu **File > Run MCL Script**, pick `mobius\phase7.mcl`.
   Run it once only.
2. **Check:** the binding editor lists Divide and InstantMultiply for tracks 1-8, the
   session shows Reset Mode = content only, and each track has 1 loop.
3. Save the session if Mobius shows it as changed. Restart FL and check again.

`loopCount 1` removes loops 2-4. Save any loop content you want to keep first.

### 5.3 FL mixer
Inserts: 1-8 tracks, 9 Mobius, 10 Track In, 11 Track FX In, 12-14 Track FX 1-3,
15 Track Out, 16 Mic, 17 Mic In, 18-20 Mic FX 1-3, 21 Mic Out.

Routes: 10 > 15 > Master. 11 > 12 > 13 > 14 > 15. 16 > 17 > 18 > 19 > 20 > 21 >
Master and Mobius.

For **each** of inserts 1-8:
1. Press **F9** (mixer) and click the track to select it.
2. At the bottom of insert 10, click the send switch so a route exists.
3. Do the same at the bottom of insert 11.
4. Turn off the route to Master and any other route.
5. Set the level knob of the insert 11 route fully down (FX off).

### 5.4 Upload and script
1. Upload `firmware\looper_brain\looper_brain.ino` (board: Arduino Leonardo).
2. In PowerShell, in the project folder:

        powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1

3. Start FL, press **F10**, check the Arduino Leonardo input is enabled with controller
   type **Looper Controller**.

## 6. Checks for stage A (one at a time)

1. Push track stick 1. **Check:** orange flash, hint bar says "Track 1 FX on", the
   route level of insert 11 goes up and insert 10 goes down.
2. Push again. **Check:** white flash, levels swap back.
3. Up, then Up. **Check:** red, then green.
4. Up again, then Down. **Check:** yellow, then blue, and overdub is really off.
5. Down on an empty track. **Check:** dim blue ring. Record. **Check:** it ends muted.
6. Hold Left, then hold Right. **Check:** the loop halves, then doubles.
7. Left, Right. **Check:** purple and cyan double blinks, undo and redo happen.
8. Hold Down 1 s. **Check:** only that track clears.
9. Hold Down 2 s. **Check:** all tracks clear and their parameters stay.
10. Arm a recording that has to wait. **Check:** red scan. If it shows green instead,
    the mode names differ; tell me what Mobius shows.
11. Big sticks. **Check:** they control inserts 18-20 (mic) and 12-14 (track).

## 7. Tests that decide stage B

Add the scripts in `mobius\tests` the same way you added SimFeedback, then bind each to
a computer key in the binding editor. Write down pass or fail.

| # | Test | Steps | Pass if |
|---|---|---|---|
| T1 | Quantized halve | Loop 4 bars, run P7Halve mid-cycle | Halves at the cycle end, keeps the half you are in |
| T2 | Quantized double | Same with P7Double | Doubles at the cycle end without recording |
| T3 | Reverse position | 8 bars, run P7Reverse at bar 3, run it again 2 bars later | You are at bar 5 |
| T4 | One-shot | Bind `RestartOnce` to a key. Mute a loop, press it | Plays once from the start, then silent |
| T5 | Free track | In the session editor set track 8 Record Unit to none. With all else empty, record and overdub 3 times | Any length, loops alone; track 1 can start at any time after |
| T6 | Muted overdub | Mute a loop, press Up, sing, Up, Down | Stays silent while dubbing; the new layer is there on unmute |
| T7 | Option C, FL follows Mobius | Turn on the transport's MIDI output and clocks in Mobius; look in FL (F10) for an external sync / clock input setting | FL's tempo follows. If there is no such setting, C fails |
| T8 | Option B, Mobius leads | Set a track's sync source to Master, record a free loop | The Mobius transport takes its tempo; other tracks sync to it |
| T9 | Mute the master | After T8, mute the master track | The transport keeps running |

I have not verified the script lines in `mobius\tests` or the menu names for T7 and T8.
If a script shows an error, send me the exact text.
`````

[New][`PROJECT.md`]
`````markdown
# DIY RC-505-style looper controller

State as of 28 December 2026. Read this whole file before changing anything.

## 1. Goal
A home-built hardware controller for live looping, like a BOSS RC-505:
Mobius 3 (VST in FL Studio) with 8 tracks, mic and track effects in FL Studio,
and 42 RGB LEDs showing state.

## 2. How to work with me
- Explain menu steps in depth, from the beginning. Say where each menu is.
- Don't guess menu names, APIs or parameter names. Check the docs, or say it is unverified.
- Do what I asked. I want 8 separate FL mixer tracks, not a shared-output workaround.
- Test one thing at a time, with a clear check for each step.
- Say whether code has been tested.

## 3. Architecture
```
controls -> Pro Micro #1 --serial adapter--> PC bridge --USB serial--> Pro Micro #2
                                           Pro Micro #2 --USB MIDI--> FL Studio + Mobius
                                           Pro Micro #2 <--USB MIDI-- Mobius state, FL clock
                                           Pro Micro #2 --pin 6-----> 42 LEDs
```
One MIDI device shared by two apps (Windows MIDI Services, Windows 11 24H2 or later).

## 4. Files
| Path | Purpose |
|---|---|
| `firmware/looper_brain/` | Pro Micro #2: USB MIDI, gestures, LEDs. `config.h` = calibration |
| `firmware/input_board/` | Pro Micro #1: scans controls |
| `bridge/` | Temporary: passes #1 data to #2 while FL runs; installer |
| `fl/device_LooperController.py` | Notes filter, track FX routing, big sticks and knobs |
| `mobius/` | State feedback script, `phase7.mcl`, test scripts |
| `MobiusAppDataFolder/` | Mobius configuration and logs |
| `docs/phase7.md` | Decisions, setup, checks, tests |
| `docs/phase7_summary_v2.md` | Full phase 7 design |
| `arduino/`, `install_board.ps1`, `flash_serial.ps1`, `bootloader/` | Upload to #1 |
| `programmer/`, `flash_isp.ps1`, `dump/` | ISP recovery and original firmware of #1 |

## 5. Status
### Confirmed working
- LED strip and LED board; upload to #1; all controls read and calibrated.
- 8 tracks on separate FL inserts. Phase 5 bridge, firmwares and controls.

### Untested
- Phase 6: big sticks/knobs in FL, LED animations, bridge autostart.
- Phase 7 stage A (see `docs/phase7.md`).
- Arduino IDE upload to #1, tempo sync, fader and knob links.

### Not built
See `docs/phase7.md` section 4.

## 6. Hardware
- 2 big knobs, 6 small knobs, 8 sliders, 10 4-way joysticks with push, 42 LEDs.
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
- #1: ATmega32U4, USB port ripped off. Mux select pins 2-5. A0: track stick axes.
  A2: big stick axes. A1: knobs and sliders. Pin 6: stick pushes (0 = pressed).
- #2: LED data on pin 6, strip powered from its own 5 V, 2 A jack.
- #1 is powered only by the serial adapter's 5 V. Never add a second 5 V source.
- The box is glued shut. Keep `checkBoot()` on #1. A crashing sketch on #2 may need
  the box opened.

## 7. MIDI (one device)
| Direction | Channel | Message |
|---|---|---|
| To Mobius | 1 | Note (track-1)*8 + action: 0 Record, 1 Overdub, 2 Mute, 3 Reset, 4 Undo, 5 Redo, 6 Halve, 7 Double |
| To FL | 2 | CC 20-21 big knobs, 22-24 mic sends, 25-27 track sends, 28-35 faders |
| To FL | 2 | CC 50-57 track FX on/off; 60-65 mic stick; 70-75 track stick (value = 8 + config*4 + bank) |
| From Mobius | 16 | CC 1-8 state (0 empty, 1 rec, 2 dub, 3 mute, 4 play, 5 waiting), 11-18 position |
| To device | 16 | CC 102 hold (x20 ms), 103 press %, 104 release % |
| From FL | - | MIDI clock |

Big stick CC order: Up, Down, Left, Right, Push, Push hold.

## 8. Serial protocols
- #1 to #2: `A5 5A`, 36 x uint16, uint16 push bits, sum byte. #1 sends at 57600.
  #2 also takes `i` (replies `LOOPER`) and `r` (raw values).
- Bootloader: `S` sync, `P` + address + 128 data + checksum, `X` run; replies `K`/`E`.
  A running sketch reboots into it on `BOOT!`.

## 9. FL mixer
| Insert | Name | Sends to |
|---|---|---|
| 1-8 | Track 1-8 | 10 and 11 (script sets the levels) |
| 9 | Mobius | Tracks |
| 10 | Track In | 15 |
| 11 | Track FX In | 12 |
| 12-14 | Track FX 1-3 (series) | next one, 14 to 15 |
| 15 | Track Out | Master |
| 16 | Mic | 17 |
| 17 | Mic In | 18 |
| 18-20 | Mic FX 1-3 (series) | next one, 20 to 21 |
| 21 | Mic Out | Master, Mobius |

## 10. References
- Mobius: https://mobius-looper.github.io/doc-main/
- MSL: https://mobius-looper.github.io/doc-script/
- MCL: https://mobius-looper.github.io/doc-main/advanced/mcl/index.html
- FL mixer API: https://il-group.github.io/FL-Studio-API-Stubs/midi_controller_scripting/mixer/tracks/

## 11. Final phase: open the box (later)
1. Commit, and check that everything works with the bridge first.
2. Unplug the hub, open the box.
3. Wire #1 TXO to #2 RXI (pin 0), and GND to GND. Do not join VCC.
4. Keep the serial adapter connected: it powers #1 and uploads to it.
5. In `looper_brain.ino`, read frames from `Serial1` (57600) instead of `Serial`.
   Keep the `r` command on USB.
6. Delete `bridge/`.
7. Bring reset and ISP pins of both boards somewhere reachable; close with screws.
8. Test all controls and LEDs before closing.
`````

[Delete][`Old_Looper_Config.html`]
[Delete][`looper-config.json`]
[Delete][`docs/phase7_questions.md`]
[Delete][`led_receiver/led_receiver.ino`]
[Delete][`patches/phase1.md`]
[Delete][`patches/phase2.md`]
[Delete][`patches/phase3.md`]
[Delete][`patches/phase3_fix.md`]
[Delete][`patches/phase6.md`]
[Delete][`MobiusAppDataFolder/New_Accidental_tracelog.txt`]

[End]
23 steps ok | New: 10, Delete: 10, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 3, DeleteFrom: 0 -> 12 files written, 10 deleted

---

# What I did

- **Stick actions:** Up at 50%, 75/25 press/release, muted record, overdub off before mute,
  hold to clear, super hold to clear all, halve and double.
- **FX on/off:** the FL script now moves each track between inserts 10 and 11.
- **Big sticks:** now point at inserts 18-20 and 12-14.
- **Feedback:** waiting to record now has its own state and LED scan.
- **Mobius:** an MCL file for bindings, Reset Mode and one loop per track.
- **Input ports:** `defaultAuxInputs="2"` in `devices.xml` is the likely reason 3 inputs
  kept coming back. Set to 0. Untested.
- **Docs:** `PROJECT.md` rewritten, `docs/phase7.md` added.
- **Removed:** old web app, its config export, old LED receiver, old questions and patches,
  one old log.

This is **not all of phase 7**. Config modes, SuperConfig, move mode, presets, the track
bus, Ghost record and quantized actions wait for tests T1-T9.

# What to do next

1. Close FL, commit to git, then:

        python .apply.py patches\phase7.md . --dry
        python .apply.py patches\phase7.md .

2. Follow `docs\phase7.md` section 5 (setup), then section 6 (checks).
3. Run tests T1-T9 (section 7).
4. Send me the results, any error text, and a new `tracelog.txt`.
