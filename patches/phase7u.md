# Phase 7u: small SimFeedback, preset length, Free Start, first part of config mode (not tested)

[New][`mobius/SimFeedback.msl`]
```text
#name SimFeedback
#meta periodic 1

// every 0.1 s, report each track on MIDI channel 16 (15 counting from 0)
// CC 1-8 = state, CC 11-18 = loop position, CC 31-38 = cycle count
// state: 0 empty, 1 record, 2 overdub, 3 mute, 4 play, 5 waiting
// KEEP THIS TINY: no static variables, no maths, nothing outside "in all".
in all {
  var code = 4
  if mode == "Reset" { code = 0 }
  else if mode == "Record" { code = 1 }
  else if mode == "Overdub" { code = 2 }
  else if mode == "Mute" { code = 3 }
  else if mode == "Synchronize" or mode == "Threshold" { code = 5 }

  // an empty track that was muted in advance is still empty
  if loopFrames == 0 and mode == "Mute" { code = 0 }

  var pos = 0
  if loopFrames > 0 { pos = ScaleRange(loopFrame loopFrames 127) }

  MidiOut("control" 15 trackNumber code)
  MidiOut("control" 15 (trackNumber + 10) pos)
  MidiOut("control" 15 (trackNumber + 30) cycleCount)
}
```

