# Phase 7k: tempo decimals, FL downbeat start, Mobius record script, cleanup (not tested)

[Move][`mobius/tests/P7Halve.msl`][`mobius/scripts/P7Halve.msl`]
[Move][`mobius/tests/P7Double.msl`][`mobius/scripts/P7Double.msl`]
[Move][`mobius/tests/P7Undo.msl`][`mobius/scripts/P7Undo.msl`]
[Move][`mobius/tests/P7Redo.msl`][`mobius/scripts/P7Redo.msl`]
[Move][`mobius/tests/P7Reverse.msl`][`mobius/scripts/P7Reverse.msl`]

[New][`mobius/scripts/P7Record.msl`]
```text
#name P7Record
// Record for the sticks, the UI button and the R key.
// Allowed lengths: 1/8, 1/4, 1/2, 1, 2 ... 64 bars. Sample rate 44100.
var me = trackNumber
var others = 0
in all { if trackNumber != me and trackNumber < 8 and loopFrames > 0 { others = 1 } }

if me == 8 {
  Record(recordUnit=:none)
}
else if others == 0 {
  // first loop: free length, sets the tempo, then restarts FL on its downbeat
  var stopping = mode == "Record"
  Record(recordUnit=:none)
  if stopping {
    wait last
    TransportMaster(me)
    wait loop
    MidiOut("control" 15 21 127)
  }
}
else if mode != "Record" {
  Record
}
else {
  var beat = 2646000 / transportTempo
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
    var ms = (len - beat / 2 - loopFrame) * 1000 / 44100
    if ms > 0 { wait msec ms }
    if mode == "Record" { Record }
  }
}
```

