# Phase 7ag: ring fill, pending blink, stop-then-overdub (not tested, not compiled)

**Needs a `brain` upload.** The crash is parked until before the box is opened.

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
byte doubled[8];
```
```cpp
byte halves[8][17], halfAt[8];  // halve history: halves[i][halfAt[i]] = halved now
uint32_t halveDue[8];
uint32_t pendAt[8];             // action Mobius has not done yet (0 = none)
CRGB pendColor[8];              // the ring blinks with this meanwhile
bool pendMode[8];               // true: a state change ends the wait
bool stopAsked[8];              // record stop pressed, length still rounding up
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
// ---------- MIDI in ----------
```
```cpp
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

```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  mode[i] = v;
  if (v == M_EMPTY) doubled[i] = 0;
```
```cpp
  if (v != mode[i] && pendMode[i]) pendAt[i] = 0;
  if (v != M_REC) stopAsked[i] = false;
  mode[i] = v;
  if (v == M_EMPTY) {
    doubled[i] = halfAt[i] = halves[i][0] = 0;
    pendAt[i] = 0;
  }
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
      else if (n == 19) tempoHi = v;
```
```cpp
      else if (n >= 71 && n <= 78) actionDone(n - 71, v);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    recDue[i] = millis() + 10;
  } else tapNote(i * 8 + (record ? N_REC : N_DUB));
```
```cpp
    sendNote(5, i * 2);  // forget "overdub after the stop"
    recDue[i] = millis() + 10;
  } else if (mode[i] == M_REC && i < ONE_SHOT) {
    if (!stopAsked[i]) {  // stop: the length rounds up
      stopAsked[i] = true;
      pend(i, CRGB(0, 255, 70), true);
      tapNote(i * 8 + N_REC);
    } else {              // pressed again meanwhile: overdub after the stop
      sendNote(5, i * 2 + 1);
      pend(i, CRGB(255, 190, 0), true);
    }
  } else {
    if (!record && i != ONE_SHOT && (mode[i] == M_PLAY || mode[i] == M_DUB)) {
      if (pendAt[i] && pendMode[i]) pendAt[i] = 0;  // second press cancels
      else pend(i, mode[i] == M_PLAY ? CRGB(255, 190, 0) : CRGB(0, 255, 70), true);
    }
    tapNote(i * 8 + (record ? N_REC : N_DUB));
  }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    tapNote(i * 8 + (hold ? N_HALVE : N_UNDO));
    if (hold) redoLeft[i] = 0;
    else if (redoLeft[i] < 16) redoLeft[i]++;
    if (hold) flash(i, CRGB::Black, F_HALVE);
    else flash(i, CRGB(130, 0, 255), F_TWICE);
  } else if (d == D_RIGHT && !empty && (hold || redoLeft[i])) {
    if (hold) redoLeft[i] = 0;
    else redoLeft[i]--;
    tapNote(i * 8 + (hold ? N_DOUBLE : N_REDO));
    if (hold) flash(i, CRGB::Black, F_DOUBLE);
    else flash(i, CRGB(0, 200, 255), F_TWICE);
  }
```
```cpp
    if (hold) {
      redoLeft[i] = 0;
      byte h = halves[i][halfAt[i]];
      sendNote(6, i * 8 + (h ? min(h + doubled[i], 7) : 0));  // pieces in the loop now
      halveDue[i] = millis() + 10;
      flash(i, CRGB::Black, F_HALVE);
    } else {
      tapNote(i * 8 + N_UNDO);
      if (redoLeft[i] < 16) redoLeft[i]++;
      flash(i, CRGB(130, 0, 255), F_TWICE);
    }
    if (mode[i] != M_REC) pend(i, hold ? CRGB(255, 255, 255) : CRGB(130, 0, 255), false);
  } else if (d == D_RIGHT && !empty && (hold || redoLeft[i])) {
    if (hold) redoLeft[i] = 0;
    else redoLeft[i]--;
    tapNote(i * 8 + (hold ? N_DOUBLE : N_REDO));
    if (hold) flash(i, CRGB::Black, F_DOUBLE);
    else flash(i, CRGB(0, 200, 255), F_TWICE);
    if (mode[i] != M_REC) pend(i, hold ? CRGB(255, 255, 255) : CRGB(0, 200, 255), false);
  }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    byte pieces = 0;
    for (byte c = cycles[i]; c > 1; c >>= 1) pieces++;
    byte h = (m == M_REC || pieces <= doubled[i]) ? 0 : pieces - doubled[i];
    byte used = h == 0 ? 4 : h == 1 ? 2 : 1;
    if (h > 2 && now % 300 < 150) continue;
    byte at = h ? (uint16_t)pos[i] * cycles[i] % 128 : pos[i];  // place in one piece
```
```cpp
    // cycleCount can't tell this: a synced loop has one cycle per beat
    byte h = m == M_REC ? 0 : halves[i][halfAt[i]];
    byte used = h == 0 ? 4 : h == 1 ? 2 : 1;
    if (h > 2 && now % 300 < 150) continue;
    byte at = h ? (uint16_t)pos[i] * (1 << min(h + doubled[i], 7)) % 128 : pos[i];
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
              : m == M_MUTE ? CRGB(0, 40, 255) : CRGB(0, 255, 70);
```
```cpp
    if (pendAt[i] && now - pendAt[i] > 180000UL) pendAt[i] = 0;
    if (pendAt[i] && now % 160 < 80) base = pendColor[i];
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      tapNote(i * 8 + N_REC);
    }
  }
  releaseNotes();
```
```cpp
      tapNote(i * 8 + N_REC);
    }
    if (halveDue[i] && (int32_t)(millis() - halveDue[i]) >= 0) {
      halveDue[i] = 0;
      tapNote(i * 8 + N_HALVE);
    }
  }
  releaseNotes();
```

