# Phase 7al (NOT tested, NOT compiled, NOT dry-run)

**Needs:** `brain` upload, `apply_settings.ps1`, `install_bridge.ps1`. Board #1 is not touched.

[Edit][ReplaceWith][`firmware/looper_brain/config.h`]
```cpp
const Stick STICKS[10] = {
```
```cpp
const Stick STICKS[10] PROGMEM = {
```

[Edit][ReplaceWith][`firmware/looper_brain/config.h`]
```cpp
const Pot POTS[16] = {
```
```cpp
const Pot POTS[16] PROGMEM = {
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
// knob deadzone, brightness %, idle brightness %, intro
enum { S_HOLD, S_SUPER, S_CHOLD, S_IDLE, S_PRESS, S_RELEASE, S_DEAD, S_BRIGHT, S_DIM, S_INTRO, S_COUNT };
const byte S_MIN[S_COUNT]  = {3, 5, 10, 0, 30, 1, 0, 10, 0, 0};
const byte S_MAX[S_COUNT]  = {100, 100, 100, 240, 100, 29, 100, 100, 100, 1};
const byte S_STEP[S_COUNT] = {1, 1, 1, 1, 5, 1, 5, 5, 5, 1};
const byte S_DEF[S_COUNT]  = {10, 20, 30, 4, 75, 25, 10, 100, 10, 1};
```
```cpp
// knob deadzone, brightness %, idle brightness %, intro, knob pickup, ring ease, stick flash
enum { S_HOLD, S_SUPER, S_CHOLD, S_IDLE, S_PRESS, S_RELEASE, S_DEAD, S_BRIGHT, S_DIM, S_INTRO,
       S_PICK, S_EASE, S_SFLASH, S_COUNT };
const byte S_MIN[S_COUNT]  = {3, 5, 10, 0, 30, 1, 0, 10, 0, 0, 0, 0, 0};
const byte S_MAX[S_COUNT]  = {100, 100, 100, 240, 100, 29, 100, 100, 100, 1, 1, 3, 1};
const byte S_STEP[S_COUNT] = {1, 1, 1, 1, 5, 1, 5, 5, 5, 1, 1, 1, 1};
const byte S_DEF[S_COUNT]  = {10, 20, 30, 4, 75, 25, 10, 100, 10, 1, 0, 1, 0};
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
const byte LEN_MAX = 10;  // 0 Auto, 1 = 1/8 bar ... 10 = 64 bars
```
```cpp
const byte LEN_MAX = 9;  // 0 Auto, 1 = 1/8 bar ... 9 = 32 bars
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
byte busParam;
```
```cpp
byte busParam, busBefore[B_COUNT];
byte beatNo;  // 0 = first beat of the bar
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    if (p.byte1 == 0xFA) ticks = 0;
```
```cpp
    if (p.byte1 == 0xFA) { ticks = 0; beatNo = 3; }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
        beatAt = now;
```
```cpp
        beatAt = now;
        beatNo = (beatNo + 1) % 4;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  if (levelTouched) sendCC(84, bus[B_LEVEL]);
```
```cpp
  if (levelTouched) sendCC(84, bus[B_LEVEL]);
  sendCC(86, sv[S_PICK] ? 127 : 0);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
byte startWanted(byte i) {  // 11 record unit, 12 free start, 13 bar
```
```cpp
bool playing() {  // anything sounding or recording (muted loops do not count)
  for (byte t = 0; t < 8; t++)
    if (mode[t] != M_EMPTY && mode[t] != M_MUTE) return true;
  return false;
}

byte startWanted(byte i) {  // 11 record unit, 12 free start, 13 bar
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    lenSel[i] = stored(4 + i, 0, LEN_MAX, 0);
```
```cpp
    lenSel[i] = min(stored(4 + i, 0, 10, 0), LEN_MAX);  // an old 64 becomes 32
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  cfgParam = 0;
  paramAt = millis();
```
```cpp
  paramAt = millis();
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  else v = (v + (right ? 1 : P_MAX[cfgParam])) % (P_MAX[cfgParam] + 1);
```
```cpp
  else if (right) { if (v < P_MAX[cfgParam]) v++; }  // values stop at both ends
  else if (v) v--;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    sendNote(7, i);  // RestartOnce: play once from the start
```
```cpp
    // muted: RestartOnce. Already playing: only jump to the start (P7Again),
    // because a second RestartOnce logs event errors in Mobius
    sendNote(7, m == M_PLAY ? 16 + i : i);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
void busChange(bool up) {
  int v = bus[busParam];
  if (busParam == B_LEVEL) v = constrain(v + (up ? 3 : -3), 0, 127);
  else v = up;
  bus[busParam] = v;
```
```cpp
// with pickup on, a knob must reach or pass the current value first
bool pickup(int from, int to, int cur, byte slack) {
  return !sv[S_PICK] || abs(to - cur) <= slack || (long)(from - cur) * (to - cur) <= 0;
}

void busSet(int v) {
  if (busParam == B_LEVEL) v = constrain(v, 0, 127);
  else v = v > 0;
  if (v == bus[busParam]) return;
  bus[busParam] = v;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  else { levelTouched = true; sendCC(84, v); }
}
```
```cpp
  else { levelTouched = true; sendCC(84, v); }
}

void busChange(bool up) {
  busSet(busParam == B_LEVEL ? bus[B_LEVEL] + (up ? 6 : -6) : up);
}

void busKnob(byte from, byte to) {  // on/off: lower half off, upper half on
  bool level = busParam == B_LEVEL;
  int v = level ? to : to >= 64;
  if (pickup(level ? from : from >= 64, v, bus[busParam], level ? 3 : 0)) busSet(v);
}
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  if (hold && side == 1 && (d == D_LEFT || d == D_RIGHT)) {  // grid of all tracks
```
```cpp
  // bus config: hold Left = default, hold Right = value from before config
  if (hold && side == 1 && fxChan[1] == 3 && fxConfig[1] && (d == D_LEFT || d == D_RIGHT)) {
    busSet(d == D_RIGHT ? busBefore[busParam] : busParam == B_LEVEL ? 102 : 0);
    return;
  }
  if (hold && side == 1 && (d == D_LEFT || d == D_RIGHT)) {  // grid of all tracks
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    if (d == D_PUSH) fxConfig[1] = !fxConfig[1];
```
```cpp
    if (d == D_PUSH) {
      fxConfig[1] = !fxConfig[1];
      if (fxConfig[1]) memcpy(busBefore, bus, B_COUNT);
    }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    superSel = 0;
    cfgOn = false;
  } else {
```
```cpp
    cfgOn = false;
  } else {
    sendCC(86, sv[S_PICK] ? 127 : 0);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  if (s < 8) return;
  if (d == D_PUSH) { toggleSuper(); return; }
```
```cpp
  if (d == D_PUSH) { toggleSuper(); return; }  // any stick
  if (s < 8) return;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    if (hold) {  // groups start at 0 (timing), 4 (sticks and knobs), 7 (LEDs)
      byte g = superSel < 4 ? 0 : superSel < 7 ? 1 : 2;
      g = (g + (d == D_DOWN ? 1 : 2)) % 3;
      superSel = g == 0 ? 0 : g == 1 ? 4 : 7;
```
```cpp
    if (hold) {  // groups: 0 timing, 4 sticks and knobs, 7 LEDs, 10 feel
      byte g = superSel < 4 ? 0 : superSel < 7 ? 1 : superSel < 10 ? 2 : 3;
      g = (g + (d == D_DOWN ? 1 : 3)) % 4;
      superSel = g == 0 ? 0 : g == 1 ? 4 : g == 2 ? 7 : 10;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
void setS(byte k, int v) { sv[k] = constrain(v, (int)S_MIN[k], (int)S_MAX[k]); }
```
```cpp
void setS(byte k, int v) { sv[k] = constrain(v, (int)S_MIN[k], (int)S_MAX[k]); }

// the knob travel is split evenly between all values of a setting
int knobS(byte k, byte v) {
  byte n = (S_MAX[k] - S_MIN[k]) / S_STEP[k] + 1;
  return S_MIN[k] + (int)((uint16_t)v * n / 128) * S_STEP[k];
}
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  if (superOn) superAction(s, d, hold);
  else if (s < 8) trackAction(s, d, hold);
```
```cpp
  if (superOn) superAction(s, d, hold);
  else if (cfgOn && d == D_PUSH) toggleConfig();  // any stick leaves config
  else if (s < 8) trackAction(s, d, hold);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  const Stick &k = STICKS[s];
```
```cpp
  Stick k;
  memcpy_P(&k, &STICKS[s], sizeof(k));
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    const Pot &p = POTS[i];
```
```cpp
    Pot p;
    memcpy_P(&p, &POTS[i], sizeof(p));
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    potValue[i] = v;
    lastAct = millis();
    if (i == 0 && superOn) setS(superSel, map(v, 0, 127, S_MIN[superSel], S_MAX[superSel]));
    else if (i == 1 && fxChan[1] == 3) {  // right big knob on the bus: level only
      if (busParam == B_LEVEL) { bus[B_LEVEL] = v; levelTouched = true; sendCC(84, v); }
    } else sendCC(20 + i, v);
```
```cpp
    byte old = potValue[i] == 255 ? v : potValue[i];
    potValue[i] = v;
    lastAct = millis();
    if (i == 0 && superOn) {
      int to = knobS(superSel, v);
      if (pickup(knobS(superSel, old), to, sv[superSel], 0)) setS(superSel, to);
    } else if (i == 1 && fxChan[1] == 3) busKnob(old, v);  // right big knob on the bus
    else sendCC(20 + i, v);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  CRGB(255, 0, 0), CRGB(255, 0, 110), CRGB(255, 255, 255)};
```
```cpp
  CRGB(255, 0, 0), CRGB(255, 0, 110)};
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    else { n = (v < LEN_MAX || now % 400 < 200) ? 4 : 0; c = VAL[v]; }
```
```cpp
    else { n = 4; c = VAL[v]; }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  CRGB c = superSel < 4 ? CRGB(0, 200, 255) : superSel < 7 ? CRGB(255, 80, 0) : CRGB(130, 0, 255);
  byte n = (long)(sv[superSel] - S_MIN[superSel]) * 32 / (S_MAX[superSel] - S_MIN[superSel]);
  fill_solid(leds, n, c);
  if (!n) { leds[0] = c; leds[0].nscale8(30); }
  leds[41 - superSel] = CRGB(255, 255, 255);
```
```cpp
  CRGB c = superSel < 4 ? CRGB(0, 200, 255) : superSel < 7 ? CRGB(255, 80, 0)
         : superSel < 10 ? CRGB(130, 0, 255) : CRGB(0, 255, 70);
  byte n = (long)(sv[superSel] - S_MIN[superSel]) * 32 / (S_MAX[superSel] - S_MIN[superSel]);
  fill_solid(leds, n, c);
  if (!n) { leds[0] = c; leds[0].nscale8(30); }
  // 10 top LEDs: settings 11-13 reuse the first three, in pink
  if (superSel < 10) leds[41 - superSel] = CRGB(255, 255, 255);
  else leds[51 - superSel] = CRGB(255, 0, 110);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  bool idle = sv[S_IDLE] && now - lastAct > sv[S_IDLE] * 15000UL;
```
```cpp
  if (superOn || cfgOn || playing()) lastAct = now;  // not idle
  bool idle = sv[S_IDLE] && now - lastAct > sv[S_IDLE] * 15000UL;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    byte step = (m == M_REC ? (now - recStart[i]) % len * 8 / len : at * 8 / 128) + 1;
```
```cpp
    uint16_t fill = m == M_REC ? (now - recStart[i]) % len * 1024 / len : at * 8;  // 256 per LED
    const uint16_t EASE[4] = {0, 64, 128, 256};
    int w = EASE[sv[S_EASE]];  // how early the next LED starts to fade in
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      byte level = step >= 2 * j + 2 ? 255 : step == 2 * j + 1 ? 100 : 0;
```
```cpp
      int d = (int)fill - j * 256 + w;
      byte level = d < 0 ? 0 : d >= w ? 255 : (long)d * 255 / w;
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
  for (byte g = 0; g < 10; g++) {
```
```cpp
  if (sv[S_SFLASH] && leader && now - beatAt < 120) {  // red beat, blue bar
    for (byte s = 0; s < 2; s++)
      if (!fxConfig[s] && !(s == 1 && fxChan[1] == 3))
        leds[JOY[s]] = beatNo ? CRGB(255, 0, 0) : CRGB(0, 40, 255);
  }

```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
def bus_level(value):
    mixer.setTrackVolume(TRACK_FX_IN, value / 127)