[Edit][ReplaceWith][`mobius/SimFeedback.msl`]
```text
  // tempo for FL, offset by 60 to fit in 0-127
  if trackNumber == 1 and transportTempo >= 60 and transportTempo <= 187 {
    MidiOut("control" 15 19 (transportTempo - 60))
  }
```
```text
  // tempo for FL as (bpm - 60) * 100, split into two 7-bit values
  if trackNumber == 1 and transportTempo >= 60 and transportTempo <= 187 {
    var t = transportTempo * 100 - 6000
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
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
uint16_t offAt[81];  // 64 transport stop, 65-72 first record, 73-80 make master
```
```cpp
uint16_t offAt[65];  // 64 = transport stop
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  for (byte n = 0; n < 81; n++) {
```
```cpp
  for (byte n = 0; n < 65; n++) {
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
bool fxSend[8], startMuted[8], firstRec[8];
```
```cpp
bool fxSend[8], startMuted[8];
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  if (mode[i] == M_REC && v != M_REC) {
    startMuted[i] = false;
    // the first loop has ended: its length becomes the tempo
    if (firstRec[i] && v != M_EMPTY) tapNote(73 + i);
    firstRec[i] = false;
  }
```
```cpp
  if (mode[i] == M_REC && v != M_REC) startMuted[i] = false;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  firstRec[i] = false;
  flash(i, CRGB(255, 0, 0), F_TWICE);
```
```cpp
  flash(i, CRGB(255, 0, 0), F_TWICE);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
// Loop lengths are Mobius's job; the board only says which button was used.
void trackUp(byte i) {
  if (mode[i] == M_EMPTY) {  // first loop = tracks 1-7 hold nothing else
    firstRec[i] = i < 7;
    for (byte t = 0; t < 7; t++)
      if (t != i && mode[t] != M_EMPTY) firstRec[i] = false;
  }
  bool record = mode[i] == M_EMPTY || mode[i] == M_REC || mode[i] == M_WAIT;
  tapNote(!record ? i * 8 + N_DUB : firstRec[i] ? 65 + i : i * 8 + N_REC);
}
```
```cpp
// Lengths and tempo are handled by mobius/scripts/P7Record.msl.
void trackUp(byte i) {
  bool record = mode[i] == M_EMPTY || mode[i] == M_REC || mode[i] == M_WAIT;
  tapNote(i * 8 + (record ? N_REC : N_DUB));
}
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
byte sentTempo;            // last tempo passed to FL, and when
```
```cpp
byte tempoHi;
uint16_t sentTempo;        // last tempo passed to FL, and when
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      // repeated every 2 s, so a restarted FL gets it too
      else if (n == 19 && (v != sentTempo || now - tempoAt > 2000)) {
        sentTempo = v; tempoAt = now; sendCC(80, v);
      }
```
```cpp
      else if (n == 19) tempoHi = v;
      else if (n == 20) {  // low half; repeated every 2 s for a restarted FL
        uint16_t t = tempoHi * 128 + v;
        if (t != sentTempo || now - tempoAt > 2000) {
          sentTempo = t; tempoAt = now; sendCC(80, tempoHi); sendCC(81, v);
        }
      }
      else if (n == 21) sendCC(82, 127);  // loop downbeat: restart FL
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
Serial.println(tempoAt ? sentTempo + 60 : 0);
```
```cpp
Serial.println(tempoAt ? sentTempo / 100 + 60 : 0);
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
import plugins
```
```python
import plugins
import transport
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
last_tempo = None


def set_tempo(bpm):
    global last_tempo
    if bpm == last_tempo:
        return
    last_tempo = bpm
    print("set tempo", bpm)
    general.processRECEvent(midi.REC_Tempo, bpm * 1000,
                            midi.REC_Control | midi.REC_UpdateControl)
```
```python
tempo_hi = 0
last_tempo = None


def set_tempo(millibpm):
    global last_tempo
    if millibpm == last_tempo:
        return
    last_tempo = millibpm
    general.processRECEvent(midi.REC_Tempo, millibpm,
                            midi.REC_Control | midi.REC_UpdateControl)


def restart():
    # start FL from the top, on the loop's downbeat
    transport.stop()
    transport.start()
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    n = event.data1
    print("cc", n, event.data2)
    if n == 80:  # Mobius tempo minus 60
        event.handled = True
        set_tempo(event.data2 + 60)
    elif n in (20, 21):
```
```python
    global tempo_hi
    n = event.data1
    if n == 80:  # (tempo - 60) * 100, high 7 bits
        event.handled = True
        tempo_hi = event.data2
    elif n == 81:  # low 7 bits
        event.handled = True
        set_tempo(60000 + (tempo_hi * 128 + event.data2) * 10)
    elif n == 82:
        event.handled = True
        restart()
    elif n in (20, 21):
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
$registryPath = Join-Path $Mobius "scripts.xml"
$backup = Join-Path $Mobius ("backup_" + (Get-Date -Format yyyyMMdd_HHmmss))
New-Item -ItemType Directory $backup | Out-Null
Copy-Item $sessionPath, $systemPath, $registryPath $backup
```
```powershell
$registryPath = Join-Path $Mobius "scripts.xml"
$uiPath = Join-Path $Mobius "uiconfig.xml"
$backup = Join-Path $Mobius ("backup_" + (Get-Date -Format yyyyMMdd_HHmmss))
New-Item -ItemType Directory $backup | Out-Null
Copy-Item $sessionPath, $systemPath, $registryPath, $uiPath $backup
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
$base = $system.SelectSingleNode("/SystemConfig/BindingSets/BindingSet[@name='Base']")
```
```powershell
$base = $system.SelectSingleNode("/SystemConfig/BindingSets/BindingSet[@name='Base']")
# Mobius omits value="0"; add it so note 0 is replaced, not duplicated
$base.SelectNodes("Binding[@trigger='note'][not(@value)]") | ForEach-Object { $_.SetAttribute("value", "0") }
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
  Set-Binding ($t * 8 + 4) "P7Undo" ($t + 1)
```
```powershell
  Set-Binding ($t * 8) "P7Record" ($t + 1)
  Set-Binding ($t * 8 + 4) "P7Undo" ($t + 1)
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
function Set-Arguments($note, $text) {
  $base.SelectSingleNode("Binding[@trigger='note'][@value='$note'][@channel='1']").SetAttribute("arguments", $text)
}
for ($t = 0; $t -lt 8; $t++) {
  Set-Binding (65 + $t) "Record" ($t + 1)            # free length record
  Set-Arguments (65 + $t) "recordUnit none"
  Set-Binding (73 + $t) "TransportMaster" ($t + 1)   # this loop sets the tempo
  Set-Arguments (73 + $t) "$($t + 1)"
}
$system.Save($systemPath)
```
```powershell
for ($n = 65; $n -le 80; $n++) {   # bindings the board no longer uses
  $old = $base.SelectSingleNode("Binding[@trigger='note'][@value='$n'][@channel='1']")
  if ($old) { [void]$base.RemoveChild($old) }
}
$key = $base.SelectSingleNode("Binding[@trigger='key'][@value='82']")
if ($key) { $key.SetAttribute("symbol", "P7Record") }
$system.Save($systemPath)

# ---------- UI: the Record button runs the script too ----------
$ui = Read-Xml $uiPath
foreach ($b in $ui.SelectNodes("/UIConfig/ButtonSet/Button[@action='Record']")) {
  $b.SetAttribute("action", "P7Record")
}
$ui.Save($uiPath)
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
$sources = "SimFeedback.msl", "tests\P7Halve.msl", "tests\P7Double.msl",
           "tests\P7Undo.msl", "tests\P7Redo.msl"
```
```powershell
$sources = "SimFeedback.msl", "scripts\P7Record.msl", "scripts\P7Halve.msl",
           "scripts\P7Double.msl", "scripts\P7Undo.msl", "scripts\P7Redo.msl",
           "scripts\P7Reverse.msl"
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
    $checked = $last; $rx = 0; $slow = 0
```
```powershell
    $checked = $last
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
      if ($b.Length) {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $out.Write($b, 0, $b.Length); $last = $now
        $rx += $b.Length; $slow = [Math]::Max($slow, $sw.ElapsedMilliseconds)
      }
```
```powershell
      if ($b.Length) { $out.Write($b, 0, $b.Length); $last = $now }
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
        if ($Test) { Write-Host -NoNewline $text }
        else { Write-Log $text.TrimEnd() }
```
```powershell
        if ($Test) { Write-Host -NoNewline $text }
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
        $checked = $now
        if (-not $Test) { Write-Log "$(Get-Date -Format T) inputBytes=$rx slowestWrite=$slow ms" }
        $rx = 0; $slow = 0
```
```powershell
        $checked = $now
```

