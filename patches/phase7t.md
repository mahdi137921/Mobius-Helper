# Phase 7t: crash mitigation, halved LEDs, redo, one-shot, overdub quantize (not tested in Mobius)

[New][`mobius/SimFeedback.msl`]
```text
#name SimFeedback
#meta periodic 2

// every 0.2 s, report each track on MIDI channel 16 (15 counting from 0)
// CC 1-8 = state, CC 11-18 = loop position, CC 19/20 = tempo
// CC 31-38 = how far halved: 0 full, 1 half, 2 quarter, 3 smaller
// state: 0 empty, 1 record, 2 overdub, 3 mute, 4 play, 5 waiting
static variable orig1 = 0
static variable orig2 = 0
static variable orig3 = 0
static variable orig4 = 0
static variable orig5 = 0
static variable orig6 = 0
static variable orig7 = 0
static variable orig8 = 0
var f = 0
in all {
  var code = 4
  if mode == "Reset" { code = 0 }
  else if mode == "Record" { code = 1 }
  else if mode == "Overdub" { code = 2 }
  else if mode == "Mute" { code = 3 }
  else if mode == "Synchronize" or mode == "Threshold" { code = 5 }

  // an empty track that was muted in advance is still empty
  if loopFrames == 0 and mode == "Mute" { code = 0 }

  // orig = this loop's length while it was still in one piece
  var orig = 0
  if trackNumber == 1 {
    if mode == "Reset" { orig1 = 0 }
    else if cycleCount == 1 and mode != "Record" { orig1 = loopFrames }
    orig = orig1
  }
  if trackNumber == 2 {
    if mode == "Reset" { orig2 = 0 }
    else if cycleCount == 1 and mode != "Record" { orig2 = loopFrames }
    orig = orig2
  }
  if trackNumber == 3 {
    if mode == "Reset" { orig3 = 0 }
    else if cycleCount == 1 and mode != "Record" { orig3 = loopFrames }
    orig = orig3
  }
  if trackNumber == 4 {
    if mode == "Reset" { orig4 = 0 }
    else if cycleCount == 1 and mode != "Record" { orig4 = loopFrames }
    orig = orig4
  }
  if trackNumber == 5 {
    if mode == "Reset" { orig5 = 0 }
    else if cycleCount == 1 and mode != "Record" { orig5 = loopFrames }
    orig = orig5
  }
  if trackNumber == 6 {
    if mode == "Reset" { orig6 = 0 }
    else if cycleCount == 1 and mode != "Record" { orig6 = loopFrames }
    orig = orig6
  }
  if trackNumber == 7 {
    if mode == "Reset" { orig7 = 0 }
    else if cycleCount == 1 and mode != "Record" { orig7 = loopFrames }
    orig = orig7
  }
  if trackNumber == 8 {
    if mode == "Reset" { orig8 = 0 }
    else if cycleCount == 1 and mode != "Record" { orig8 = loopFrames }
    orig = orig8
  }

  var halved = 0
  if orig > 0 and loopFrames > 0 and mode != "Record" {
    // length of the repeating piece, not counting doubles
    var shown = loopFrames / orig
    shown = shown * cycleFrames
    var x = shown * 3
    x = x / 2
    if x < orig { halved = 1 }
    x = shown * 3
    if x < orig { halved = 2 }
    x = shown * 6
    if x < orig { halved = 3 }
  }

  var pos = 0
  if loopFrames > 0 {
    if halved > 0 { pos = ScaleRange(cycleFrame cycleFrames 127) }
    else { pos = ScaleRange(loopFrame loopFrames 127) }
  }

  MidiOut("control" 15 trackNumber code)
  MidiOut("control" 15 (trackNumber + 10) pos)
  MidiOut("control" 15 (trackNumber + 30) halved)

  // shortest finished loop on tracks 1-6 (7 and 8 have their own timing)
  if trackNumber < 7 and loopFrames > 0 and mode != "Record" {
    if f == 0 or loopFrames < f { f = loopFrames }
  }
}

// Scripts seem to get only a whole transportTempo, so work out the
// exact one from the loop: count its half beats, then divide.
// Sample rate 44100. tenths = tempo * 10.
var tenths = transportTempo * 10
if f > 0 {
  // long loops: halve down to 16 beats or less
  var size = f * transportTempo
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
    var exact = n * 13230000
    exact = exact / f
    var above = exact - tenths
    var below = tenths - exact
    // only accept a result close to what Mobius reports
    if above <= 15 and below <= 15 { tenths = exact }
  }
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
```

