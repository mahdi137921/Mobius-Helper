# Phase 6: big sticks/knobs in FL, LED show, bridge autostart, phase 7 questions

Not compiled or run. Apply phase 5 first.

[New][`bridge/looper_bridge.ps1`]
```powershell
# Forwards input board (serial adapter) -> LED board (USB), only while FL Studio runs.
# Installed by install_bridge.ps1. For debugging: close FL, then run with -Test.
param([switch]$Test)
$ErrorActionPreference = "Stop"
$log = Join-Path $env:LOCALAPPDATA "LooperBridge.log"

if (-not $Test) {
  $mutex = New-Object System.Threading.Mutex($false, "LooperBridge")
  if (-not $mutex.WaitOne(0)) { exit }
  Set-Content $log "started $(Get-Date)"
}

$script:lastSaid = ""
function Say($text) {
  if ($text -eq $script:lastSaid) { return }
  $script:lastSaid = $text
  Write-Host $text
  if (-not $Test) { Add-Content $log "$(Get-Date -Format T) $text" }
}

function Test-Wanted { $Test -or [bool](Get-Process -Name FL64 -ErrorAction SilentlyContinue) }

function Open-Port($name, $baud, $dtr) {
  $p = New-Object System.IO.Ports.SerialPort $name, $baud
  $p.DtrEnable = $dtr; $p.ReadTimeout = 300; $p.WriteTimeout = 500
  $p.Open()
  return $p
}

function Read-Bytes($p) {
  $b = New-Object byte[] $p.BytesToRead
  if ($b.Length) { [void]$p.Read($b, 0, $b.Length) }
  return ,$b
}

function Test-Frame($b) {
  for ($i = 0; $i + 76 -lt $b.Length; $i++) {
    if ($b[$i] -ne 0xA5 -or $b[$i + 1] -ne 0x5A) { continue }
    $sum = 0
    for ($j = 2; $j -lt 76; $j++) { $sum += $b[$i + $j] }
    if (($sum % 256) -eq $b[$i + 76]) { return $true }
  }
  return $false
}

function Find-Brain {
  foreach ($n in [System.IO.Ports.SerialPort]::GetPortNames()) {
    $p = $null
    try {
      $p = Open-Port $n 115200 $true
      $p.DiscardInBuffer()
      $p.Write("i" * 80)
      Start-Sleep -Milliseconds 300
      if ($p.ReadExisting().Contains("LOOPER")) {
        Start-Sleep -Milliseconds 200
        $p.DiscardInBuffer()
        return $p
      }
      $p.Close()
    } catch { if ($p) { try { $p.Close() } catch {} } }
  }
}

function Find-Input {
  foreach ($n in [System.IO.Ports.SerialPort]::GetPortNames()) {
    $p = $null
    try {
      $p = Open-Port $n 57600 $false
      Start-Sleep -Milliseconds 300
      if (Test-Frame (Read-Bytes $p)) { return $p }
      $p.Close()
    } catch { if ($p) { try { $p.Close() } catch {} } }
  }
}

while ($true) {
  if (-not (Test-Wanted)) { Say "Waiting for FL Studio"; Start-Sleep -Seconds 2; continue }
  $in = $null; $out = $null
  try {
    $out = Find-Brain
    if (-not $out) { throw "LED board not found" }
    $in = Find-Input
    if (-not $in) { throw "input board not found" }
    Say "Connected: input $($in.PortName), LED board $($out.PortName)"
    if ($Test) { Write-Host "r = raw values, Ctrl+C = stop" }
    $in.DiscardInBuffer()
    $last = [DateTime]::Now
    $checked = $last
    while ($true) {
      $now = [DateTime]::Now
      $b = Read-Bytes $in
      if ($b.Length) { $out.Write($b, 0, $b.Length); $last = $now }
      elseif (($now - $last).TotalSeconds -gt 2) { throw "no data from the input board" }
      if ($out.BytesToRead) {
        $text = $out.ReadExisting()
        if ($Test) { Write-Host -NoNewline $text }
      }
      if ($Test -and [Console]::KeyAvailable -and [Console]::ReadKey($true).KeyChar -eq 'r') { $out.Write("r") }
      if (($now - $checked).TotalSeconds -gt 1) {
        $checked = $now
        if (-not (Test-Wanted)) { break }
      }
      Start-Sleep -Milliseconds 2
    }
  } catch {
    Say "Not connected: $($_.Exception.Message)"
  } finally {
    foreach ($p in $in, $out) { if ($p) { try { $p.Close() } catch {} } }
  }
  Start-Sleep -Seconds 2
}
```