[New][`PROJECT.md`]
`````markdown
# DIY RC-505-style looper controller

State as of 29 December 2026. Read this whole file before changing anything.

## 1. Goal
A home-built hardware controller for live looping, like a BOSS RC-505:
Mobius 3 (VST in FL Studio) with 8 tracks, mic and track effects in FL Studio,
and 42 RGB LEDs showing state. **Mobius leads the tempo, FL follows.**

## 2. How to work with me
- Explain menu steps from the beginning. Say where each menu is.
- Don't guess menu names, APIs or parameter names. Check the docs, or say it is unverified.
- Do what I asked. I want 8 separate FL mixer tracks, not a shared-output workaround.
- Test one thing at a time, with a clear check for each step.
- Say whether code has been tested.
- Don't spend tokens on things that aren't needed.
- Loop length rules belong in Mobius scripts, not on the board.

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
| `firmware/looper_brain/` | Pro Micro #2: USB MIDI, gestures, LEDs. `config.h` = calibration |
| `firmware/input_board/` | Pro Micro #1: scans controls |
| `bridge/` | Temporary: passes #1 data to #2 while FL runs; installer |
| `fl/device_LooperController.py` | Notes filter, tempo, FL restart, track FX, big sticks and knobs |
| `mobius/SimFeedback.msl` | Reports track state and tempo every 0.1 s |
| `mobius/scripts/` | Record (lengths, tempo), halve, double, undo, redo, reverse |
| `mobius/apply_settings.ps1` | Writes settings, bindings, buttons and scripts into Mobius |
| `MobiusAppDataFolder/` | Mobius configuration and logs |
| `docs/` | `phase7.md` (decisions), `phase7_summary_v2.md` (full design) |
| `arduino/`, `install_board.ps1`, `flash_serial.ps1`, `bootloader/` | Upload to #1 |
| `programmer/`, `flash_isp.ps1`, `dump/` | ISP recovery and original firmware of #1 |

Live Mobius folder: `%LOCALAPPDATA%\Circular Labs\Mobius`.

## 5. Status
### Confirmed working
- LED strip and LED board; upload to #1; all controls read and calibrated.
- 8 tracks on separate FL inserts.
- Input from the box reaches FL and Mobius.
- FL follows the Mobius transport tempo (whole BPM).

### Added in phase 7k, not tested
- Tempo with decimals.
- FL restarts on the first loop's downbeat.
- `P7Record`: allowed lengths and first-loop tempo for sticks, UI button and R key.

### Next
1. SuperConfig and Patcher.
2. The rest of phase 7 (`docs/phase7.md`).

### Not confirmed
- Whether the lag after recording is gone.
- Big sticks/knobs driving FL effects, muted record, halve/double timing.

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
- #2: LED data on pin 6, strip powered from its own 5 V, 2 A jack (limit 1800 mA).
- #1 is powered only by the serial adapter's 5 V. Never add a second 5 V source.
- The box is glued shut. Keep `checkBoot()` on #1. A crashing sketch on #2 may need
  the box opened.

## 7. MIDI (one device)
| Direction | Channel | Message |
|---|---|---|
| To Mobius | 1 | Note (track-1)*8 + action: 0 Record, 1 Overdub, 2 Mute, 3 Reset, 4 Undo, 5 Redo, 6 Halve, 7 Double |
| To Mobius | 1 | Note 64 transport stop |
| To FL | 2 | CC 20-21 big knobs, 22-24 mic sends, 25-27 track sends, 28-35 faders |
| To FL | 2 | CC 50-57 track FX on/off; 60-65 mic stick; 70-75 track stick (value = 8 + config*4 + bank) |
| To FL | 2 | CC 80/81 tempo (high/low), 82 restart on downbeat |
| From Mobius | 16 | CC 1-8 state (0 empty, 1 rec, 2 dub, 3 mute, 4 play, 5 waiting), 11-18 position |
| From Mobius | 16 | CC 19/20 (bpm-60)*100 high/low, 21 first loop downbeat |
| To device | 16 | CC 102 hold (x20 ms), 103 press %, 104 release % |
| From FL | - | MIDI clock |

Big stick CC order: Up, Down, Left, Right, Push, Push hold.

FL (F10): Arduino Leonardo input = controller type Looper Controller, output has
Send master sync on, External clock sync = none.

## 8. Serial protocols
- #1 to #2: `A5 5A`, 36 x uint16, uint16 push bits, sum byte. #1 sends at 57600.
  #2 also takes `i` (replies `LOOPER`) and `r` (raw values).
- #2 to PC: stick events, and a health line once a second (`# up=...`).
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

