# Phase 7w: leader subcycle start, overdub quantize, developer report (not tested)

**The crash is not fixed by this patch.** See the summary.

[New][`Developer.Message.md`]
````markdown
# Mobius 3: intermittent hang/crash with MSL scripts (VST in FL Studio)

Hi, I'm building a hardware looper controller on Mobius 3 and hit an intermittent crash.

**Build:** (fill in your Mobius build number)
**Host:** FL Studio on Windows 11, sample rate 44100
**Symptom:** Mobius stops responding. Bridged, `ilbridge.exe` fails reading address 0x88. Unbridged, all of FL Studio crashes.

**Setup**
- 8 tracks. A periodic script (`#meta periodic 1`, set as periodicScriptHigh) loops `in all` and sends 3 MIDI CCs per track.
- Scripts run from MIDI notes; some use `wait last`, `wait loop`, `wait cycle` and `wait msec`.
- One track is used as a one-shot with `RestartOnce`, with Mute and RestartOnce quantize off.

**What I have seen**
- With the periodic script off: no crash in my tests.
- With it on: sometimes crashes, sometimes runs 30 minutes without one.
- With no waiting scripts and the periodic script on: no crash in a short test.

**Log lines near the hang**
```
ERROR: Loop: Ignoring transfer of active event during switch!
EventManager: Add event Mute(MuteOn) 27904
EventManager: Add event JumpPlay( ) 27392
Loop: Switching to loop 1
Remove event JumpPlay( ) 15616
ERROR: Freeing event still on a list!
...
ERROR: MslSession: Missing operand
```

"Freeing event still on a list" appears where `RestartOnce` is pressed again while the one-shot is still playing. I don't know whether that or "Missing operand" causes the crash.

I can send the full trace log, my scripts and my session file. Thank you!
````

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
[switch]$NoFeedback,
      [switch]$PlainRecord)