[New][`bridge/install_bridge.ps1`]
```powershell
# Run once: starts the bridge hidden at every login and copies the FL script.
# Run again if you move the project folder. -Uninstall removes the autostart.
param([switch]$Uninstall)
$ErrorActionPreference = "Stop"
$lnk = Join-Path ([Environment]::GetFolderPath("Startup")) "LooperBridge.lnk"

Get-CimInstance Win32_Process -Filter "Name='powershell.exe'" |
  Where-Object { $_.ProcessId -ne $PID -and $_.CommandLine -like '*-File*looper_bridge.ps1*' } |
  ForEach-Object { Stop-Process -Id $_.ProcessId -Force }

if ($Uninstall) {
  if (Test-Path $lnk) { Remove-Item $lnk }
  "Removed."
  exit
}

$fl = Join-Path ([Environment]::GetFolderPath("MyDocuments")) "Image-Line\FL Studio\Settings\Hardware\LooperController"
New-Item -ItemType Directory -Force $fl | Out-Null
Copy-Item (Join-Path $PSScriptRoot "..\fl\device_LooperController.py") $fl -Force

$script = Join-Path $PSScriptRoot "looper_bridge.ps1"
$runArgs = "--headless powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$script`""
$s = (New-Object -ComObject WScript.Shell).CreateShortcut($lnk)
$s.TargetPath = "$env:SystemRoot\System32\conhost.exe"
$s.Arguments = $runArgs
$s.Save()
Start-Process "$env:SystemRoot\System32\conhost.exe" -ArgumentList $runArgs
"Installed. FL script copied to $fl"
```

[New][`fl/device_LooperController.py`]
```python
# name=Looper Controller
# Keeps FL from playing the looper notes, and drives the effects from the
# two big sticks and big knobs. Effects = plugins in the slots of the FX inserts.
import general
import midi
import mixer
import plugins
import ui

TRACKS = ((16, 17, 18), (11, 12, 13))  # side 0 = mic, side 1 = track
NAMES = ("Mic FX", "Track FX")

chan = [0, 0]
config = [False, False]
slot_of = {}    # insert -> selected slot
param_of = {}   # (insert, slot) -> selected parameter
last_knob = [None, None]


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
    elif 60 <= n <= 65 or 70 <= n <= 75:
        event.handled = True
        side = 0 if n < 70 else 1
        stick(side, n - (60 if side == 0 else 70), event.data2)
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  byte code = (d == D_PUSH) ? (hold ? 5 : 4) : d - 1;
  sendCC((side ? 70 : 60) + code, 127);
  if (hold) return;
  if (d == D_PUSH) fxConfig[side] = !fxConfig[side];
  else if (d == D_LEFT || d == D_RIGHT) {
    if (fxConfig[side]) flash(8 + side, d == D_LEFT ? CRGB(255, 255, 255) : CRGB(255, 80, 0));
    else fxChan[side] = (fxChan[side] + (d == D_LEFT ? 2 : 1)) % 3;
  }
}
```
```cpp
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
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
// ---------- main ----------
```
```cpp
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
  const CRGB colors[3] = {CRGB(255, 0, 0), CRGB(255, 200, 0), CRGB(0, 255, 0)};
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
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  fill_solid(leds, NUM_LEDS, CRGB(0, 30, 0));
  FastLED.show();
  delay(500);