[New][`mobius/scripts/P7Record.msl`]
```text
#name P7Record
// Record for the sticks, the UI button and the R key.
// Lengths: 1/8, 1/4, 1/2, 1, 2 ... 64 bars. Sample rate 44100.
// slipTime holds the preset length: 0 Auto, 1 = 1/8 bar ... 10 = 64 bars
track variable take = 0

// loops on tracks 1-6; f = shortest finished one
var mine = 0
if loopFrames > 0 { mine = 1 }
var total = 0
var f = 0
in all {
  if trackNumber < 7 and loopFrames > 0 {
    total = total + 1
    if mode != "Record" {
      if f == 0 or loopFrames < f { f = loopFrames }
    }
  }
}
var lead = 0
if trackNumber < 7 and total == mine { lead = 1 }
var loose = lead
if trackNumber >= 7 { loose = 1 }

// beat length in samples; taken from a finished loop when there is one
var minute = 2646000
var beat = minute / transportTempo
if loose == 0 and f > 0 {
  var size = f * transportTempo
  if size > 42336000 { f = f / 2 size = size / 2 }
  if size > 42336000 { f = f / 2 size = size / 2 }
  if size > 42336000 { f = f / 2 size = size / 2 }
  if size > 42336000 { f = f / 2 size = size / 2 }
  if size > 42336000 { f = f / 2 size = size / 2 }
  if size > 42336000 { f = f / 2 size = size / 2 }
  var q = size + 661500
  q = q / 1323000
  var n = 0
  if q >= 32 { q = q - 32 n = n + 32 }
  if q >= 16 { q = q - 16 n = n + 16 }
  if q >= 8 { q = q - 8 n = n + 8 }
  if q >= 4 { q = q - 4 n = n + 4 }
  if q >= 2 { q = q - 2 n = n + 2 }
  if q >= 1 { n = n + 1 }
  if n > 0 {
    beat = f * 2
    beat = beat / n
  }
}

var ending = 0
if mode != "Record" and mode != "Synchronize" {
  take = take + 1
  var mytake = take
  if loose == 1 { recordUnit = "none" }
  else { recordUnit = "beat" }
  Record

  // preset length: stop by itself
  if slipTime > 0 {
    var units = 1
    if slipTime >= 2 { units = 2 }
    if slipTime >= 3 { units = 4 }
    if slipTime >= 4 { units = 8 }
    if slipTime >= 5 { units = 16 }
    if slipTime >= 6 { units = 32 }
    if slipTime >= 7 { units = 64 }
    if slipTime >= 8 { units = 128 }
    if slipTime >= 9 { units = 256 }
    if slipTime >= 10 { units = 512 }
    var cut = 0
    if loose == 0 and units == 1 {
      units = 2
      cut = 1
    }
    var half = beat / 2
    var target = units * half
    var goal = target
    if loose == 0 { goal = target - half }

    var wake = target - half
    var ms = wake / 441
    ms = ms * 10
    if ms > 0 { wait msec ms }
    if mode == "Synchronize" {
      ms = beat / 441
      ms = ms * 10
      wait msec ms
    }
    if take == mytake and mode == "Record" {
      var left = goal - loopFrame
      ms = left / 441
      ms = ms * 10
      if ms > 0 { wait msec ms }
      // take differs if the track was cleared and recorded again meanwhile
      if take == mytake and mode == "Record" {
        ending = 1
        if cut == 1 { ending = 2 }
      }
    }
  }
}
else {
  ending = 1
}

if ending == 2 {
  Record
  wait last
  Divide
}
else if ending == 1 {
  if trackNumber >= 7 {
    recordUnit = "none"
    Record
    // one-shot: stay quiet until it is played
    if trackNumber == 7 {
      wait last
      if mode != "Mute" { Mute }
    }
  }
  else if lead == 1 {
    // first loop: sets the tempo, then restarts FL on its downbeat
    recordUnit = "none"
    Record
    wait last
    TransportMaster(trackNumber)
    wait loop

    var g = loopFrames
    var big = g * transportTempo
    if big > 42336000 { g = g / 2 big = big / 2 }
    if big > 42336000 { g = g / 2 big = big / 2 }
    if big > 42336000 { g = g / 2 big = big / 2 }
    if big > 42336000 { g = g / 2 big = big / 2 }
    if big > 42336000 { g = g / 2 big = big / 2 }
    if big > 42336000 { g = g / 2 big = big / 2 }
    var p = big + 661500
    p = p / 1323000
    var m = 0
    if p >= 32 { p = p - 32 m = m + 32 }
    if p >= 16 { p = p - 16 m = m + 16 }
    if p >= 8 { p = p - 8 m = m + 8 }
    if p >= 4 { p = p - 4 m = m + 4 }
    if p >= 2 { p = p - 2 m = m + 2 }
    if p >= 1 { m = m + 1 }
    var tenths = transportTempo * 10
    if m > 0 {
      var exact = m * 13230000
      exact = exact / g
      var above = exact - tenths
      var below = tenths - exact
      if above <= 15 and below <= 15 { tenths = exact }
    }
    if tenths >= 600 and tenths <= 1870 {
      var t = tenths * 10
      t = t - 6000
      var hi = 0
      if t >= 8192 { t = t - 8192 hi = hi + 64 }
      if t >= 4096 { t = t - 4096 hi = hi + 32 }
      if t >= 2048 { t = t - 2048 hi = hi + 16 }
      if t >= 1024 { t = t - 1024 hi = hi + 8 }
      if t >= 512 { t = t - 512 hi = hi + 4 }
      if t >= 256 { t = t - 256 hi = hi + 2 }
      if t >= 128 { t = t - 128 hi = hi + 1 }
      MidiOut("control" 15 19 hi)
      MidiOut("control" 15 20 t)
    }
    MidiOut("control" 15 21 127)
  }
  else if mode != "Record" {
    Record
  }
  else {
    var len = beat / 2
    if loopFrame > len { len = len * 2 }
    if loopFrame > len { len = len * 2 }
    if loopFrame > len { len = len * 2 }
    if loopFrame > len { len = len * 2 }
    if loopFrame > len { len = len * 2 }
    if loopFrame > len { len = len * 2 }
    if loopFrame > len { len = len * 2 }
    if loopFrame > len { len = len * 2 }
    if loopFrame > len { len = len * 2 }

    if len < beat {
      // 1/8 bar: record one beat, then halve it
      Record
      wait last
      Divide
    }
    else {
      // stop half a beat early; Mobius then ends exactly on the beat
      var early = beat / 2
      var remain = len - early
      remain = remain - loopFrame
      var wms = remain / 441
      wms = wms * 10
      if wms > 0 { wait msec wms }
      if mode == "Record" { Record }
    }
  }
}
```