[New][`mobius/scripts/P7Record.msl`]
```text
#name P7Record
// Record for the sticks, the UI button and the R key.
// Allowed lengths: 1/8, 1/4, 1/2, 1, 2 ... 64 bars. Sample rate 44100.
if trackNumber == 8 {
  recordUnit = "none"
  Record
}
else if trackNumber == 7 {
  // one-shot: record freely, then stay quiet until it is played
  var ending = mode == "Record"
  recordUnit = "none"
  Record
  if ending {
    wait last
    if mode != "Mute" { Mute }
  }
}
else {
  // is there a loop on another of tracks 1-6? (no local variable is read inside "in all")
  var mine = 0
  if loopFrames > 0 { mine = 1 }
  var total = 0
  in all { if trackNumber < 7 and loopFrames > 0 { total = total + 1 } }
  if total == mine {
    // first loop: free length, sets the tempo, then restarts FL on its downbeat
    var stopping = mode == "Record"
    recordUnit = "none"
    Record
    if stopping {
      wait last
      TransportMaster(trackNumber)
      wait loop
      MidiOut("control" 15 21 127)
    }
  }
  else if mode != "Record" {
    recordUnit = "beat"
    Record
  }
  else {
    var minute = 2646000
    var beat = minute / transportTempo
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
      var half = beat / 2
      var remain = len - half
      remain = remain - loopFrame
      var ms = remain * 1000
      ms = ms / 44100
      if ms > 0 { wait msec ms }
      if mode == "Record" { Record }
    }
  }
}
```