```
```powershell
[switch]$NoFeedback)
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
if ($PlainRecord) {   # crash test: no script that waits
  for ($t = 0; $t -lt 8; $t++) {
    Set-Binding ($t * 8) "Record" ($t + 1)
    Set-Binding ($t * 8 + 4) "Undo" ($t + 1)
    Set-Binding ($t * 8 + 5) "Redo" ($t + 1)
    Set-Binding ($t * 8 + 6) "Divide" ($t + 1)
    Set-Binding ($t * 8 + 7) "InstantMultiply" ($t + 1)
  }
}
$system.Save($systemPath)
```
```powershell
$system.Save($systemPath)
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Value $set "recordAlign" "pad" "enum" 0
```
```powershell
  Set-Value $set "quantize" "loop" "enum" 3                # Overdub waits for the loop (default)
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
$settings["P7Slip1"] = 'recordStart = "immediate"'
```
```powershell
$settings["P7Slip1"] = 'recordStart = "leaderSubcycle"'
$q = 0   # what overdub waits for
foreach ($v in "off", "subcycle", "cycle", "loop") { $settings["P7Q$q"] = "quantize = `"$v`""; $q++ }
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Binding ($t * 16 + 12) "P7Slip1" ($t + 1) 3
```
```powershell
  for ($q = 0; $q -lt 4; $q++) { Set-Binding ($t * 4 + $q) "P7Q$q" ($t + 1) 4 }
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Value $options "Overdub.quantize" "session"
```
```powershell
# these already run at the right moment, so the overdub setting must not delay them
Set-Value $options "Divide.quantize" "off"
Set-Value $options "InstantMultiply.quantize" "off"
Set-Value $options "Reverse.quantize" "off"
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Binding 58 "P7Mute" 8
```
```powershell
# Mute also ends an overdub at once on tracks 1-6
foreach ($t in 0..5) { Set-Binding ($t * 8 + 2) "P7Mute" ($t + 1) }
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
event.midiChan in (0, 2):
```
```python
event.midiChan in (0, 2, 3):
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
byte cfgParam;
```
```cpp
byte dubQ = 3;            // overdub waits for: 0 nothing, 1 subcycle, 2 cycle, 3 loop
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
// ---------- MIDI in ----------
```
```cpp
void sendDubQ(byte i) {  // channel 4: overdub quantize of one track
  midiOut++;
  byte n = i * 4 + dubQ;
  MidiUSB.sendMIDI({0x09, 0x93, n, 127});
  MidiUSB.sendMIDI({0x08, 0x83, n, 0});
}

```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
freeStart = EEPROM.read(12) == 1;
```
```cpp
  if (EEPROM.read(13) < 4) dubQ = EEPROM.read(13);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    sendSetting(i * 16 + 11 + freeStart);
```
```cpp
    bool loops = false;  // with no loop there is no leader to follow
    for (byte t = 0; t < 6; t++) loops |= mode[t] != M_EMPTY;
    sendSetting(i * 16 + 11 + (freeStart && loops));
    if (i != ONE_SHOT) sendDubQ(i);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
void bigAction(byte side, byte d, bool hold) {  // 0 mic, 1 track
  if (hold && d != D_PUSH) return;
```
```cpp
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
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      // stop overdub before muting (on track 8, P7Mute does it, without waiting)
      if (mode[i] == M_DUB && i != HUM) tapNote(i * 8 + N_DUB);
```
```cpp
      // P7Mute ends an overdub at once, then mutes
```

[Edit][AddAt][`PROJECT.md`][After]
```markdown
| `patches/` | Latest patch
```
```markdown
| `Developer.Message.md` | Crash report to send to the Mobius developer |
```

[Edit][AddAt][`PROJECT.md`][After]
```markdown
0-10 preset length, 11/12 Free Start off/on |
```
```markdown
| To Mobius | 4 | Note (track-1)*4 + overdub quantize: off, subcycle, cycle, loop |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
### Added in 7u, not tested
```
```markdown
### Added in 7u and 7w, not fully tested
- Free Start on: a follower starts on a leader subcycle.
- Overdub quantize for tracks 1-6 and 8: hold track big stick Left/Right. Default loop.
```

[Edit][DeleteFrom][`PROJECT.md`][First[Find[`- Crash (`]]-[Last[Find[`7u should fix it`]]]]

[Edit][AddAt][`PROJECT.md`][Before]
```markdown
- FL gets its tempo from the first loop only.
```
```markdown
- Intermittent crash, **not fixed**. Not seen with `-NoFeedback`. With normal
  settings it sometimes runs 30 minutes. Log shows `Freeing event still on a list`
  (one-shot retrigger) and `MslSession: Missing operand`; cause not proven.
- No features are to be removed to work around it.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
1. Test 7u, the crash first.
```
```markdown
1. Try to reproduce the crash with one-shot retriggers, send `Developer.Message.md`, test 7w.
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
- **Free Start** (all tracks): a follower starts recording at once and is padded
  back to the beat (`recordStart = immediate`, `recordAlign = pad`). It moves to
  the track bus later.
```
```markdown
- **Free Start** (all tracks): a follower may start off the beat, but only as far
  as the leader's subcycles (`recordStart = leaderSubcycle`, 7w). It moves to
  the track bus later.
```

[Edit][AddAt][`docs/phase7.md`][Before]
```markdown
## Effect colours (Q10)
```
```markdown
## Overdub quantize (7w)

- Hold the track big stick Left/Right: Off, Subcycle, Cycle, Loop. Flash: white,
  purple, cyan, green. Default Loop. Off means overdub starts and stops at once.
- One setting for all tracks except the one-shot. Saved on the board.
- Mute ends an overdub at once.

```

[Delete][`patches/phase7u.md`]
[Delete][`patches/phase7v.md`]

[End]
25 steps ok | New: 1, Delete: 2, Rename: 0, Move: 0, Duplicate: 0, AddAt: 11, ReplaceWith: 10, DeleteFrom: 1 -> 6 files written, 2 deleted

---

# Summary

**Crash: not fixed.** I have no change that I can show would fix it without taking something away. The fault appears to be inside Mobius, so a real fix most likely has to come from its developer. The report is in `Developer.Message.md`.

**A new lead.** Your log shows `Freeing event still on a list!` where the one-shot was pressed again while still playing. That is a Mobius internal error. I have not proven it causes the crash. Test 1 checks it.

**Your settings ideas.** Turning bridging off only let the crash take all of FL down, so keep it bridged. I left the MIDI to FL alone, since removing it would cost features.

**Added**
- With Free Start on, loops now start on the leader's subcycles. Free Start stays off by default.
- Overdub quantize on the track big stick, default Loop.
- Mute on tracks 1-6 now uses `P7Mute`, so a quantized overdub does not carry on under the mute.

**My reading of your request.** "On/off should be immediate" I took to mean: with the setting Off, overdub starts and stops at once. If you meant something else, tell me.

**Cleanup.** Removed the `-PlainRecord` test switch and the 7u and 7v patches.

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7w"
python .apply.py patches\phase7w.md . --dry
python .apply.py patches\phase7w.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

Then upload `looper_brain` from Arduino IDE (**Tools > Board**: Arduino Leonardo). If you copy the FL script into FL's folder by hand, copy it again.

If `--dry` says FAILED, nothing was written. Send me that line.

# How to test, one at a time

1. **Crash lead.** Record a loop of a few seconds on track 7. Press Up again and again while it is still playing, for 2 minutes. If it crashes, send the developer that exact recipe.
2. **Overdub default.** With a loop playing on track 2, press Up mid-loop. Overdub should start at the next loop start.
3. **Overdub Off.** Hold the track big stick Left or Right until it flashes white. Overdub should start and stop at once.
4. **Subcycle and Cycle.** Purple and cyan. Check that each waits for that point.
5. **Mute while overdubbing.** On Loop, press Down during an overdub. Sound and overdub should both stop at once.
6. **Halve and double.** Set Loop, then halve and double. They should behave as before.
7. **Subcycle start.** Turn Free Start on in config mode. With track 1 playing, start track 2 just off a beat. It should begin at the next subcycle and stay in time.

Tests 6 and 7 are the ones I trust least.

# What to do next

1. Add your Mobius build number to `Developer.Message.md` and send it with `tracelog.txt`.
2. If test 1 crashes it, tell me. We can then look for a way to handle the retrigger that keeps it working.
3. If it passes everything, commit and we continue with the rest of config mode.