[Edit][ReplaceWith][`mobius/scripts/P7Halve.msl`]
```text
      // cycleCount = how many copies an earlier halve left in the loop
      var copies = cycleCount * cut
```
```text
      // the board sets windowEdgeAmount: pieces that earlier halves left
      var copies = windowEdgeAmount * cut
```

[Edit][ReplaceWith][`mobius/scripts/P7Halve.msl`]
```text
      if size > 1000 {
        Divide(copies)
        wait last
        InstantMultiply(copies)
        wait last
      }
```
```text
      var told = 0
      if size > 1000 {
        Divide(copies)
        wait last
        InstantMultiply(copies)
        wait last
        told = presses
        if told > 6 { told = 6 }
      }
      MidiOut("control" 15 (trackNumber + 70) told)
```

[Edit][ReplaceWith][`mobius/scripts/P7Undo.msl`]
```text
  // the loop got shorter: that was the top layer of a halve or a double
  if copies > 1 and loopFrames < before {
    Undo
    wait last
    // a halve is now back to full length. Anything else was a double.
    if loopFrames != before {
      Redo
      wait last
      if loopFrames == before { Undo }
    }
  }
  // shorter than before: a double was undone
  if copies > 1 and loopFrames > 0 and loopFrames < before {
    MidiOut("control" 15 (trackNumber + 40) 0)
  }
```
```text
  var told = 0
  // the loop got shorter: that was the top layer of a halve or a double
  if copies > 1 and loopFrames < before {
    Undo
    wait last
    // a halve is now back to full length. Anything else was a double.
    if loopFrames == before { told = 100 }
    else {
      Redo
      wait last
      if loopFrames == before { Undo }
    }
  }
  // shorter than before: a double was undone
  if copies > 1 and loopFrames > 0 and loopFrames < before {
    MidiOut("control" 15 (trackNumber + 40) 0)
  }
  MidiOut("control" 15 (trackNumber + 70) told)
```

[Edit][ReplaceWith][`mobius/scripts/P7Redo.msl`]
```text
  if loopFrames < before { Redo }
  else if loopFrames > before { MidiOut("control" 15 (trackNumber + 40) 1) }
```
```text
  var told = 0
  if loopFrames < before {
    Redo
    told = 101
  }
  else if loopFrames > before { MidiOut("control" 15 (trackNumber + 40) 1) }
  MidiOut("control" 15 (trackNumber + 70) told)
```

[Edit][AddAt][`mobius/scripts/P7Double.msl`][After]
```text
if loopFrames > before { MidiOut("control" 15 (trackNumber + 40) 1) }
```
```text
MidiOut("control" 15 (trackNumber + 70) 0)
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
      if mode == "Record" { Record }
```
```text
      if mode == "Record" {
        Record
        wait last
        // Up was pressed again while the length was rounding up
        if windowSlideAmount == 2 { OverdubOn }
      }
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
$q = 0   # what overdub waits for
```
```powershell
$settings["P7Then0"] = "windowSlideAmount = 1"   # after a stop: play
$settings["P7Then1"] = "windowSlideAmount = 2"   # after a stop: overdub
for ($n = 0; $n -le 7; $n++) { $settings["P7Cut$n"] = "windowEdgeAmount = $([int][Math]::Pow(2, $n))" }
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
for ($q = 0; $q -lt 4; $q++) { Set-Binding ($t * 4 + $q) "P7Q$q" ($t + 1) 4 }
```
```powershell
  Set-Binding ($t * 2) "P7Then0" ($t + 1) 6
  Set-Binding ($t * 2 + 1) "P7Then1" ($t + 1) 6
  for ($n = 0; $n -le 7; $n++) { Set-Binding ($t * 8 + $n) "P7Cut$n" ($t + 1) 7 }
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
event.midiChan in (0, 2, 3):
```
```python
event.midiChan in (0, 2, 3, 5, 6):
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
1. Crash tests (`docs/phase7.md`, "Crash work"). Then test the 7w features.
```
```markdown
1. Test 7ag, then the 7w features. The crash is parked until section 13.
```