```
```cpp
  intro();
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  static uint32_t lastFrame, lastShow;
  readMidi();
  if (readFrame()) {
    lastFrame = millis();
    for (byte s = 0; s < 10; s++) gesture(s);
    updatePots();
    render();
    lastShow = millis();
  } else if (millis() - lastFrame > 200 && millis() - lastShow > 33) {
    lastShow = millis();
    render();
    leds[0] = CRGB(60, 0, 60);  // purple LED 1 = no data from input board
    FastLED.show();
  }
```
```cpp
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
```

[New][`docs/phase7_questions.md`]
```markdown
# Phase 7: design choices

Answer like: `M1=B, M2=A, add 2.1 2.4, remove 3.2`. Each M is one whole design.
Options change the LED board, control board and FL together.
Plugin and FL feature notes are from memory and unverified; we test before building.

## M1. The big idea (pick first)
| Option | What it is | Pros | Cons |
|---|---|---|---|
| A. RC-505 clone | Stick = the 505 track buttons, big knobs = Input FX / Track FX, memories | Familiar, easy to learn from 505 videos | Ignores what your sticks can do |
| B. Performance looper | A, plus Play mode / Scene mode / Config mode | Best for shows, no laptop | Modes must be learned |
| C. Studio looper | Deep editing on the box | Powerful | Slow and risky on stage |

Recommended: B.

## M2. Track section (8 sticks, rings)
| Option | Up | Down | Left / Right | Push | Pros | Cons |
|---|---|---|---|---|---|---|
| A. Current | Rec/Dub | Mute, hold clear | Undo / Redo | FX send | You know it | No true stop or one-shot |
| B. 505 style | Rec > Play > Dub | Stop, hold clear | Undo, Redo / Reverse | FX on/off | Closest to 505 | Mute-in-time is lost |
| C. Show style | Rec > Play > Dub | Mute, hold clear | Left undo, Right FX send | Select track | Sliders/FX can follow the selected track | Redo moves to hold Left |

Extras: add or skip each.
- 2.1 Rec order Rec>Play>Dub or Rec>Dub>Play. Pro: matches your style. Con: one more setting.
- 2.2 Auto record on mic sound (hold Up, red swipe). Pro: clean first beat. Con: breaths can trigger it.
- 2.3 Quantized start/stop to the bar. Pro: tight loops. Con: feels delayed.
- 2.4 One-shot track (drops, risers). Pro: great for shows. Con: needs a per-track setting.
- 2.5 Reverse. 2.6 Half / double speed. Pro: instant variation. Con: easy to hit by mistake.
- 2.7 Momentary solo on hold. Pro: breakdowns. Con: uses a hold gesture.
- 2.8 Hold Left = clear last overdub layers until the first loop. Con: cannot be taken back after redo is lost.
- 2.9 Fade out instead of hard stop. Pro: smooth endings. Con: slower.
- 2.10 Remove Redo. Pro: frees Right. Con: no way back.

## M3. Effects (big sticks, big knobs, small knobs, Patcher)
| Option | Design | Pros | Cons |
|---|---|---|---|
| A. Plain slots (phase 6) | Plugins in insert slots, up to 10 each | Works now, no Patcher | One parameter per knob turn |
| B. One Patcher per FX insert (6) | All effects inside, Control Surface exposes "Type, P1, P2, Level" | Like 505: same knobs mean the same for every effect | Long setup; script access to the surface needs a test |
| C. One Patcher per effect in slots | Each slot is a preset chain | Easy to edit one effect | Up to 30+ Patchers, more CPU to manage |

Recommended: B, built for one insert first. A script cannot load plugins, so all must be preloaded.

Big knob: 3.1 jumps to knob position (now) / 3.2 pickup (no jumps, but a dead zone)
/ 3.3 relative from where it was (smooth, knob position stops meaning anything).