```
```python
TRACK_OUT = 15


def bus_level(value):
    mixer.setTrackVolume(TRACK_OUT, value / 127)
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
last_knob = [None, None]
```
```python
last_knob = [None, None]
pickup = False  # set by SuperConfig on the board
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    first = last_knob[side] is None
    last_knob[side] = value
    if first:  # the position sent at power-up must not move a parameter
        return
    track, slot = current(side)
    if slot is not None:
        p = current_param(track, slot)
        if p is not None:
            plugins.setParamValue(value / 127, p, track, slot)
```
```python
    old = last_knob[side]
    last_knob[side] = value
    if old is None:  # the position sent at power-up must not move a parameter
        return
    track, slot = current(side)
    if slot is not None:
        p = current_param(track, slot)
        if p is not None:
            cur = plugins.getParamValue(p, track, slot) * 127
            if pickup and abs(value - cur) > 3 and (old - cur) * (value - cur) > 0:
                show(side, " (pickup)")
                return
            plugins.setParamValue(value / 127, p, track, slot)
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    global tempo_hi
```
```python
    global tempo_hi, pickup
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    elif n in (20, 21):
```
```python
    elif n == 86:
        event.handled = True
        pickup = event.data2 > 0
    elif n in (20, 21):
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
$settings["P7Type0"] = "speedStepRange = 1`nmasterAcceptance = `"default`"`nleaderAcceptance = `"default`""
```
```powershell
$settings["P7Type0"] = "speedStepRange = 1`nmasterAcceptance = `"accept`"`nleaderAcceptance = `"accept`""
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
for ($n = 0; $n -le 4; $n++) { $settings["P7Auto$n"] = "recordThreshold = $n" }
```
```powershell
for ($n = 0; $n -le 4; $n++) { $settings["P7Auto$n"] = "recordThreshold = `"$n`"" }
$settings["P7Again"] = "Move(0)"   # a playing one-shot starts over
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
  Set-Binding ($t + 8) "P7Reverse" ($t + 1) 8
```
```powershell
  Set-Binding ($t + 8) "P7Reverse" ($t + 1) 8
  Set-Binding ($t + 16) "P7Again" ($t + 1) 8
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
| Record | Length | Auto, 1/8 ... 64 |
```
```markdown
| Record | Length | Auto, 1/8 ... 32 |
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
hold, Idle, Press, Release, Knob deadzone, Brightness, Idle brightness, Intro.
```
```markdown
hold, Idle, Press, Release, Knob deadzone, Brightness, Idle brightness, Intro.
Settings 11-13: Knob pickup, Ring ease, Stick flash (saved on the board).
Values stop at both ends; parameter lists wrap. The selection is remembered.
A single push on any stick leaves config mode. No idle dim while playing.
Bus Level is FL insert 15 (Track Out).
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
phase **7ak** (not tested yet).
```
```markdown
phase **7al** (not tested yet).
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
Notes 0-7 RestartOnce, 8-15 Reverse
```
```markdown
Notes 0-7 RestartOnce, 8-15 Reverse, 16-23 restart a playing one-shot
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
85 metronome |
```
```markdown
85 metronome, 86 knob pickup |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- Length rounding modes, knob pickup, ring ease, stick flash.
```
```markdown
- Length rounding modes.
```

[Move][`patches/phase7ak.md`][`Patches_Backup/phase7ak.md`]

[End]
46 steps ok | New: 0, Delete: 0, Rename: 0, Move: 1, Duplicate: 0, AddAt: 1, ReplaceWith: 44, DeleteFrom: 0 -> 7 files written, 1 deleted


I'll write the 7al patch with your changes and fixes for the errors in your logs.

`phase7al.md` is ready. It hasn't been compiled, dry-run or tested.

**Why pickup, ring ease and stick flash were left out:** I only deferred them to keep the last patch smaller. Nothing blocked them, and they're in this one.

## What changed
- **Bus Level:** you're right, it now controls insert 15 (`Track Out`). The right big knob sets the level and the on/off items, with or without config. In bus config, Left/Right changes values, and hold Left/Right gives default/previous.
- **Left/Right outside bus config:** it still changes slot. If you were already in config when Left/Right failed on Level, tell me.
- **Your other requests:** knob values split evenly, values stop at both ends, max length 32, selection remembered, single push leaves config, no dimming while playing.
- **SuperConfig 11-13:** Knob pickup (default Off), Ring ease (Low), Stick flash (Off). They show as a **pink** top LED 1-3 with a green bar. Ease doesn't estimate the position between Mobius reports yet, so it may look a bit steppy.
- **Log errors:** I changed how `recordThreshold` and the acceptance settings are written. Pressing Up on a playing one-shot now jumps to its start instead of sending `RestartOnce` again.
- **Memory:** I moved the calibration tables to flash, so the compile should report less than 82%.

## Apply (FL closed)
```powershell
git add -A; git commit -m "before 7al"
python .apply.py patches\phase7al.md . --dry
python .apply.py patches\phase7al.md .
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
```
Only if that compiles:
```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```
Then in FL, drag the **insert 11** fader back to 0 dB, since the old Level control moved it.

## Test
1. Change a track's One-shot on and off, and Auto record. Check `tracelog.txt` for `ERROR: ScriptAdapter`.
2. Press Up on a one-shot while it's playing. It should restart, then stop at the end.
3. On the bus, turn the right knob on Level (insert 15 moves) and on Ghost (lower half Off, upper half On).
4. In config, push Right past the last value, then leave and re-enter.
5. Let a loop play for over 60 s (no dimming), then mute everything (it dims).
6. Try SuperConfig 11-13. With Pickup on, a knob does nothing until it passes the current value.

## Your questions
- **FL preset/project:** your SuperConfig and track settings are saved on the board, and a plugin editor later should keep it that way. FL should keep the effect plugins and mixer in the project. Mobius keeps its configuration in its AppData folder, and I haven't checked what it also puts in the FL project.
- **Test 23:** it checks whether a script can set the tempo. With all tracks cleared, press `Y` and look at Mobius's tempo number. Does it show **100**? Your log has a tempo change, which is promising. If it does, set tempo and tap can come next.
- **Knob in track config:** no knob sets values there yet. Should each slider set its own track's value, or one big knob set all tracks?