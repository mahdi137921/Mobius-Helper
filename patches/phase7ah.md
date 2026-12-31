# Phase 7ah: stop-then-overdub, one blink, halve speeds up the ring (not tested, not compiled)

**Needs a `brain` upload.**

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][After]
```cpp
bool stopAsked[8];
```
```cpp
bool thenDub[8];                // after the record stop: overdub instead of play
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      stopAsked[i] = true;
```
```cpp
      stopAsked[i] = true;
      thenDub[i] = false;  // later: the track bus picks this default
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      sendNote(5, i * 2 + 1);
      pend(i, CRGB(255, 190, 0), true);
```
```cpp
      thenDub[i] = !thenDub[i];  // every further press swaps overdub and play
      sendNote(5, i * 2 + thenDub[i]);
      pend(i, thenDub[i] ? CRGB(255, 190, 0) : CRGB(0, 255, 70), true);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  if (v != M_REC) stopAsked[i] = false;
```
```cpp
  if (v != M_REC) stopAsked[i] = false;
  if (v == M_DUB && thenDub[i]) {  // P7Record turned quantize off: restore it
    thenDub[i] = false;
    sendDubQ(i);
  }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      halveDue[i] = millis() + 10;
      flash(i, CRGB::Black, F_HALVE);
```
```cpp
      halveDue[i] = millis() + 10;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      if (redoLeft[i] < 16) redoLeft[i]++;
      flash(i, CRGB(130, 0, 255), F_TWICE);
```
```cpp
      if (redoLeft[i] < 16) redoLeft[i]++;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    tapNote(i * 8 + (hold ? N_DOUBLE : N_REDO));
    if (hold) flash(i, CRGB::Black, F_DOUBLE);
    else flash(i, CRGB(0, 200, 255), F_TWICE);
```
```cpp
    tapNote(i * 8 + (hold ? N_DOUBLE : N_REDO));
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    // halved loops use fewer LEDs: 2 = half, 1 = quarter, 1 blinking = smaller
    // cycleCount can't tell this: a synced loop has one cycle per beat
    byte h = m == M_REC ? 0 : halves[i][halfAt[i]];
    byte used = h == 0 ? 4 : h == 1 ? 2 : 1;
    if (h > 2 && now % 300 < 150) continue;
    byte at = h ? (uint16_t)pos[i] * (1 << min(h + doubled[i], 7)) % 128 : pos[i];
```
```cpp
    // cycleCount can't tell the halve level: a synced loop has one cycle per beat
    byte h = m == M_REC ? 0 : halves[i][halfAt[i]];
    byte used = 4;  // always the whole ring; each halve makes it fill twice as fast
    byte at = (uint16_t)pos[i] * (1 << h) % 128;
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
        if windowSlideAmount == 2 { OverdubOn }
```
```text
        if windowSlideAmount == 2 {
          // without this, overdub waits one whole loop. The board restores it
          quantize = "off"
          OverdubOn
        }
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
- A ring fills once per loop. Only halving makes it use fewer LEDs.
- While an action waits, the lit part blinks between the state colour and the
  action colour: overdub yellow, stop/play green, undo purple, redo cyan,
  halve and double white.
- Up again while a record stop is rounding up: overdub after the stop.
- Ring ease is not built yet (SuperConfig).
```
```markdown
- A ring always uses all four LEDs. Halving makes it fill twice as fast,
  doubling twice as slow (7ah).
- While an action waits, the lit part blinks between the state colour and the
  action colour: overdub yellow, stop/play green, undo purple, redo cyan,
  halve and double white. There is no extra flash on the press.
- Up again while a record stop is rounding up swaps the target: overdub, play,
  overdub ...
- Ring ease is not built yet (SuperConfig).

## Notes for the track bus

- **After record** setting: Record > Play > Overdub (today) or
  Record > Overdub > Play. It picks where the stop goes; pressing Up again
  before it happens swaps to the other one.
- **FX on/off quantize** setting: FX on/off can wait for a grid point.
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
- Halved LEDs: 2 LEDs = half, 1 = quarter, 1 blinking = 1/8 or smaller.
```
```markdown
- Halved loops on the ring: see "Ring and Up behaviour".
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
1. Test 7ag, then the 7w features. The crash is parked until section 13.
```
```markdown
1. Test 7ah, then config mode. The crash is parked until section 13.
```

[Move][`patches/phase7ag.md`][`Patches_Backup/phase7ag.md`]

[End]
13 steps ok | New: 0, Delete: 0, Rename: 0, Move: 1, Duplicate: 0, AddAt: 1, ReplaceWith: 11, DeleteFrom: 0 -> 5 files written, 1 deleted

---

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7ah"
python .apply.py patches\phase7ah.md . --dry
python .apply.py patches\phase7ah.md .
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
```

If the compile passes:

```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

# Test

1. **Stop then overdub.** On track 2, record, press Up to stop, then Up again while it blinks. It should turn yellow right at the stop.
2. **Swap back.** Same, but press Up a third time. It should end in play (green).
3. **Halve.** The ring should use all four LEDs and fill twice as fast. Double should make it fill slower.
4. **Blink.** Undo, redo, halve and double should show only the blinking position.

## Overdub quantize (your question 5)

This is on the **track big stick**, not a track stick. Hold it Left or Right. The colour says when overdub starts and stops:

| Flash | Waits for, on tracks recorded after the first |
|---|---|
| White | Nothing |
| Purple | The next quarter of a beat |
| Cyan | The next beat |
| Green (default) | The next loop start |

To test: play a 16-beat loop on track 2, pick a colour, press Up in the middle, and watch when the ring turns yellow. White and green are the easiest to tell apart.

**Free Start:** hold Push on a track stick (config mode), push Up or Down until the rings turn orange, push Right to turn it on, then hold Push to leave. With a loop playing on track 1, start a new track just off the beat. It should start within a quarter beat.

# Next

Config mode. New chat: "Read PROJECT.md and docs/phase7.md. 7ah applied. Test results: ... Next is config mode."