[New][`mobius/scripts/P7Mute.msl`]
```text
#name P7Mute
// Track 8 only: stop overdubbing at once, then mute or unmute.
OverdubOff
Mute
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
param([string]$Mobius = (Join-Path $env:LOCALAPPDATA "Circular Labs\Mobius"))
```
```powershell
# -NoFeedback turns SimFeedback off, to test whether it causes the crash
param([string]$Mobius = (Join-Path $env:LOCALAPPDATA "Circular Labs\Mobius"),
      [switch]$NoFeedback)
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
Set-Value $free "leaderAcceptance" "never" "enum" 4
```
```powershell
Set-Value $free "leaderAcceptance" "never" "enum" 4
Set-Value $free "quantize" "loop" "enum" 3               # Overdub waits for its own loop start

$shot = $session.SelectSingleNode("/Session/Track[7]/ValueSet")   # one-shot
Set-Value $shot "recordUnit" "none" "enum" 0
Set-Value $shot "masterRequest" "false" "bool"
Set-Value $shot "masterAcceptance" "never" "enum" 4
Set-Value $shot "leaderAcceptance" "never" "enum" 4
Set-Value $shot "quantize" "off" "enum" 0

$feedback = if ($NoFeedback) { "" } else { "SimFeedback" }
Set-Value $default "periodicScriptHigh" $feedback
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
Set-Value $options "RestartOnce.quantize" "off"
```
```powershell
Set-Value $options "RestartOnce.quantize" "off"
Set-Value $options "Overdub.quantize" "session"          # use the track's Quantize
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
Set-Binding 64 "TransportStop"
```
```powershell
Set-Binding 49 "RestartOnce" 7    # one-shot: Up on a recorded loop plays it once
Set-Binding 58 "P7Mute" 8
Set-Binding 64 "TransportStop"
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
           "scripts\P7Reverse.msl"
```
```powershell
           "scripts\P7Reverse.msl", "scripts\P7Mute.msl"
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
byte mode[8], pos[8];
```
```cpp
byte mode[8], pos[8];
byte halved[8];    // 0 full, 1 half, 2 quarter, 3 smaller
byte redoLeft[8];  // undos that can still be redone; a new action clears it
const byte ONE_SHOT = 6, HUM = 7;  // tracks 7 and 8, counted from 0
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
```
```cpp
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
      else if (n >= 31 && n <= 38) halved[n - 31] = v;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  tapNote(i * 8 + N_RESET);
  startMuted[i] = false;
```
```cpp
  tapNote(i * 8 + N_RESET);
  startMuted[i] = false;
  redoLeft[i] = 0;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  tapNote(i * 8 + (record ? N_REC : N_DUB));
```
```cpp
  // on the one-shot track, N_DUB plays the loop once and changes nothing
  if (record || i != ONE_SHOT) redoLeft[i] = 0;
  tapNote(i * 8 + (record ? N_REC : N_DUB));
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    if (hold) clearTrack(i);
    else {
```
```cpp
    if (hold) clearTrack(i);
    else if (i != ONE_SHOT || mode[i] != M_MUTE) {  // one-shot Down only stops
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      if (mode[i] == M_DUB) tapNote(i * 8 + N_DUB);  // stop overdub before muting
```
```cpp
      // stop overdub before muting (on track 8, P7Mute does it, without waiting)
      if (mode[i] == M_DUB && i != HUM) tapNote(i * 8 + N_DUB);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    tapNote(i * 8 + (hold ? N_HALVE : N_UNDO));
    if (hold) flash(i, CRGB::Black, F_HALVE);
```
```cpp
    tapNote(i * 8 + (hold ? N_HALVE : N_UNDO));
    if (hold) redoLeft[i] = 0;
    else if (redoLeft[i] < 16) redoLeft[i]++;
    if (hold) flash(i, CRGB::Black, F_HALVE);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  } else if (d == D_RIGHT && !empty) {
```
```cpp
  } else if (d == D_RIGHT && !empty && (hold || redoLeft[i])) {
    if (hold) redoLeft[i] = 0;
    else redoLeft[i]--;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    byte step = (m == M_REC ? (now - recStart[i]) % len * 8 / len : pos[i] / 16) + 1;
```
```cpp
    // halved loops use fewer LEDs: 2 = half, 1 = quarter, 1 blinking = smaller
    byte h = m == M_REC ? 0 : halved[i];
    byte used = h == 0 ? 4 : h == 1 ? 2 : 1;
    if (h > 2 && now % 300 < 150) continue;
    byte step = (m == M_REC ? (now - recStart[i]) % len * 8 / len : pos[i] * 2 * used / 128) + 1;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    for (byte j = 0; j < 4; j++) {
      byte level = step
```
```cpp
    for (byte j = 0; j < used; j++) {
      byte level = step
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- Halve, undo and redo that keep time (7s).
```
```markdown
- Halve, undo and redo that keep time (7s).
- LEDs show how far a loop is halved; redo is cleared by a new action (7t).
- Track 7 one-shot; track 8 overdub waits for its own loop start (7t).
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- The Mobius plugin crashes now and then, not only on undo; FL has crashed once.
  Cause unknown. `crash_tracelog.txt` ends shortly after
  `Reference to unresolved symbol me`: `P7Record` reads `me` inside `in all`.
  This is a lead, not a proven cause.
```
```markdown
- Crash (FL error in `ilbridge.exe`, read of 0x88). Both saved logs show Mobius's
  script engine breaking first: `Lingering child result in pooled stack`, then
  `unresolved symbol` for a variable that exists (`me`, then `tenths` in
  `SimFeedback`). Likely a Mobius bug; not proven. 7t lightens the load; test with
  `apply_settings.ps1 -NoFeedback`.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
1. Test 7s.
2. The crash, starting with `me` in `P7Record`.
```
```markdown
1. Test 7t.
2. The crash: `-NoFeedback` test, then Mobius build 47 or later.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
CC 19/20 (bpm-60)*100 high/low, 21 first loop downbeat
```
```markdown
CC 19/20 (bpm-60)*100 high/low, 21 first loop downbeat, 31-38 halved (0-3)
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
## Effect colours (Q10)
```
```markdown
## One-shot, overdub quantize, redo (7t)

- Track 7 is one-shot for now (config mode comes later). Free length, never leads.
  Up: record, stop (goes quiet), then play once from the start. Down: stop.
- Track 8 overdub waits for its own loop start. This is Mobius's own track
  `Quantize = loop` with `Overdub.quantize = session`; no separate parameter yet.
- Halved LEDs: 2 LEDs = half, 1 = quarter, 1 blinking = 1/8 or smaller.
- Redo works only straight after undo. Overdub, record, halve, double and clear
  end it. The board tracks this, so actions from the Mobius window are not seen.

## Effect colours (Q10)
```

[Delete][`patches/phase7s.md`]

[End]
24 steps ok | New: 3, Delete: 1, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 20, DeleteFrom: 0 -> 7 files written, 1 deleted

---

# Notes

## The crash

**What the logs show.** Mobius's script engine breaks first: `Lingering child result in pooled stack`, `Missing operand`, then `unresolved symbol` for a variable that plainly exists. Your new log names `tenths`, which is in `SimFeedback`. The previous one named `me`, in `P7Record`. Then Mobius crashes.

`ilbridge.exe` is the process FL was running Mobius in. Its error means something read through an empty pointer, the same way each time.

**My best explanation:** a bug in Mobius's script engine, triggered by scripts running on top of each other. It isn't proven, and **I can't promise this patch stops the crash**.

**What I changed:**
- `SimFeedback` runs half as often (every 0.2 s).
- `P7Record` no longer uses `me`.
- One-shot and overdub quantize use Mobius's own functions and settings, with one two-line script for track 8's mute.

The halved LEDs do add work to `SimFeedback`. If crashes get **more** frequent, that is useful to know.

## Your questions