Big stick: 3.4 Left/Right = FX 1/2/3, Up/Down = effect (now) / 3.5 Up/Down = preset,
Push = on/off (faster on stage, less editing) / 3.6 Hold Push = momentary effect
while held (great for drops).

Effect types. Pick any.
| Effect | FL option | Other option | Note |
|---|---|---|---|
| Delay | Fruity Delay 3 | Valhalla Delay (paid) | Sync to tempo |
| Reverb | Fruity Reeverb 2, LuxeVerb | Valhalla Supermassive (free) | Keep wet only |
| Compressor / punch | Fruity Limiter, Maximus | TDR Kotelnikov (free) | Series, not a send |
| Slicer / stutter | Gross Beat | ShaperBox, Effectrix (paid) | Core 505 sound |
| Vocoder | Vocodex | TAL-Vocoder (free) | Needs a synth carrier |
| Hum to bass | Pitcher MIDI out to a synth (test latency) | Vochlea Dubler 2 (paid) | Latency is the risk |
| Octave down (kick/bass) | Pitcher | Soundtoys Little AlterBoy (paid) | Easier than hum to bass |
| Filter sweep | Love Philter, Fruity Filter | | Very useful for beatbox |
| Distortion | Distructor | CamelCrusher (free, old) | |
| Flanger / phaser / chorus | Stock | | |
| Autotune / harmony | Pitcher | MAutoPitch (free) | |
| Tape stop, beat repeat | Gross Beat | | Momentary |
| Riser / freeze | | Freeze reverb | For build-ups |

## M4. Mic channel
| Option | Design | Pros | Cons |
|---|---|---|---|
| A. Mic as 4th bank | Mic FX banks: 0 = Mic (level, pan, gate, comp), 1-3 = effects | Your idea, no new controls | The 3 small LEDs need a 4th look (all off or white) |
| B. Mic config | Hold mic stick Push: 3 small knobs become level, pan, gate | Direct | Sends are frozen while in config |
| C. Fixed | Mic big knob = level, config = pan | Fastest access | Big knob no longer edits effects |

Also: 4.1 mic mute on a hold (stops room noise). 4.2 noise gate preset switch (quiet/loud venue).
4.3 input monitor off. 4.4 clip warning on the LEDs (needs FL to send levels).

## M5. Tempo
| Option | Design | Pros | Cons |
|---|---|---|---|
| A. Tap mode | Hold a combo, tap a stick Up, exit | No accidental taps | A mode to leave |
| B. Tap anytime | Hold track big stick Push, tap Down | Quick | Easier to mistrigger |
| C. First loop sets tempo | Like the 505 | Most natural for beatbox | Needs Mobius to drive FL tempo, must test |

Add: 5.1 metronome on/off, 5.2 metronome level on a knob, 5.3 tempo +/- 1,
5.4 count-in, 5.5 lock tempo after first loop, 5.6 beat flash on one LED only.

## M6. Sliders, knobs, scenes
- 6.1 Sliders = track volume (now). 6.2 Sliders get a second layer (pan or FX send). Pro: more control. Con: values jump unless pickup.
- 6.3 Scenes: save which tracks play, recall on a bar. Pro: verse/chorus. Con: needs a mode.
- 6.4 All start / all stop. 6.5 All clear (long hold, two sticks). 6.6 Mute all but drums.
- 6.7 Song memories (tempo + FX presets). Pro: set list. Con: much more FL work.
- 6.8 Master filter on a knob. 6.9 Master volume. 6.10 Panic: stop all sound, delay tails too.
- 6.11 Record the whole show in FL. 6.12 Save loops to files. 6.13 FL play/stop.
- 6.14 Lock mode: ignore knobs or clears during a show.