[New][`mobius/scripts/P7Double.msl`]
```text
#name P7Double
// tells the board when a loop really doubled, so the halved LEDs stay right
wait cycle
var before = loopFrames
InstantMultiply
wait last
if loopFrames > before { MidiOut("control" 15 (trackNumber + 40) 1) }
```

[New][`mobius/scripts/P7Redo.msl`]
```text
#name P7Redo
if mode != "Record" {
  wait loop
  wait msec 5
  var before = loopFrames
  Redo
  wait last
  // the loop got shorter: first layer of a halve, so redo the second too
  if loopFrames < before { Redo }
  else if loopFrames > before { MidiOut("control" 15 (trackNumber + 40) 1) }
}
```

[Edit][ReplaceWith][`mobius/scripts/P7Undo.msl`]
```text
  waiting = 0
}
```
```text
  // shorter than before: a double was undone
  if copies > 1 and loopFrames > 0 and loopFrames < before {
    MidiOut("control" 15 (trackNumber + 40) 0)
  }
  waiting = 0
}
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
uint32_t tempoAt;
```
```cpp

// track config mode and what it sets (saved in EEPROM 4-12)
const byte LEN_MAX = 10;  // 0 Auto, 1 = 1/8 bar ... 10 = 64 bars
byte lenSel[8], lenBefore[8];
bool freeStart, freeBefore, cfgOn;
byte cfgParam;            // 0 Length, 1 Free Start
uint32_t recDue[8];       // Record note waiting to be sent
byte doubled[8];          // how many times each loop was doubled
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  mode[i] = v;
```
```cpp
  mode[i] = v;
  if (v == M_EMPTY) doubled[i] = 0;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
byte halved[8];    // 0 full, 1 half, 2 quarter, 3 smaller
```
```cpp
byte cycles[8];    // Mobius cycleCount: equal pieces in the loop
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      else if (n >= 31 && n <= 38) halved[n - 31] = v;
```
```cpp
      else if (n >= 31 && n <= 38) cycles[n - 31] = v;
      else if (n >= 41 && n <= 48) {
        if (v) doubled[n - 41]++;
        else if (doubled[n - 41]) doubled[n - 41]--;
      }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      else if (n == 20) {  // low half; repeated every 2 s for a restarted FL
        uint16_t t = tempoHi * 128 + v;
        if (t != sentTempo || now - tempoAt > 2000) {
          sentTempo = t; tempoAt = now; sendCC(80, tempoHi); sendCC(81, v);
        }
      }
```
```cpp
      else if (n == 20) { sentTempo = tempoHi * 128 + v; sendTempo(); }
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
// ---------- MIDI in ----------
```
```cpp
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

```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
// 0x4D: ignores the old 90/10 values
```
```cpp
  for (byte i = 0; i < 8; i++) if (EEPROM.read(4 + i) <= LEN_MAX) lenSel[i] = EEPROM.read(4 + i);
  freeStart = EEPROM.read(12) == 1;
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
// Lengths and tempo are handled by
```
```cpp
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

