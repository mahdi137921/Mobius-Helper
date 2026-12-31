# Phase 7ai: halve, undo and redo wait per piece (not tested, not compiled)

**Needs a `brain` upload.**

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
uint32_t halveDue[8];
```
```cpp
uint32_t actDue[8];             // halve, undo or redo waiting to be sent
byte actNote[8];
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
// ---------- MIDI in ----------
```
```cpp
// tell Mobius how many pieces the loop has, then send the action 10 ms later
void queueAct(byte i, byte action, byte h) {
  sendNote(6, i * 8 + (h ? min(h + doubled[i], 7) : 0));
  actNote[i] = action;
  actDue[i] = millis() + 10;
}

```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    doubled[i] = halfAt[i] = halves[i][0] = 0;
```
```cpp
    doubled[i] = halfAt[i] = 0;
    memset(halves[i], 0, sizeof(halves[i]));
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      byte h = halves[i][halfAt[i]];
      sendNote(6, i * 8 + (h ? min(h + doubled[i], 7) : 0));  // pieces in the loop now
      halveDue[i] = millis() + 10;
```
```cpp
      queueAct(i, N_HALVE, halves[i][halfAt[i]]);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      tapNote(i * 8 + N_UNDO);
```
```cpp
      queueAct(i, N_UNDO, halves[i][halfAt[i]]);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    tapNote(i * 8 + (hold ? N_DOUBLE : N_REDO));
```
```cpp
    if (hold) tapNote(i * 8 + N_DOUBLE);
    else {  // redoing a halve waits on the halved piece
      byte h = halves[i][halfAt[i]];
      if (halfAt[i] < 16) h = max(h, halves[i][halfAt[i] + 1]);
      queueAct(i, N_REDO, h);
    }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    if (halveDue[i] && (int32_t)(millis() - halveDue[i]) >= 0) {
      halveDue[i] = 0;
      tapNote(i * 8 + N_HALVE);
    }
```
```cpp
    if (actDue[i] && (int32_t)(millis() - actDue[i]) >= 0) {
      actDue[i] = 0;
      tapNote(i * 8 + actNote[i]);
    }
```

[Edit][ReplaceWith][`mobius/scripts/P7Halve.msl`]
```text
    wait loop
    // step just past the loop point, so Divide takes the first piece
    wait msec 5
```
```text
    // wait for the end of the current piece (the board sets how many there are)
    var piece = loopFrames / windowEdgeAmount
    var past = 0
    var t = piece * 64
    if t <= loopFrame { past = t }
    t = past + piece * 32
    if t <= loopFrame { past = t }
    t = past + piece * 16
    if t <= loopFrame { past = t }
    t = past + piece * 8
    if t <= loopFrame { past = t }
    t = past + piece * 4
    if t <= loopFrame { past = t }
    t = past + piece * 2
    if t <= loopFrame { past = t }
    t = past + piece
    if t <= loopFrame { past = t }
    var gap = past + piece
    gap = gap - loopFrame
    var ms = gap / 441
    ms = ms * 10
    ms = ms + 10
    wait msec ms
```

[Edit][ReplaceWith][`mobius/scripts/P7Halve.msl`]
```text
        Divide(copies)
        wait last
        InstantMultiply(copies)
        wait last
```
```text
        var here = loopFrame
        Divide(copies)
        wait last
        InstantMultiply(copies)
        wait last
        Move(here)
```

[Edit][ReplaceWith][`mobius/scripts/P7Undo.msl`]
```text
  wait loop
  wait msec 5
  var before = loopFrames
  var copies = cycleCount
```
```text
  // wait for the end of the current piece (the board sets how many there are)
  var piece = loopFrames / windowEdgeAmount
  var past = 0
  var t = piece * 64
  if t <= loopFrame { past = t }
  t = past + piece * 32
  if t <= loopFrame { past = t }
  t = past + piece * 16
  if t <= loopFrame { past = t }
  t = past + piece * 8
  if t <= loopFrame { past = t }
  t = past + piece * 4
  if t <= loopFrame { past = t }
  t = past + piece * 2
  if t <= loopFrame { past = t }
  t = past + piece
  if t <= loopFrame { past = t }
  var gap = past + piece
  gap = gap - loopFrame
  var ms = gap / 441
  ms = ms * 10
  ms = ms + 10
  wait msec ms
  var before = loopFrames
  var copies = cycleCount
  var here = loopFrame
```