- **Why so many redos?** I set 16, because one halve takes two redo steps. Mobius also keeps them after you do something new. Now the board only sends redo straight after an undo.
- **Overdub Quantize:** Mobius already has this. Track 8 gets `Quantize = loop`, and Overdub follows it. It should apply to stopping the overdub too, so each hum layer is whole passes.

## Apply

This needs 7s already applied. Close FL, save this file as `patches\phase7t.md`, then:

```powershell
git add -A
git commit -m "before 7t"
python .apply.py patches\phase7t.md . --dry
python .apply.py patches\phase7t.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

Then **upload `looper_brain`** from the Arduino IDE (board: Arduino Leonardo). This is needed for the LEDs, redo and one-shot.

## Test, one at a time

1. **Scripts load.** Open FL and the Mobius window, close FL. This should show `0`:

```powershell
(Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -CaseSensitive -Pattern "^\s*Error:").Count
```

2. **Halved LEDs.** Record a 1-bar loop on track 2. Halve: the ring uses 2 LEDs. Halve again: 1 LED. Again: 1 blinking. Undo each step and watch it return.
3. **Halve then double.** The ring should go back to 4 LEDs.
4. **Redo.** Undo, then Right: it comes back. Undo, overdub, then Right: nothing happens.
5. **One-shot (track 7).** Up, make a sound, Up: it goes quiet and the ring turns blue. Up: it plays once from the start. Down while it plays: it stops.
6. **Track 8.** Record a hum. Press Up in the middle of the loop: overdub should start at the next loop start. Press Up again mid-loop: it should stop at the loop end.
7. **Track 8, mute while overdubbing.** Press Down: it mutes, and nothing more is recorded.
8. **Crash.** Record and clear loops on several tracks for 15 minutes.

## If it still crashes

Turn `SimFeedback` off and repeat test 8 (FL closed):

```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1 -NoFeedback
```

The LEDs will treat every track as empty and FL won't follow the tempo, so just press Up twice per track to record. Run the same command without `-NoFeedback` to turn it back on.

| Result with it off | Meaning |
|---|---|
| No more crashes | `SimFeedback` is involved. I'd rebuild the feedback to do much less. |
| Still crashes | The cause is elsewhere. Send me the new log. |

Also tell me your Mobius build number. Build 47 lists fixes for periodic scripts, though none for a crash.

## If something else goes wrong

| What you see | What to send |
|---|---|
| LEDs stay dark or empty | Test 1's error lines |
| Halved LEDs are wrong, or halve cuts too much | How long the loop was, and what you pressed |
| Overdub on track 8 starts at once | Tell me; the script can do the waiting instead |
| One-shot stays silent on Up | The log from that try |

**To go back** (FL closed): run `git checkout -- .`, then copy the files from the newest `backup_...` folder in `%LOCALAPPDATA%\Circular Labs\Mobius` back over the originals (`session.xml` goes in `sessions\Default`). Upload the sketch again.

## Limits

- Redo doesn't notice actions made in the Mobius window.
- A second Left pressed while an undo is still waiting can leave one extra redo.
- A one-shot track that is waiting shows blue, like a muted loop.

## Next steps

1. Tell me the crash result and the first test that fails.
2. Then SuperConfig, so one-shot and quantize are set from the box.



### notes:

The log is the missing piece. It shows the script engine breaking just before the crash, and the previous crash log ends the same way. I'm checking whether that's a known Mobius bug.

I have what I need: a crash lead, and a way to do your four changes with very little new script code, which matters because the scripts are where it breaks. Writing the patch now.

I made `phase7t.md` with your four changes and an attempt at the crash. **It isn't tested in Mobius, and I can't promise the crash is gone.**

**The crash:** your log shows Mobius's script engine breaking just before it dies, losing track of variables that plainly exist. Your earlier log shows the same. My best explanation is a bug inside Mobius, and the `ilbridge.exe` error is the result. The patch makes the script that drives your LEDs run half as often. If it still crashes, run `apply_settings.ps1 -NoFeedback` to turn that script off and see whether the crashes stop.

**Your four changes:**
- **Track 8:** overdub now follows Mobius's own Quantize, set to Loop on that track, so I didn't need a new parameter.
- **Halved LEDs:** 2 LEDs means half, 1 means quarter, and 1 blinking means an eighth or smaller.
- **Redo:** it now works only straight after an undo. There were so many because I raised the limit for halve, which takes two steps.
- **Track 7:** it's now one-shot. Up records, then Up plays it once, and Down stops it.

Apply it on top of the last patch, and this time you also need to upload `looper_brain` to the board. The steps and tests are at the end of the file.

Which Mobius build are you on? [Build 47](https://mobiuslooper.com/forum/public/d/469-build-47) lists fixes for scripts like your LED one, though none that mentions a crash. 