```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  tapNote(i * 8 + (record ? N_REC : N_DUB));
```
```cpp
  if (mode[i] == M_EMPTY) {  // settings first, Record 10 ms later
    sendSetting(i * 16 + lenSel[i]);
    sendSetting(i * 16 + 11 + freeStart);
    recDue[i] = millis() + 10;
  } else tapNote(i * 8 + (record ? N_REC : N_DUB));
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  bool empty = mode[i] == M_EMPTY;
```
```cpp
  if (d == D_PUSH && hold) { toggleConfig(); return; }
  if (cfgOn) {
    if (d != D_PUSH) configAction(i, d, hold);
    return;
  }
  bool empty = mode[i] == M_EMPTY;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      trackUp(s);
```
```cpp
      if (cfgOn) configAction(s, D_UP, false);
      else trackUp(s);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
stage[s] == 1 && s < 8 && d == D_DOWN
```
```cpp
stage[s] == 1 && !cfgOn && s < 8 && d == D_DOWN
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    byte h = m == M_REC ? 0 : halved[i];
    byte used = h == 0 ? 4 : h == 1 ? 2 : 1;
    if (h > 2 && now % 300 < 150) continue;
    byte step = (m == M_REC ? (now - recStart[i]) % len * 8 / len : pos[i] * 2 * used / 128) + 1;
```
```cpp
    byte pieces = 0;
    for (byte c = cycles[i]; c > 1; c >>= 1) pieces++;
    byte h = (m == M_REC || pieces <= doubled[i]) ? 0 : pieces - doubled[i];
    byte used = h == 0 ? 4 : h == 1 ? 2 : 1;
    if (h > 2 && now % 300 < 150) continue;
    byte at = h ? (uint16_t)pos[i] * cycles[i] % 128 : pos[i];  // place in one piece
    byte step = (m == M_REC ? (now - recStart[i]) % len * 8 / len : at * 2 * used / 128) + 1;
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
const byte SMALL[2][3]
```
```cpp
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

```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
  releaseNotes();
```
```cpp
  bool loops = false;
  for (byte i = 0; i < 6; i++) loops |= mode[i] != M_EMPTY;
  if (!loops) sentTempo = 0;
  else if (sentTempo && millis() - tempoAt > 2000) sendTempo();  // for a restarted FL
  for (byte i = 0; i < 8; i++) {
    if (recDue[i] && (int32_t)(millis() - recDue[i]) >= 0) {
      recDue[i] = 0;
      tapNote(i * 8 + N_REC);
    }
  }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
