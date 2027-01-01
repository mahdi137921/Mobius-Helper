# Phase 7am (NOT tested, NOT compiled, NOT dry-run)

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
// knob deadzone, brightness %, idle brightness %, intro, knob pickup, ring ease, stick flash
enum { S_HOLD, S_SUPER, S_CHOLD, S_IDLE, S_PRESS, S_RELEASE, S_DEAD, S_BRIGHT, S_DIM, S_INTRO,
       S_PICK, S_EASE, S_SFLASH, S_COUNT };
const byte S_MIN[S_COUNT]  = {3, 5, 10, 0, 30, 1, 0, 10, 0, 0, 0, 0, 0};
const byte S_MAX[S_COUNT]  = {100, 100, 100, 240, 100, 29, 100, 100, 100, 1, 1, 3, 1};
const byte S_STEP[S_COUNT] = {1, 1, 1, 1, 5, 1, 5, 5, 5, 1, 1, 1, 1};
const byte S_DEF[S_COUNT]  = {10, 20, 30, 4, 75, 25, 10, 100, 10, 1, 0, 1, 0};
```
```cpp
// knob deadzone, brightness %, idle brightness %, intro, knob pickup, ring ease,
// ring tempo flash, stick tempo flash
enum { S_HOLD, S_SUPER, S_CHOLD, S_IDLE, S_PRESS, S_RELEASE, S_DEAD, S_BRIGHT, S_DIM, S_INTRO,
       S_PICK, S_EASE, S_RFLASH, S_SFLASH, S_COUNT };
const byte S_MIN[S_COUNT]  = {3, 5, 10, 0, 30, 1, 0, 10, 0, 0, 0, 0, 0, 0};
const byte S_MAX[S_COUNT]  = {100, 100, 100, 240, 100, 29, 100, 100, 100, 1, 1, 3, 1, 1};
const byte S_STEP[S_COUNT] = {1, 1, 1, 1, 5, 1, 5, 5, 5, 1, 1, 1, 1, 1};
const byte S_DEF[S_COUNT]  = {10, 20, 30, 4, 75, 25, 10, 100, 10, 1, 0, 0, 0, 1};
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
enum { B_AFTER, B_FREE, B_GHOST, B_METRO, B_LEVEL, B_FXQ, B_COUNT };
byte bus[B_COUNT] = {0, 0, 0, 0, 102, 0};  // level 102 = 0 dB
byte busParam, busBefore[B_COUNT];
```
```cpp
enum { B_AFTER, B_FREE, B_GHOST, B_METRO, B_LEVEL, B_FXQ, B_GRID, B_COUNT };
const byte B_DEF[B_COUNT] = {0, 0, 0, 0, 127, 0, 3};
byte bus[B_COUNT] = {0, 0, 0, 0, 127, 0, 3};  // level 127 = 0 dB
byte busParam;
byte busBefore[B_COUNT];  // values when bus config was entered
byte busSaved[B_COUNT];   // values when bus config was last left
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
byte dubQ = 3;  // last grid set for all tracks: 0 off, 1 subcycle, 2 cycle, 3 loop
```
```cpp
// grid values: 0 off, 1 subcycle, 2 cycle, 3 loop
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
byte mode[8], pos[8];
```
```cpp
byte mode[8], pos[8];
uint16_t posTime[8];          // when the last position arrived
byte posStep[8], posGap[8];   // how far it moved, and in how many ms
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
        pos[t] = v;
```
```cpp
        uint16_t gap = (uint16_t)now - posTime[t];
        posGap[t] = gap > 255 ? 255 : gap;
        posStep[t] = (v - pos[t]) & 127;
        posTime[t] = now;
        pos[t] = v;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