## 10. Applying changes (FL closed)
| Changed | Run |
|---|---|
| `looper_brain` | Upload from Arduino IDE (board: Arduino Leonardo) |
| `bridge/` or `fl/` | `powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1` |
| `mobius/` | `powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1` |

## 11. Debugging
- Bridge log: `%LOCALAPPDATA%\LooperBridge.log` (connect and error messages).
- Live board output: close FL, then `.\bridge\looper_bridge.ps1 -Test`.
- FL script errors: View > Script output.
- Mobius errors: `tracelog.txt` in the live Mobius folder.
- Learned: scripts cannot read `syncTempo` (use `transportTempo`). Don't forward
  MIDI clock from the board back to FL.

## 12. References
- Mobius: https://mobius-looper.github.io/doc-main/
- MSL: https://mobius-looper.github.io/doc-script/
- FL mixer API: https://il-group.github.io/FL-Studio-API-Stubs/midi_controller_scripting/mixer/tracks/

## 13. Final phase: open the box (later)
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

[New][`docs/phase7.md`]
```markdown
# Phase 7: decisions

Base design: `phase7_summary_v2.md`. Where this file differs, this file wins.
Status and open work: `PROJECT.md`.

## Answers

| Q | Decision |
|---|---|
| 1 | Length rounds up, no trimming, done in Mobius. Rounding mode selectable on the track bus. "Choose length" is also a per-track parameter. |
| 2 | Up on a muted loop overdubs while muted. Down on an empty track arms a muted record. |
| 3 | SuperConfig: hold mic stick Left and track stick Right together for 3 s. |
| 4 | A track can loop on its own (Sync = Free; now track 8). It never leads. One loop per track. |
| 5 | Plugin ports: 1 input, 8 outputs. |
| 6 | Tempo knob: 1 BPM per step, 53-180. Tap and stick may go outside that range. |
| 7 | Repeat speed removed. |
| 8 | LED limit 1800 mA. |
| 9 | Above 10 steps the colours repeat. |
| 11 | Mobius leads; its script sends the tempo and FL sets it. MIDI clock was dropped. |
| 12 | 1 bar = 4 beats. |
| 13 | Super hold Down on any of the 8 track sticks clears all. |
| 14 | Reverse stays. Overdubbing in reverse is allowed. |

## Effect colours (Q10)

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

## Track sticks today

| Action | Result |
|---|---|
| Up (at 50%) | Empty: record. Recording: play. Loop: overdub on/off |
| Down | Mute on/off. While dubbing: stop dub, then mute. Empty: arm muted record |
| Hold Down 1 s / 2 s | Clear this track / clear all |
| Left / Right | Undo / redo |
| Hold Left / Right | Halve / double |
| Push | FX on/off |

## Not built yet
Track config mode, SuperConfig, move mode, effect presets and parameter colours,
track bus, Ghost record, one-shot, reverse on a stick, choosing a length before
recording, per-track auto record, big stick hold actions, visualizer (phase 8).
```

[New][`.gitignore`]
```text
build/
*.wav
*.log
MobiusAppDataFolder/tracelog.txt
```

[Delete][`mobius/phase7.mcl`]
[Delete][`FL-Log.log`]
[Delete][`patches/cleanup.md`]
[Delete][`patches/phase7.md`]
[Delete][`patches/phase7b.md`]
[Delete][`patches/phase7c.md`]
[Delete][`patches/phase7d.md`]
[Delete][`patches/phase7e.md`]
[Delete][`patches/phase7f.md`]
[Delete][`patches/phase7g.md`]
[Delete][`patches/phase7h.md`]
[Delete][`patches/phase7i.md`]
[Delete][`patches/phase7j.md`]

[End]
44 steps ok | New: 4, Delete: 13, Rename: 0, Move: 5, Duplicate: 0, AddAt: 0, ReplaceWith: 22, DeleteFrom: 0 -> 14 files written, 18 deleted
