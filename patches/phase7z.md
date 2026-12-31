# Phase 7z: option A, reports on request (not tested)

`SimFeedback` is removed. The board asks Mobius for one track's state when it needs it, and moves the LEDs itself in between.

[New][`mobius/scripts/P7Report.msl`]
```text
#name P7Report
// LED data for one track, asked for by the board (channel 3, note (track-1)*16+13)
// CC 1-8 state, 51-58 and 61-68 length in 20 ms steps, 31-38 cycles, 11-18 position
if mode == "Reset" { MidiOut("control" 15 trackNumber 0) }
else if mode == "Record" { MidiOut("control" 15 trackNumber 1) }
else if mode == "Overdub" { MidiOut("control" 15 trackNumber 2) }
else if mode == "Mute" {
  if loopFrames == 0 { MidiOut("control" 15 trackNumber 0) }
  else { MidiOut("control" 15 trackNumber 3) }
}
else if mode == "Synchronize" or mode == "Threshold" { MidiOut("control" 15 trackNumber 5) }
else { MidiOut("control" 15 trackNumber 4) }

var u = loopFrames / 882
var hi = 0
if u >= 8192 { u = u - 8192 hi = hi + 64 }
if u >= 4096 { u = u - 4096 hi = hi + 32 }
if u >= 2048 { u = u - 2048 hi = hi + 16 }
if u >= 1024 { u = u - 1024 hi = hi + 8 }
if u >= 512 { u = u - 512 hi = hi + 4 }
if u >= 256 { u = u - 256 hi = hi + 2 }
if u >= 128 { u = u - 128 hi = hi + 1 }
MidiOut("control" 15 (trackNumber + 50) hi)
MidiOut("control" 15 (trackNumber + 60) u)
MidiOut("control" 15 (trackNumber + 30) cycleCount)

// position goes last: the board plans its next question when it arrives
if loopFrames > 0 { MidiOut("control" 15 (trackNumber + 10) ScaleRange(loopFrame loopFrames 127)) }
else { MidiOut("control" 15 (trackNumber + 10) 0) }
```

[Delete][`mobius/SimFeedback.msl`]

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
"SimFeedback.msl", "scripts\P7Record.msl"
```
```powershell
"scripts\P7Report.msl", "scripts\P7Record.msl"
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
$files = $registry.SelectSingleNode("/ScriptRegistry/Machine/Files")
```
```powershell
# SimFeedback is gone: take it out of the live Mobius folder
$gone = $files.SelectSingleNode("File[@name='SimFeedback']")
if ($gone) {
  if (Test-Path $gone.GetAttribute("path")) { Remove-Item $gone.GetAttribute("path") }
  [void]$files.RemoveChild($gone)
}
foreach ($path in $sessionPath, $systemPath) {   # and any periodic slot it was put in
  $x = Read-Xml $path
  foreach ($v in @($x.SelectNodes("//Value[starts-with(@name,'periodicScript')]"))) {
    [void]$v.ParentNode.RemoveChild($v)
  }
  $x.Save($path)
}
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Binding ($t * 16 + 12) "P7Slip1" ($t + 1) 3
```
```powershell
  Set-Binding ($t * 16 + 13) "P7Report" ($t + 1) 3
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
// Track states, as sent by mobius/SimFeedback.msl
```
```cpp
// Track states, as sent by mobius/scripts/P7Report.msl
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
byte cfgParam;
```
```cpp
// reports: when to ask next, and where each loop was at the last answer
uint32_t askAt[8], posAt[8], loopMs[8], roundAt;
byte posRep[8], lenHi, roundTrack;
bool askMore[8];
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
offAt[n] = (uint16_t)(millis() + 50) | 1;
```
```cpp
  if (n < 64) {  // a track was changed: ask about it shortly
    askAt[n / 8] = (millis() + 120) | 1;
    askMore[n / 8] = true;
  }
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
// ---------- MIDI in ----------
```
```cpp
// ---------- reports ----------
void planReport(byte i) {
  uint32_t wait = 0;
  byte m = mode[i];
  if (askMore[i]) { askMore[i] = false; wait = 600; }
  else if (m == M_REC || m == M_DUB || m == M_WAIT) wait = 400;
  else if (m != M_EMPTY && loopMs[i]) {  // shortly after the next loop start
    wait = loopMs[i] - (uint32_t)posRep[i] * loopMs[i] / 128 + 300;
    if (wait < 500) wait += loopMs[i];
  }
  askAt[i] = wait ? (millis() + wait) | 1 : 0;
}