bool playing() {  // anything sounding or recording (muted loops do not count)
  for (byte t = 0; t < 8; t++)
    if (mode[t] != M_EMPTY && mode[t] != M_MUTE) return true;
```
```cpp
bool playing() {  // any loop at all, muted too: the box is not idle
  for (byte t = 0; t < 8; t++)
    if (mode[t] != M_EMPTY) return true;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  dubQ = stored(13, 0, 3, 3);
```
```cpp
  bus[B_GRID] = stored(13, 0, 3, 3);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    grid[i] = stored(40 + i, 0, 3, dubQ);
```
```cpp
    grid[i] = stored(40 + i, 0, 3, bus[B_GRID]);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  bus[B_FXQ] = stored(15, 0, 1, 0);
```
```cpp
  bus[B_FXQ] = stored(15, 0, 1, 0);
  memcpy(busSaved, bus, B_COUNT);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
// with pickup on, a knob must reach or pass the current value first
```
```cpp
void setGridAll(byte v) {
  EEPROM.update(13, v);
  for (byte i = 0; i < 8; i++) { grid[i] = v; dirty[i] |= SY_GRID; saveTrack(i); }
}

// with pickup on, a knob must reach or pass the current value first
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  else v = v > 0;
```
```cpp
  else if (busParam == B_GRID) v = constrain(v, 0, 3);
  else v = v > 0;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  else if (busParam == B_METRO) { metroTouched = true; sendCC(85, v ? 127 : 0); }
```
```cpp
  else if (busParam == B_METRO) { metroTouched = true; sendCC(85, v ? 127 : 0); }
  else if (busParam == B_GRID) setGridAll(v);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  busSet(busParam == B_LEVEL ? bus[B_LEVEL] + (up ? 6 : -6) : up);
```
```cpp
  int step = busParam == B_LEVEL ? 6 : 1;
  if (busParam == B_LEVEL || busParam == B_GRID) busSet(bus[busParam] + (up ? step : -step));
  else busSet(up);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  bool level = busParam == B_LEVEL;
  int v = level ? to : to >= 64;
  if (pickup(level ? from : from >= 64, v, bus[busParam], level ? 3 : 0)) busSet(v);
```
```cpp
  // knob travel split evenly between the values
  byte n = busParam == B_LEVEL ? 128 : busParam == B_GRID ? 4 : 2;
  int v = (uint16_t)to * n / 128;
  if (pickup((uint16_t)from * n / 128, v, bus[busParam], n == 128 ? 3 : 0)) busSet(v);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  // bus config: hold Left = default, hold Right = value from before config
  if (hold && side == 1 && fxChan[1] == 3 && fxConfig[1] && (d == D_LEFT || d == D_RIGHT)) {
    busSet(d == D_RIGHT ? busBefore[busParam] : busParam == B_LEVEL ? 102 : 0);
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
```
```cpp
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
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      if (fxConfig[1]) memcpy(busBefore, bus, B_COUNT);
```
```cpp
      if (fxConfig[1]) memcpy(busBefore, bus, B_COUNT);
      else memcpy(busSaved, bus, B_COUNT);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  else if (cfgOn && d == D_PUSH) toggleConfig();  // any stick leaves config
```
```cpp
  else if (cfgOn && d == D_PUSH && s < 8) toggleConfig();  // a track stick leaves config
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  if (d == D_PUSH) { toggleSuper(); return; }  // any stick
  if (s < 8) return;
```
```cpp
  if (s < 8) return;
  if (d == D_PUSH) { toggleSuper(); return; }  // either big stick
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  byte pulse = (now - beatAt) % beatMs < beatMs / 4 ? 255 : 150;
```
```cpp
  byte pulse = !sv[S_RFLASH] || (now - beatAt) % beatMs < beatMs / 4 ? 255 : 150;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    if (m == M_EMPTY) {
      if (startMuted[i]) fill_solid(ring, 4, CRGB(0, 6, 40));
```
```cpp
    // waiting one-shot: outer LEDs breathe, dim red if empty, blue if loaded
    if (ttype[i] == K_SHOT && (m == M_EMPTY || (m == M_MUTE && !pendAt[i]))) {
      ring[0] = m == M_EMPTY ? CRGB(255, 0, 0) : CRGB(0, 40, 255);
      ring[0].nscale8(m == M_EMPTY ? beatsin8(15, 8, 60) : beatsin8(15, 20, 255));
      ring[3] = ring[0];
      continue;
    }
    if (m == M_EMPTY) {
      if (startMuted[i]) fill_solid(ring, 4, CRGB(0, 6, 40));
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    byte at = (uint16_t)pos[i] * (1 << h) % 128;
    uint16_t fill = m == M_REC ? (now - recStart[i]) % len * 1024 / len : at * 8;  // 256 per LED
```
```cpp
    // estimate the position between Mobius reports (1024 = the whole loop)
    uint16_t el = (uint16_t)now - posTime[i];
    if (el > posGap[i]) el = posGap[i];
    uint32_t p = pos[i] * 8;
    if (posGap[i] && posStep[i] < 64) p += (uint32_t)posStep[i] * 8 * el / posGap[i];
    uint16_t fill = m == M_REC ? (now - recStart[i]) % len * 1024 / len : (p << h) % 1024;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
                                CRGB(255, 0, 0), CRGB(0, 255, 70), CRGB(130, 0, 255)};
```
```cpp
                                CRGB(255, 0, 0), CRGB(0, 255, 70), CRGB(130, 0, 255),
                                CRGB(255, 255, 255)};
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    byte n = busParam == B_LEVEL ? (bus[B_LEVEL] * 3 + 63) / 127 : bus[busParam] * 3;
```
```cpp
    byte n = busParam == B_LEVEL ? (bus[B_LEVEL] * 3 + 63) / 127
           : busParam == B_GRID ? bus[B_GRID] : bus[busParam] * 3;
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    mixer.setTrackVolume(TRACK_OUT, value / 127)
```
```python
    mixer.setTrackVolume(TRACK_OUT, value / 127 * UNITY)  # full = 0 dB
```

[Edit][AddAt][`fl/device_LooperController.py`][Before]
```python
def stick(side, code, state):
```
```python
default = {}  # (insert, slot, param) -> value when the script first saw it
live = {}     # value when config mode was entered
saved = {}    # value when config mode was last left


def touch(track, slot, p):  # call before changing a parameter
    key = (track, slot, p)
    value = plugins.getParamValue(p, track, slot)
    default.setdefault(key, value)
    live.setdefault(key, value)
    saved.setdefault(key, value)
    return key


def enter_config(side):
    for key in [k for k in live if k[0] in TRACKS[side]]:
        del live[key]


def leave_config(side):
    for key in default:
        track, slot, p = key
        if track in TRACKS[side] and plugins.isValid(track, slot):
            saved[key] = plugins.getParamValue(p, track, slot)


def reset_param(side, track, slot, previous):
    p = current_param(track, slot)
    if p is None:
        return ""
    key = touch(track, slot, p)
    if previous:
        value = live[key] if config[side] else saved[key]
    else:
        value = default[key]
    plugins.setParamValue(value, p, track, slot)
    return " (previous)" if previous else " (default)"


```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    config[side] = bool(state & 4)
```
```python
    was = config[side]
    config[side] = bool(state & 4)
    if was and not config[side]:
        leave_config(side)
    elif config[side] and not was:
        enter_config(side)
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
        note = " : ON" if code == 2 else " : OFF"
```
```python
        note = " : ON" if code == 2 else " : OFF"
    elif slot is not None and code in (6, 7):
        note = reset_param(side, track, slot, code == 7)
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
            plugins.setParamValue(value / 127, p, track, slot)
```
```python
            touch(track, slot, p)
            plugins.setParamValue(value / 127, p, track, slot)
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    elif 60 <= n <= 65 or 70 <= n <= 75:
```
```python
    elif 60 <= n <= 67 or 70 <= n <= 77:
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
$settings["P7Type0"] = "speedStepRange = 1`nmasterAcceptance = `"accept`"`nleaderAcceptance = `"accept`""
```
```powershell
$settings["P7Type0"] = "speedStepRange = 1`nmasterAcceptance = `"manual`"`nleaderAcceptance = `"accept`""
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Value $set "quantize" "loop" "enum" 3
```
```powershell
  Set-Value $set "masterAcceptance" "manual" "enum" 1      # only P7Record picks the master
```

[New][`README.md`]
`````markdown
# 🎛️ DIY Looper Station

An RC-505-style looper: **8 tracks**, mic and track effects, **42 RGB LEDs**.
Mobius does the looping inside FL Studio. **Mobius leads the tempo, FL follows.**

```
[BIG KNOB L]                                              [BIG KNOB R]
 (MIC STICK) [knob][knob][knob]          [knob][knob][knob] (BUS STICK)
   slider   slider   slider   slider   slider   slider   slider   slider
   ring     ring     ring     ring     ring     ring     ring     ring
   stick 1  stick 2  stick 3  stick 4  stick 5  stick 6  stick 7  stick 8
```

---

## 1. 🔧 First-time setup

### You need
- Windows 11 (24H2 or later), so FL Studio and Mobius can share one MIDI device
- FL Studio, Mobius 3 **build 47**
- Python, `arduino-cli`, the Arduino AVR core, libraries **FastLED** and **MIDIUSB**
- The box connected by USB, plus its serial adapter

> ⚠️ The box is glued shut. Upload only with `upload.ps1`, and only after a
> successful compile. Never add a second 5 V source.

### Install (FL Studio closed, PowerShell in the project folder)
```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

### In FL Studio
1. Press **F10** (MIDI settings).
   - Input **Arduino Leonardo**: controller type **Looper Controller**.
   - Output **Arduino Leonardo**: **Send master sync** on.
   - **External clock sync**: none.
2. Keep a **MIDI Out** channel in the Channel rack named exactly
   `Mobius Trigger` (port 10, into Mobius). It refreshes the LEDs.
3. In Mobius, **Configuration > Plugin Ports**: 1 input, 8 outputs.
4. Press **F9** (mixer) and route:

| Insert | Name | Sends to |
|---|---|---|
| 1-8 | Track 1-8 | 10 and 11 |
| 9 | Mobius | Tracks |
| 10 | Track In | 15 |
| 11 | Track FX In | 12 |
| 12-14 | Track FX 1-3 | next one, 14 to 15 |
| 15 | Track Out (**Bus Level**) | Master |
| 16 | Mic | 17 |
| 17 | Mic In | 18 |
| 18-20 | Mic FX 1-3 | next one, 20 to 21 |
| 21 | Mic Out | Master and Mobius |

---

## 2. 🎵 Normal mode

### Track sticks (1-8)
| Gesture | Normal track | One-shot track |
|---|---|---|
| **Up** (fires at half travel) | Record → stop → overdub on/off | Record → stop → play once. While playing: restart |
| **Down** | Mute / unmute. Empty: arm a muted record | Stop |
| **Left / Right** | Undo / redo | Same |
| **Hold Left / Right** | Halve / double | Same |
| **Push** | Effects on / off | Same |
| **Hold Push** | Track config mode | Same |
| **Hold Down** | Clear this track | Same |
| **Keep holding Down** | Clear all | Same |

The first loop sets the tempo. Later lengths round **up** to 1/8, 1/4, 1/2,
1, 2, 4 ... bars. Press Up again while it rounds up to swap overdub/play.

### Big sticks
| Gesture | Mic stick (left) | Bus stick (right) |
|---|---|---|
| **Left / Right** | Mic FX 1-3 | Track FX 1-3, then Track Bus |
| **Up / Down** | Plugin in that insert | Plugin (on Track Bus: setting) |
| **Push** | Mic config | FX / Bus config |
| **Hold Left** | Selected parameter → default | Same |
| **Hold Right** | → value from when you last left config | Same |
| **Hold Up / Down** | - | Start all / stop all |

Big knobs change the selected effect parameter (right knob on Track Bus: the
bus setting). An effect's *default* is its value when FL loaded the script.

---

## 3. ⚙️ Config modes

### Track config (hold Push on a track stick)
Up / Down picks the parameter for all rings. Left / Right changes that track.
Hold Up / Down jumps between groups. **Hold Left** = default, **Hold Right** =
value from when you entered. **Push a track stick** to leave.

| Group | Parameter | Values (default first) | Colour | Note |
|---|---|---|---|---|
| Play | One-shot | Off, On (track 7: On) | White | Empty track only |
| Play | Reverse | Off, On | Purple | Needs a loop |
| Record | Auto record | Off, 1-4 | Red | |
| Record | Start | Beat, Bar | Orange | First loop ignores it |
| Record | Length | Auto, 1/8 ... 32 | Value colour | Not with auto record |
| Time | Grid | Loop, Off, Subcycle, Cycle | Value colour | Overdub only |
| Time | Sync | Grid, Free (track 8: Free) | Green | Empty track only |

### Mic and effect config (push a big stick)
| Gesture | Result |
|---|---|
| Up / Down | Pick a parameter |
| Big knob | Change it |
| Left / Right | Plugin on / off |
| Hold Left / Right | Default / value from when you entered |
| Push the same stick | Leave |

### Track Bus (right stick, 4th slot)
Push for config, then Left / Right changes the value. The **right big knob**
works with or without config.

| Setting | Values | Colour |
|---|---|---|
| After record | Play, Overdub | Yellow |
| Free Start | Off, On | Orange |
| Ghost record | Off, On | Blue |
| Metronome | Off, On | Red |
| Level (insert 15) | 0 to 0 dB | Green |
| FX quantize | Off, On | Purple |
| Grid of all tracks | Off, Subcycle, Cycle, Loop | White |

---

## 4. 🛠️ SuperConfig

Hold the **mic stick Left** and the **bus stick Right** together (3 s).
Mic stick Up / Down picks, Left / Right changes, Hold Up / Down jumps groups,
Hold Left = default, Hold Right = value from when you entered. The left big
knob sets the value. **Push either big stick** to save and leave.

The white top LED counts settings 1-10 from the left. Settings 11-14 use a
**pink** LED in positions 1-4. The rings show the value.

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

All of these are saved on the box. It only goes idle when **every track is
empty** and you are not in a config mode.

---

## 5. 💡 What the lights mean

| Ring | Meaning |
|---|---|
| Slow breathing red | First recording |
| Red filling | Recording |
| Green filling | Playing |
| Yellow filling | Overdubbing |
| Blue filling | Muted |
| Red dot moving | Waiting for sound or beat |
| Dim blue | Empty, muted record armed |
| LEDs 1 and 4 breathing dim red | Empty one-shot |
| LEDs 1 and 4 breathing blue | One-shot ready |

| Blink | Waiting for |
|---|---|
| Yellow / Green | Overdub / stop or play |
| Purple / Cyan | Undo / redo |
| White | Halve or double |
| Orange | Effects switch |

A double red flash means cleared, or not possible now.

---

## 6. 🩺 If something is wrong
| Problem | Check |
|---|---|
| Swinging light, sticks do nothing | Bridge log `%LOCALAPPDATA%\LooperBridge.log` |
| LEDs don't follow Mobius | The `Mobius Trigger` channel |
| FL script errors | View > Script output |
| Mobius errors | `tracelog.txt` in `%LOCALAPPDATA%\Circular Labs\Mobius` |
| Mobius freezes | Known issue. Keep the log and restart FL |
`````

[Edit][AddAt][`PROJECT.md`][After]
```markdown
Never edit `symbols.xml`, `static.xml` or `help.xml`.
```
```markdown
- `README.md` is the user guide. Update it with every change in behaviour.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
phase **7al** (not tested yet).
```
```markdown
phase **7am** (not tested yet).
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
Push, Push hold.
```
```markdown
Push, Push hold, Hold Left, Hold Right.
```

[Edit][AddAt][`docs/phase7.md`][After]
```markdown
# Phase 7: decisions
```
```markdown

**7am:** "Grid of all tracks" moved from right-stick hold Left/Right to a Track
Bus setting, because those holds now reset. Current behaviour: `README.md`.
```

[Move][`patches/phase7al.md`][`Patches_Backup/phase7al.md`]

[End]
37 steps ok | New: 1, Delete: 0, Rename: 0, Move: 1, Duplicate: 0, AddAt: 4, ReplaceWith: 31, DeleteFrom: 0 -> 7 files written, 1 deleted

---

# Notes for you

## Apply (FL closed)
```powershell
git add -A; git commit -m "before 7am"
python .apply.py patches\phase7am.md . --dry
python .apply.py patches\phase7am.md .
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
```
Only if it compiles:
```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

## What your logs show
- **`1_log.txt`:** no script errors. It stops right after start-up, so it can't show anything later.
- **One-shot crash:** Mobius's script engine loses variables (`loose`, `f`) and arguments around `P7Record`. It looks like the old freeze. I see nothing that ties it to the one-shot, and this patch doesn't claim to fix it.
- **Leader / master:** my 7al change to `accept` is the likely cause. Mobius made track 1 master by itself, then the record script's `TransportMaster` call disconnected it. Grid tracks now use `manual`. This is an inference from the log, so check it first.

## Changed from what you may expect
- **Grid of all tracks** is now the last Track Bus setting (white). Its old gesture is now reset.
- **SuperConfig** closes only on a big stick push.
- **Ring ease** may still show Low, because 7al could have saved it. Hold Left on setting 12.
- **Ring position** is now estimated between Mobius reports, so ease should look smoother.

## Tests
1. Clear all. Record track 1, then track 2. Track 1 should be leader **and** master, and FL should follow.
2. One-shot: empty shows dim red on LEDs 1 and 4, loaded shows blue, playing shows progress.
3. Bus Level: full knob puts insert 15 at 0 dB.
4. Bus config: change a value, leave, change it with the knob, then hold Right. It returns to the value you left with.
5. The same on the mic stick with an effect parameter. Also try hold Left.
6. Mute everything and wait over 60 s: no dimming. Clear all and wait: it dims.
7. SuperConfig 12-14, as in your table.

## Your small-knob question
Don't configure anything by hand yet. The knobs can probably drive each effect slot's **mix level** from the FL script (0 = bypass, 100% = full), whatever plugin is in it. I haven't verified that call, so the next patch should test it on one insert first.

## Questions
1. "Leaves the Config mode of that track": I made a push on any track stick leave track config (it covers all tracks). Did you want something else?
2. In mic/effect config, Left is **on** and Right is **off**. Should I swap them?

## Next
1. Patcher / effect amounts, starting with the one-insert test.
2. Tempo: set, tap (Mobius has `TransportTap`) and tempo source.
3. Saving settings in the FL project, later.
4. The visualizer stays on hold.
