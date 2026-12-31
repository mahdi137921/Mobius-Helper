# Phase 7aj: halve timing, coarser waits, first-record ring (not tested, not compiled)

**Needs a `brain` upload.**

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  sendNote(6, i * 8 + (h ? min(h + doubled[i], 7) : 0));
```
```cpp
  sendNote(6, i * 8 + min((int)h, 7));  // halve level only: doubles don't count
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
  byte pulse = (now - beatAt) % beatMs < beatMs / 4 ? 255 : 150;
```
```cpp
  bool leader = false;  // a finished loop on tracks 1-6 means there is a tempo
  for (byte t = 0; t < 6; t++) leader |= mode[t] == M_DUB || mode[t] == M_MUTE || mode[t] == M_PLAY;
```

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
    uint32_t len = 4UL * beatMs;
```
```cpp
    if (m == M_REC && !leader) {  // no tempo yet: the whole ring flashes
      if (now % 400 < 200) fill_solid(ring, 4, CRGB(255, 0, 0));
      continue;
    }
```

[Edit][ReplaceWith][`mobius/scripts/P7Halve.msl`]
```text
    var piece = loopFrames / windowEdgeAmount
```
```text
    var parts = 1   // wait grid: one level coarser than the halved piece
    if windowEdgeAmount >= 4 { parts = windowEdgeAmount / 2 }
    var piece = loopFrames / parts
```

[Edit][ReplaceWith][`mobius/scripts/P7Halve.msl`]
```text
        Move(here)
```
```text
        // Divide, InstantMultiply and Move each take one audio block (256)
        var spot = here + 768
        if spot >= loopFrames { spot = spot - loopFrames }
        Move(spot)
```

[Edit][ReplaceWith][`mobius/scripts/P7Undo.msl`]
```text
  var piece = loopFrames / windowEdgeAmount
```
```text
  var parts = 1   // wait grid: one level coarser than the halved piece
  if windowEdgeAmount >= 4 { parts = windowEdgeAmount / 2 }
  var piece = loopFrames / parts
```

[Edit][ReplaceWith][`mobius/scripts/P7Undo.msl`]
```text
  if told == 100 { Move(here) }
```
```text
  if told == 100 {
    var spot = here + 256   // Move lands one audio block late
    if spot >= loopFrames { spot = spot - loopFrames }
    Move(spot)
  }
```

[Edit][ReplaceWith][`mobius/scripts/P7Redo.msl`]
```text
  var piece = loopFrames / windowEdgeAmount
```
```text
  var parts = 1   // wait grid: one level coarser than the halved piece
  if windowEdgeAmount >= 4 { parts = windowEdgeAmount / 2 }
  var piece = loopFrames / parts
```

[Edit][ReplaceWith][`mobius/scripts/P7Redo.msl`]
```text
    Move(here)
```
```text
    var spot = here + 256   // Move lands one audio block late
    if spot >= loopFrames { spot = spot - loopFrames }
    Move(spot)
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
- Halve, undo and redo happen at the end of the current **piece** (7ai): the whole
  loop when not halved, half of it after one halve, and so on. Timed by our
  scripts, so no `wait loop`. After halve then double, it is the audio's repeat.
```
```markdown
- Halve, undo and redo wait on a grid **one level coarser than the halved piece**
  (7aj): not halved or halved once: loop end. Twice: each half. Three times: each
  quarter. Timed by our scripts, so no `wait loop`.
- Doubles don't count towards the halve level (7aj).
- `Move` puts the position back after the edit, plus the audio blocks the edit
  took: 768 samples after halve, 256 after undo/redo. These assume a 256 buffer
  in FL. Another buffer size needs other numbers.
```

[Edit][AddAt][`docs/phase7.md`][Before]
```markdown
## Notes for the track bus
```
```markdown
## Ring while recording (7aj)

- No finished loop on tracks 1-6 (no tempo): the whole ring flashes red.
- With a tempo: one LED per beat, four beats, then round again, however long
  the recording gets. A tempo set on the track bus (later) must count here too.

```

[Edit][AddAt][`PROJECT.md`][Before]
```markdown
### Added in 7u and 7w, not fully tested
```
```markdown
### Confirmed in 7ag and 7ah
- Ring fill, pending blink, stop then overdub, halve speeds up the ring.

```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| To Mobius | 7 | Note (track-1)*8 + n: the loop holds 2^n halved pieces |
```
```markdown
| To Mobius | 7 | Note (track-1)*8 + n: halve level (2^n pieces, doubles not counted) |
```

[Edit][AddAt][`PROJECT.md`][Before]
```markdown
## 12. References
```
```markdown
- `Divide`, `InstantMultiply` and `Move` each run one audio block after the call.
  `Undo` and `Redo` run at once. Correct positions for that.

```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
1. Test 7ai, then config mode. The crash is parked until section 13.
```
```markdown
1. Test 7aj, then config mode. The crash is parked until section 13.
```

[Move][`patches/phase7ai.md`][`Patches_Backup/phase7ai.md`]

[End]
16 steps ok | New: 0, Delete: 0, Rename: 0, Move: 1, Duplicate: 0, AddAt: 5, ReplaceWith: 10, DeleteFrom: 0 -> 7 files written, 1 deleted

---

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7aj"
python .apply.py patches\phase7aj.md . --dry
python .apply.py patches\phase7aj.md .
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
```

If the compile passes:

```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

# What the log showed

- **Too deep a cut.** `Divide by 64` and `Divide by 128`: your doubles were added to the halve level.
- **Late return.** The track came back 768 samples late (17 ms) after each halve, and 256 (6 ms) after each undo.

The late return adds up to about 70 ms in your run, not a whole beat. I believe the deep cuts made up the rest of what you heard, but I can't prove that from the log.

One side effect: right after halve then double, the next halve may sound the same while the ring speeds up.

# Test

Clear all first, so no old offset is left.

1. **Your recipe again**, with the doubled kicks. Halve three times and undo three times. Tracks 2 and 3 should stay together.
2. **Waits.** Halve 1 and 2 happen at the loop end, halve 3 at a half.
3. **Redo.** I didn't measure redo, so listen closely here.
4. **First record.** With nothing recorded, the ring flashes red. With a loop playing, it counts four beats and repeats.

If it still slips, don't patch it further. Send the log, and the next step is a different design: halve, undo and redo only at the loop end.

On the ring: with a tempo, I read your "4 bar" as four beats, one LED each, which is what it already did. If you meant four bars (16 beats), say so.

# How to continue

Start a new chat in this project and paste:

> Read PROJECT.md and docs/phase7.md. Mobius 47, phase 7aj applied. Use arduino-cli through upload.ps1. Never risk a board. Old patches are moved to Patches_Backup. No memory, no tasks, give me only the next patch (.md).
> Test results: 1) ... 2) ... 3) ... 4) ...
> Next: the rest of phase 7: config mode, then SuperConfig, then the track bus. The crash stays parked until before the box is opened.

Attach the latest `tracelog.txt` if halve still slips.