[Edit][AddAt][`mobius/scripts/P7Undo.msl`][Before]
```text
  MidiOut("control" 15 (trackNumber + 70) told)
```
```text
  if told == 100 { Move(here) }
```

[Edit][ReplaceWith][`mobius/scripts/P7Redo.msl`]
```text
  wait loop
  wait msec 5
  var before = loopFrames
```
```text
  // wait for the end of the current piece (the board sets how many there are)
  var piece = loopFrames / windowEdgeAmount
  var past = 0
  var t = piece * 64
  if t <= loopFrame { past = t }
  t = past + piece * 32
  if t <= loopFrame { past = t }
  t = past + piece * 16
  if t <= loopFrame { past = t }
  t = past + piece * 8
  if t <= loopFrame { past = t }
  t = past + piece * 4
  if t <= loopFrame { past = t }
  t = past + piece * 2
  if t <= loopFrame { past = t }
  t = past + piece
  if t <= loopFrame { past = t }
  var gap = past + piece
  gap = gap - loopFrame
  var ms = gap / 441
  ms = ms * 10
  ms = ms + 10
  wait msec ms
  var before = loopFrames
  var here = loopFrame
```

[Edit][ReplaceWith][`mobius/scripts/P7Redo.msl`]
```text
    Redo
    told = 101
```
```text
    Redo
    wait last
    Move(here)
    told = 101
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
- Halve, undo and redo happen at the next **loop start**, not the next beat.
```
```markdown
- Halve, undo and redo happen at the end of the current **piece** (7ai): the whole
  loop when not halved, half of it after one halve, and so on. Timed by our
  scripts, so no `wait loop`. After halve then double, it is the audio's repeat.
```

[Edit][AddAt][`docs/phase7.md`][Before]
```markdown
## Notes for the track bus
```
```markdown
## Rules for the rest of phase 7

- Everything that waits for a grid point uses the same ring blink as undo/halve.
- Action grid with **Bar**: Mobius's Quantize has no bar, so time it in our
  scripts, like the piece wait.
- Fallback if our timing is ever dropped: Mobius only offers loop, cycle (one
  beat = 1/4 bar on synced loops) and subcycle (quarter beat = 1/16 bar). 1/2 bar
  and 1/8 bar waits would be lost; use 1 beat.

```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
1. Test 7ah, then config mode. The crash is parked until section 13.
```
```markdown
1. Test 7ai, then config mode. The crash is parked until section 13.
```

[Move][`patches/phase7ah.md`][`Patches_Backup/phase7ah.md`]

[End]
17 steps ok | New: 0, Delete: 0, Rename: 0, Move: 1, Duplicate: 0, AddAt: 3, ReplaceWith: 13, DeleteFrom: 0 -> 7 files written, 1 deleted

---

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7ai"
python .apply.py patches\phase7ai.md . --dry
python .apply.py patches\phase7ai.md .
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
```

If the compile passes:

```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

# Test

Have a second loop playing, so you can hear if the halved track slips out of time.

1. Record 4 bars (16 beats). Halve: it should happen at the loop end.
2. Halve again: within 2 bars. Again: within 1 bar.
3. Undo each step. Each should happen at the end of the current piece and stay in time.
4. Redo each step, same check.

Test 3 is the one I trust least: it relies on `Move` putting the position back after the undo.

# Your questions

- **1/2, 1/4 and 1/8 bar pieces:** all should work, because our script does the timing. Without it, only 1 beat and a quarter beat are left (see "Rules for the rest of phase 7").
- **Waiting on a bar:** not hard, using the same timed wait. It goes in with Action grid in config mode.