[Edit][AddAt][`PROJECT.md`][Before]
```markdown
1. Commit, and check that everything works with the bridge first.
```
```markdown
0. Fix the Mobius freeze first (`docs/phase7.md`, "Crash work").
```

[Edit][AddAt][`PROJECT.md`][After]
```markdown
| To Mobius | 4 | Note (track-1)*4 + overdub quantize: off, subcycle, cycle, loop |
```
```markdown
| To Mobius | 6 | Note (track-1)*2 + after a record stop: play, overdub |
| To Mobius | 7 | Note (track-1)*8 + n: the loop holds 2^n halved pieces |
| From Mobius | 16 | CC 71-78 script done: 0, 1-6 halved, 100 halve undone, 101 redone |
```

[Edit][AddAt][`PROJECT.md`][Before]
```markdown
## 12. References
```
```markdown
- A synced loop has one cycle per beat. Don't use `cycleCount` to detect halving.

```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
**Not fixed.** Mobius stops responding ("late on a refresh request"). Decided:
stay on build 47, and no features are removed without asking.
```
```markdown
**Not fixed, parked until just before the box is opened.** Mobius stops
responding ("late on a refresh request"). Decided: stay on build 47, and no
features are removed without asking.
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
| `-NoWaitForLoopFeature` (7ae) | No result reported yet |
```
```markdown
| `-NoWaitForLoopFeature` (7ae) | No result reported yet |
| `-NoSettingScripts` (7af) | Still froze |
| `-PlainRecord` (7af) | Unusable: no control of the tempo |
```

[Edit][AddAt][`docs/phase7.md`][Before]
```markdown
## Crash work (7v to 7af, 31 Dec 2026)
```
```markdown
## Ring and Up behaviour (7ag)

- A ring fills once per loop. Only halving makes it use fewer LEDs.
- While an action waits, the lit part blinks between the state colour and the
  action colour: overdub yellow, stop/play green, undo purple, redo cyan,
  halve and double white.
- Up again while a record stop is rounding up: overdub after the stop.
- Ring ease is not built yet (SuperConfig).

```

[Move][`patches/phase7af.md`][`Patches_Backup/phase7af.md`]

[End]
26 steps ok | New: 0, Delete: 0, Rename: 0, Move: 1, Duplicate: 0, AddAt: 11, ReplaceWith: 14, DeleteFrom: 0 -> 11 files written, 1 deleted

---

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7ag"
python .apply.py patches\phase7ag.md . --dry
python .apply.py patches\phase7ag.md .
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
```

If the compile fails, **stop** and send me the error. Nothing has touched a board. If it passes:

```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

Run `apply_settings.ps1` with **no switches**. Your last log shows `-PlainRecord` was still on.

**Upload risk:** this adds simple state and MIDI messages, and leaves USB setup alone. It is still an untested sketch on the board you can't reset, so I can't promise it is safe.

# Test, one at a time

1. **Fill.** Record 4 beats, then 1, 2 and 16. Each ring should fill all four LEDs once per loop. (In your log, what you called bars were beats: 88200 samples is one bar at 120 BPM.)
2. **Blink.** Undo, redo and overdub on a playing loop. The lit part should blink until it happens.
3. **Stop then overdub.** On track 2, stop a recording early and press Up again while it blinks. It should go straight to yellow.
4. **Halve.** Halve a 4-beat loop, halve again, then undo. The ring should go to 2 LEDs, then 1, then back to 2.
5. **7w features.** Overdub quantize (hold the track big stick Left/Right) and Free Start.

Tests 3 and 4 are the ones I trust least.

# Next

After these pass: the rest of config mode, then SuperConfig, then the track bus, one at a time. Keep your test 1 trace as `crash_tracelog.txt` for later. I didn't use it here.

New chat: "Read PROJECT.md and docs/phase7.md. 7ag applied. Results of tests 1-5: ... Next is config mode."