## M7. LED colours (red rec, yellow dub, green play stay)
| State | A. Calm 505 | B. Vivid | C. Stage (dim idle) |
|---|---|---|---|
| Muted/stopped with a loop | dim white | blue (now) | dim green |
| Empty | off | faint purple | off |
| FX banks 1/2/3 | cyan/cyan/cyan by position | cyan/magenta/lime | white by position |
| Config mode | magenta (now) | magenta breathing | amber blink |
| Selected track | white corner | white pulse | bright ring |

A pro: clean. Con: less to see. B pro: readable. Con: busy. C pro: good in the dark. Con: weak in daylight.

Also: 7.1 ring shows smooth loop position instead of 8 steps. 7.2 ring shows volume while a slider moves.
7.3 big knob area shows the value while turning (only 1-4 LEDs, so rough).
7.4 effect on/off shown steadily (needs FL to report back). 7.5 bar-end warning before a queued change.
7.6 brightness setting. 7.7 choose intro animation: rainbow (now) / heartbeat / none.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `bridge/looper_bridge.ps1` | Temporary: passes #1 data to #2 while the box is closed |
```
```markdown
| `bridge/looper_bridge.ps1` | Temporary: passes #1 data to #2 while FL runs |
| `bridge/install_bridge.ps1` | Autostarts the bridge at login, copies the FL script |
| `docs/phase7_questions.md` | Open design choices |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- 8 tracks on separate FL inserts (reported done).
```
```markdown
- 8 tracks on separate FL inserts (reported done).
- Phase 5: bridge, firmwares and controls, except big sticks and big knobs in FL.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- Both firmwares, the bridge and the FL script.
```
```markdown
- Phase 6: big sticks/knobs in FL, LED animations, bridge autostart.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- Effect selection and effect state feedback from FL to LEDs.
```
```markdown
- Effect state feedback from FL to LEDs.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| To FL | 2 | CC 50-57 track to Track FX; 60-65 mic stick; 70-75 track stick |
```
```markdown
| To FL | 2 | CC 50-57 track to Track FX; 60-65 mic stick; 70-75 track stick (value = 8 + config*4 + bank) |
```

[Delete][`patches/phase5.md`]

[End]
14 steps ok | New: 4, Delete: 1, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 9, DeleteFrom: 0 -> 6 files written, 1 deleted

---

# Test it

1. Stop the old bridge (Ctrl+C) and close FL. Save this file as `patches\phase6.md`.

        python .apply.py patches\phase6.md . --dry
        python .apply.py patches\phase6.md .

2. Upload `firmware\looper_brain\looper_brain.ino` (board: Arduino Leonardo).
   **Check:** rainbow, spinning rings, white fade, then the swinging waiting light.

3. In PowerShell, in the project folder:

        powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1

   **Check:** "Installed. FL script copied to ...". If your FL user data folder is not
   in Documents, copy `fl\device_LooperController.py` there yourself.

4. Start FL. **Check:** within a few seconds the rings flash green.
   If not, read `%LOCALAPPDATA%\LooperBridge.log`.

5. Press **F10**. Check that **Arduino Leonardo** input is still enabled with
   controller type **Looper Controller** (menu steps as in phase 5).

6. Put Fruity Delay 3 and Fruity Reeverb 2 in two slots of insert 16 (Mic FX 1).
   - Mic stick Up/Down. **Check:** FL's hint bar (top left) names the effect.
   - Turn the mic big knob. **Check:** the parameter in the hint bar changes.
   - Push the mic stick (config), then Up/Down. **Check:** the parameter name changes.
   - In config, Right then Left. **Check:** the slot turns off, then on.
     If it is reversed, tell me: that value is the one call I could not verify.
   - Repeat on the track side with insert 11.

If a big stick or knob does nothing at all (no LED change, no hint): close FL, run

    powershell -ExecutionPolicy Bypass -File .\bridge\looper_bridge.ps1 -Test

Move it, and press `r`. Send me the output (channels 16-19 are the big sticks,
20 and 27 the big knobs, push bits 0 and 1).

To upload any sketch later: close FL first, so the bridge releases the ports.