void updateReports() {
  uint32_t now = millis();
  for (byte i = 0; i < 8; i++) {
    if (askAt[i] && (int32_t)(now - askAt[i]) >= 0) {
      askAt[i] = 0;
      sendSetting(i * 16 + 13);
    }
    // move the position between answers
    if (mode[i] >= M_DUB && mode[i] <= M_PLAY && loopMs[i])
      pos[i] = (posRep[i] + (now - posAt[i]) % loopMs[i] * 128 / loopMs[i]) % 128;
  }
  if (now - roundAt >= 2000) {  // slow round, catches clicks in the Mobius window
    roundAt = now;
    sendSetting(roundTrack * 16 + 13);
    roundTrack = (roundTrack + 1) % 8;
  }
}

```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
```
```cpp
      else if (n >= 11 && n <= 18) {
        byte i = n - 11;
        pos[i] = posRep[i] = v;
        posAt[i] = now;
        planReport(i);
      }
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
      else if (n >= 31 && n <= 38) cycles[n - 31] = v;
```
```cpp
      else if (n >= 51 && n <= 58) lenHi = v;
      else if (n >= 61 && n <= 68) loopMs[n - 61] = (lenHi * 128UL + v) * 20;
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
releaseNotes();
```
```cpp
  updateReports();
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `mobius/SimFeedback.msl` | Reports state, position, cycle count every 0.1 s. Keep it tiny |
```
```markdown
| `mobius/scripts/P7Report.msl` | One track's LED data, when the board asks. No repeating script |
```

[Edit][AddAt][`PROJECT.md`][After]
```markdown
| From FL | - | MIDI clock |
```
```markdown
| To Mobius | 3 | Note (track-1)*16+13: report this track (7z) |
| From Mobius | 16 | CC 51-58 / 61-68 loop length high/low, in 20 ms steps (7z) |
```

[End]
14 steps ok | New: 1, Delete: 1, Rename: 0, Move: 0, Duplicate: 0, AddAt: 8, ReplaceWith: 4, DeleteFrom: 0 -> 4 files written, 1 deleted

---

# Summary

**This may not stop the crash.** Your last trace lost the variable `lead`, which belongs to `P7Record`, not to `SimFeedback`. So the damage reaches other scripts too.

**What changes**
- `SimFeedback` is gone, including any periodic slot you put it in.
- `P7Report` runs after a press, about every 0.4 s while recording or overdubbing, once per loop while playing, and one track every 2 s. That is far less than before, but it can still run while another script waits.
- Your controls and Mobius timing rules are unchanged.

**What you lose**
- A click in the Mobius window can take up to 16 s to show on an empty track, or one loop on a playing one.
- LED changes can be a little late.

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7z"
python .apply.py patches\phase7z.md . --dry
python .apply.py patches\phase7z.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

Then upload `looper_brain` from Arduino IDE (**Tools > Board**: Arduino Leonardo). Don't use `-NoFeedback` any more.

If `--dry` says FAILED, nothing was written. Send me that line.

# How to test

1. **LEDs.** Record track 2. It should turn red, then green, and the position should move in time.
2. **Changes.** Overdub, mute, halve, double, undo and clear. Each ring should follow.
3. **Preset stop.** Set 1 bar and record. The ring should turn green about when the sound loops.
4. **Crash.** Clear all, record tracks 1, 2 and 3, 5 times. Then play for 30 minutes.

# What to do next

| Result | Do this |
|---|---|
| No hang | Commit, and we continue with config mode. |
| Hangs | Send the lines before `late on a refresh`. The fault then doesn't need a repeating script, and we should talk about an older Mobius build. |
| LEDs wrong | Tell me which action and what you saw. |