tempoAt ? sentTempo
```
```cpp
sentTempo ? sentTempo
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
event.midiChan == 0:
```
```python
event.midiChan in (0, 2):
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
# the board picks the master
```
```powershell
  Set-Value $set "recordStart" "recordUnit" "enum" 0       # Free Start off
  Set-Value $set "recordAlign" "pad" "enum" 0
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
function Set-Binding($note, $symbol, $scope) {
  $b = $base.SelectSingleNode("Binding[@trigger='note'][@value='$note'][@channel='1']")
```
```powershell
function Set-Binding($note, $symbol, $scope, $channel = 1) {
  $b = $base.SelectSingleNode("Binding[@trigger='note'][@value='$note'][@channel='$channel']")
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
$b.SetAttribute("channel", "1")
```
```powershell
$b.SetAttribute("channel", "$channel")
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Binding 58 "P7Mute" 8
```
```powershell
# one-line setting scripts, sent by the board on MIDI channel 3
$settings = @{}
for ($n = 0; $n -le 10; $n++) { $settings["P7Len$n"] = "slipTime = $n" }
$settings["P7Slip0"] = 'recordStart = "recordUnit"'
$settings["P7Slip1"] = 'recordStart = "immediate"'
for ($t = 0; $t -lt 8; $t++) {
  for ($n = 0; $n -le 10; $n++) { Set-Binding ($t * 16 + $n) "P7Len$n" ($t + 1) 3 }
  Set-Binding ($t * 16 + 11) "P7Slip0" ($t + 1) 3
  Set-Binding ($t * 16 + 12) "P7Slip1" ($t + 1) 3
}
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
$registry.Save($registryPath)
```
```powershell
foreach ($name in $settings.Keys) {
  $dst = Join-Path $Mobius "scripts\$name.msl"
  [IO.File]::WriteAllText($dst, "#name $name`n$($settings[$name])`n")
  if (-not $files.SelectSingleNode("File[@name='$name']")) {
    $entry = $registry.CreateElement("File")
    $entry.SetAttribute("path", $dst)
    $entry.SetAttribute("name", $name)
    $entry.SetAttribute("added", "$([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds())")
    [void]$files.AppendChild($entry)
  }
}
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
Reports track state and tempo every 0.1 s
```
```markdown
Reports state, position, cycle count every 0.1 s. Keep it tiny
```

[Edit][DeleteFrom][`PROJECT.md`][First[Find[`### Added, not tested`]]-[Last[Find[`4. The rest of phase 7`]]]]

[Edit][AddAt][`PROJECT.md`][Before]
```markdown
### Not confirmed
```
```markdown
### Confirmed in 7t
- Halved LEDs, redo after undo, one-shot on track 7, overdub quantize on track 8.
- With `SimFeedback` off there were no crashes.

### Added in 7u, not tested
- `SimFeedback` back to its small form at full speed; tempo maths moved to `P7Record`.
- Preset length per track, Free Start, config mode with those two parameters.

### Known problems
- Crash (`ilbridge.exe`, read of 0x88), tied to the large `SimFeedback` of 7s/7t.
  7u should fix it; not proven yet. Keep `crash_tracelog.txt` until it is.
- FL gets its tempo from the first loop only.

### Next
1. Test 7u, the crash first.
2. Second half of phase 7: full config mode, then SuperConfig and track bus.

```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| From Mobius | 16 | CC 19/20 (bpm-60)*100 high/low, 21 first loop downbeat, 31-38 halved (0-3) |
```
```markdown
| From Mobius | 16 | CC 19/20 (bpm-60)*100 high/low, 21 first loop downbeat, 31-38 cycle count, 41-48 doubled (1) / double undone (0) |
| To Mobius | 3 | Note (track-1)*16 + setting: 0-10 preset length, 11/12 Free Start off/on |
```

[Edit][AddAt][`PROJECT.md`][Before]
```markdown
keeps the piece under the playhead
```
```markdown
- A large periodic script crashed Mobius. Keep `SimFeedback` free of static
  variables and maths; do one-off work in the scripts run by a press.
```

[Edit][AddAt][`docs/phase7.md`][Before]
```markdown
## Effect colours (Q10)
```
```markdown
## Preset length, Free Start, config mode (7u)

- **Length** (per track): Auto, 1/8, 1/4, 1/2, 1, 2, 4, 8, 16, 32, 64 bars.
  Auto works as before. Otherwise recording stops by itself. Stored in the
  track's unused `slipTime` parameter.
- **Free Start** (all tracks): a follower starts recording at once and is padded
  back to the beat (`recordStart = immediate`, `recordAlign = pad`). It moves to
  the track bus later.
- Config mode is for **all 8 tracks at once**. Choosing a parameter chooses it
  for every track; changing a value changes only the touched track.
- Second half of phase 7: the other config parameters from the summary.

```

[Edit][AddAt][`docs/phase7.md`][After]
```markdown
| Push | FX on/off |
```
```markdown
| Hold Push | Config mode on/off (all tracks) |
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
Track config mode, SuperConfig, move mode, effect presets and parameter colours,
track bus, Ghost record, one-shot, reverse on a stick, choosing a length before
recording, per-track auto record, big stick hold actions, visualizer (phase 8).
```
```markdown
The rest of track config mode, SuperConfig, move mode, effect presets and
parameter colours, track bus, Ghost record, reverse on a stick, per-track auto
record, big stick hold actions, visualizer (phase 8).
```

[Delete][`patches/phase7t.md`]
[Delete][`MobiusAppDataFolder/scripts/SimFeedback.msl`]
[Delete][`MobiusAppDataFolder/scripts/P7Double.msl`]
[Delete][`MobiusAppDataFolder/scripts/P7Halve.msl`]
[Delete][`MobiusAppDataFolder/scripts/P7Redo.msl`]
[Delete][`MobiusAppDataFolder/scripts/P7Reverse.msl`]
[Delete][`MobiusAppDataFolder/scripts/P7Undo.msl`]

[End]
42 steps ok | New: 4, Delete: 7, Rename: 0, Move: 0, Duplicate: 0, AddAt: 13, ReplaceWith: 17, DeleteFrom: 1 -> 10 files written, 7 deleted

---

# Summary

**Crash.** `SimFeedback` runs every 0.1 s again. It is now almost the old, small version, plus one line that sends `cycleCount`. The static variables and tempo maths are gone. The tempo is now worked out once, in `P7Record`, when the first loop closes.
Your test shows `SimFeedback` is involved. Which line in it broke Mobius is not proven.

**Preset length.** Each track can be Auto or 1/8 to 64 bars.

**Free Start.** This is my name for your "slip" setting. When on, recording starts as you press, and Mobius pads back to the beat, so the loop stays in time.

**Config mode.** Only Length and Free Start for now. The rest is noted for the second half of phase 7.

**Cleanup.** Removed the applied 7t patch and the old script copies in `MobiusAppDataFolder/scripts`. Your live Mobius folder is not affected by that.

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7u"
python .apply.py patches\phase7u.md . --dry
python .apply.py patches\phase7u.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

Then upload `looper_brain` from Arduino IDE (**Tools > Board**: Arduino Leonardo).

Run `apply_settings.ps1` **without** `-NoFeedback`.

# Controls in config mode

| Gesture on any track stick | Result |
|---|---|
| Hold Push | Enter or leave config |
| Up / Down | Switch between Length and Free Start |
| Left / Right | Change the value |
| Hold Left | Default |
| Hold Right | Value from before you entered |

| Length | Ring colour |
|---|---|
| Auto | White |
| 1/8, 1/4, 1/2 | Purple, Blue, Cyan |
| 1, 2, 4 | Green, Lime, Yellow |
| 8, 16, 32 | Orange, Red, Pink |
| 64 | White, blinking |

Free Start shows 1 orange LED when off and 4 when on.

# Test, one at a time

1. **Scripts load.** Open FL and the Mobius window, then close FL. This should show `0`:

```powershell
(Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -CaseSensitive -Pattern "^\s*Error:").Count
```

If it doesn't, note the lines. `HostAnalyzer` and `recordSyncThreshold` errors were already there before this patch. Any `Msl` error matters.

2. **Crash.** Record, halve, double, undo and clear on several tracks for 15 minutes.
3. **Auto still works.** With all tracks on Auto, record track 1, then track 2. FL should take the tempo.
4. **Config display.** Hold Push: all rings turn white. Right on track 3: only track 3 changes. Hold Push: back to normal.
5. **Preset on a follower.** Set track 2 to 1 bar. With track 1 playing, press Up once. It should stop and play by itself after 4 beats.
6. **Short preset.** Set 1/4, then 1/8, on an empty track. Check the lengths by ear.
7. **Preset as first loop.** Clear all, set track 1 to 4 bars, press Up once. It uses the current Mobius tempo.
8. **Manual stop wins.** Set 8 bars, then press Up again after about 2 bars. It should stop at 2 bars.
9. **Long preset.** Set 16 bars on a follower and check it is not one beat long or short.
10. **Free Start.** Turn it on. With track 1 playing 8 bars, press Up on an empty track just after a beat. Recording should start at once and the loop should stay in time.
11. **Halved LEDs.** Halve, double, halve, then undo each step. The ring should follow.
12. **One-shot and track 8.** Repeat your 7t tests 5 to 7.

The parts I trust least are the timed stop (5 to 9) and Free Start (10). Mobius may handle waits or `immediate` differently than I expect.

# What to do next

| Result | Do this |
|---|---|
| Still crashes | Delete the `cycleCount` line in `mobius/SimFeedback.msl`, run `apply_settings.ps1`, and test again. Send me the new `tracelog.txt`. |
| A preset never stops, or stops wrong | Tell me the preset, the track, the tempo, and whether it was the first loop. |
| Free Start waits or drifts | Send the `tracelog.txt` from that try. |
| Everything passes | Commit, then we start the second half: full config mode (one-shot, reverse, auto record, action grid, sync). |

To go back (FL closed): run `git checkout -- .` and `git clean -n` to see any new files. Then copy the files from the newest `backup_...` folder in `%LOCALAPPDATA%\Circular Labs\Mobius` over the originals (`session.xml` goes in `sessions\Default`), and upload the sketch again.
