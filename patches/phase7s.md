# Phase 7s: halve and undo that stay in time, cleanup (not tested in Mobius)

[New][`mobius/scripts/P7Halve.msl`]
```text
#name P7Halve
// At the next loop start: keep the FIRST piece and repeat it to fill the loop.
// The loop length never changes, so the position cannot slip.
// Holds made while waiting add up: 1/4, 1/8 ...
track variable waiting = 0
track variable presses = 0

if mode != "Record" and loopFrames > 0 {
  if waiting == loopFrames {
    presses = presses + 1
  }
  else {
    waiting = loopFrames
    presses = 1
    wait loop
    // step just past the loop point, so Divide takes the first piece
    wait msec 5
    if loopFrames > 0 {
      var cut = 2
      if presses >= 2 { cut = cut * 2 }
      if presses >= 3 { cut = cut * 2 }
      if presses >= 4 { cut = cut * 2 }
      if presses >= 5 { cut = cut * 2 }
      if presses >= 6 { cut = cut * 2 }
      // cycleCount = how many copies an earlier halve left in the loop
      var copies = cycleCount * cut
      var size = loopFrames / copies
      // do not cut below 1000 samples (about 23 ms)
      if size > 1000 {
        Divide(copies)
        wait last
        InstantMultiply(copies)
        wait last
      }
    }
    waiting = 0
  }
}
```

[New][`mobius/scripts/P7Undo.msl`]
```text
#name P7Undo
// Undo at the loop start. One halve is two layers (Divide, InstantMultiply).
track variable waiting = 0

if mode == "Record" {
  Undo
}
else if waiting != loopFrames {
  waiting = loopFrames
  wait loop
  wait msec 5
  var before = loopFrames
  var copies = cycleCount
  Undo
  wait last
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
  waiting = 0
}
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
}
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
Set-Value $default "loopCount" "1" "int"
```
```powershell
Set-Value $default "loopCount" "1" "int"
Set-Value $default "maxRedo" "16" "int"                  # one halve takes two
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `mobius/scripts/` | Record (lengths, tempo), halve, double, undo, redo, reverse |
```
```markdown
| `mobius/scripts/` | Record (lengths, tempo), halve, double, undo, redo, reverse |
| `patches/` | Latest patch for `.apply.py`; older ones are in git history |
| `crash_tracelog.txt` | Mobius log from a crash, kept until the crash is fixed |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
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
```
```markdown
- FL follows the Mobius transport tempo (whole BPM).
- The lag after recording is gone. Recording with `P7Record` works.

### Added, not tested
- Tempo with decimals (7k, 7r).
- FL restarts on the first loop's downbeat (7k).
- Allowed lengths and first-loop tempo in `P7Record` (7k).
- Halve, undo and redo that keep time (7s).

### Known problems
- The Mobius plugin crashes now and then, not only on undo; FL has crashed once.
  Cause unknown. `crash_tracelog.txt` ends shortly after
  `Reference to unresolved symbol me`: `P7Record` reads `me` inside `in all`.
  This is a lead, not a proven cause.
- Halving the tempo master makes Mobius recalculate the tempo from the shorter
  cycle (`Refreshing tempo due to cycle length change`). Check after 7s.

### Next
1. Test 7s.
2. The crash, starting with `me` in `P7Record`.
3. SuperConfig and Patcher.
4. The rest of phase 7 (`docs/phase7.md`).

### Not confirmed
- Big sticks/knobs driving FL effects, muted record, double timing.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- Learned: scripts cannot read `syncTempo` (use `transportTempo`). Don't forward
  MIDI clock from the board back to FL.
```
```markdown
- Learned: scripts cannot read `syncTempo` (use `transportTempo`). Don't forward
  MIDI clock from the board back to FL.
- MSL: don't start a calculation with a number or a bracket (the script fails to load).
- MSL: after `wait cycle`, `loopFrame` can read as the loop's end, not 0.
- `Divide` keeps the piece under the playhead. It and `InstantMultiply` take a
  number, and each makes its own undo layer.
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
## Effect colours (Q10)
```
```markdown
## Halve, undo, redo (7s)

- Halve keeps the **first** piece and repeats it to fill the loop. The loop length
  never changes, so undo comes back in time. This replaces "keep the half you are
  in" in `phase7_summary_v2.md`.
- Halve, undo and redo happen at the next **loop start**, not the next beat.
- Halve holds made while one is waiting add up (1/4, 1/8 ...) and undo as one step.
- Smallest piece: about 1000 samples (23 ms), and at most six holds at once.
- Undo and redo ignore a second press until the first has happened.
- Mobius `Realign` is not used: the length never changes, so nothing needs moving.

## Effect colours (Q10)
```

[Delete][`mobius/SimFeedback.bak`]

[Delete][`mobius/probe2.ps1`]

[Delete][`patches/phase7k.md`]

[Delete][`patches/phase7l.md`]

[Delete][`patches/phase7m.md`]

[Delete][`patches/phase7n.md`]

[Delete][`patches/phase7o.md`]

[Delete][`patches/phase7p.md`]

[Delete][`patches/phase7q.md`]

[Delete][`patches/phase7r.md`]

[End]
18 steps ok | New: 3, Delete: 10, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 5, DeleteFrom: 0 -> 6 files written, 10 deleted

---

# Notes

## What was wrong

| Problem | Cause |
|---|---|
| Halve kept the second half | `P7Halve` waited for the cycle end, where the position reads as the end of the loop, not 0. So it jumped to the second half first. `crash_tracelog.txt` shows the second half kept in 10 of 11 halves. |
| Undo came back off beat | Undo waited for the end of the **short** loop, not the first beat of the original. At 1/16 there are 16 such points, and only one is right. |
| Sometimes off beat at 1/16 even before undo | Most likely the two above. The tempo being recalculated may add to it (see test 6). |

## What I did

- **Halve** no longer leaves a short loop. It keeps the first piece and repeats it over the full length, so the position never slips.
- **Undo** and **redo** handle both layers of a halve, and leave a double or an overdub as one step.
- **Redo steps** raised to 16, because one halve uses two.
- **Cleanup:** deleted the old patches, `probe2.ps1` and `SimFeedback.bak`.
- **Docs:** updated `PROJECT.md` and `docs/phase7.md`.
- I kept `crash_tracelog.txt` (needed for the crash) and FL's `tempo received` line (needed for test 6).

**Tested:** the patch applies cleanly to a copy of the repo. The scripts are **not tested in Mobius**.

**About Realign:** it moves a track to line up with the transport. With a loop that keeps its length, there is nothing to line up, so I don't use it.

## What changes when you play

- Halve, undo and redo now happen at the **next loop start**. The LEDs still flash when you press. On a long loop you will wait.
- Holds made while one is waiting add up. Four holds in the same pass give 1/16, and **one** undo brings the full loop back.
- Holds in different passes stay separate steps, so each needs its own undo.
- Wait for a halve to happen before pressing undo.

## Apply

Commit first, so you can go back. Save this file as `patches\phase7s.md`, close FL, then run:

```powershell
git add -A
git commit -m "before 7s"
python .apply.py patches\phase7s.md . --dry
python .apply.py patches\phase7s.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

No board upload or bridge install is needed.

## Test, one at a time

1. **Scripts load.** Open FL, open the Mobius window, close FL, then run this. It should show `0`.

```powershell
(Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -CaseSensitive -Pattern "^\s*Error:").Count
```

2. **First half.** Record a first loop on track 1, then a 1-bar loop on track 2, with something different in each beat ("one two three four"). Hold Left on track 2. At the next loop start you should hear "one two, one two".
3. **Undo.** Press Left once. At the next loop start you should hear "one two three four", in time with track 1.
4. **1/16.** Hold Left four times quickly, within one pass if you can (use a 4-bar loop). Then undo until the full loop is back. It should be in time with track 1.
5. **Double still works.** Hold Right, wait for it, then press Left once. The loop should return to its old length, with earlier overdubs intact.
6. **Tempo.** Repeat tests 2 and 3 on track 1 (the first loop). Watch the tempo in Mobius and FL. It should not change.
7. **Overdub on a halved loop.** Halve, overdub, undo once: only the overdub goes. Undo again: the full loop returns.
8. **Redo.** After an undo of a halve, press Right: the halved sound returns, with the loop still in time.

## If something goes wrong

| What you see | Check |
|---|---|
| Halve or undo does nothing | Test 1. If the count is above 0, send me the lines. |
| Halve keeps the wrong piece | The `DivideFunction` lines below. `offset 0` is correct. |
| Undo leaves a short loop | Send me the log from that try. |
| Drifts slightly after a long time halved | Send me the `loop frames` lines below. |
| Buttons stop responding on one track | Close and reopen FL, and tell me what you pressed. |
| Tempo changes in test 6 | Send me the `Refreshing tempo` and `Tempo exceeds` lines, and FL's `tempo received` lines (View > Script output). |

Run this after closing FL:

```powershell
Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -Pattern "DivideFunction|loop frames|Refreshing tempo|Tempo exceeds|Function Undo|Function Redo" | Select-Object -Last 40
```

**To go back:**

```powershell
git checkout -- .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

## Can the debug listeners cause the crash?

Unlikely for the debugging ones. The bridge log, the board's health line and FL's `tempo received` print all run **outside** the Mobius plugin.

The one thing that runs constantly **inside** Mobius is `SimFeedback.msl` (10 times a second). It drives the LEDs, so it isn't a debug tool, but it is a fair suspect. The other lead is the `unresolved symbol me` error from `P7Record`, logged shortly before the log ends. Neither is proven.

## Next steps

1. Run the tests and tell me the first one that fails.
2. Then the crash: fix `me` in `P7Record`, and if it still crashes, run for a while with `SimFeedback` turned off to compare.
3. Then SuperConfig and Patcher.










###### Notes of the message:

I'll check how Mobius itself handles undo and halve, so this fix doesn't rest on guesses.

I'll open the project and read the code first, so the fix is based on what's actually there.

I've read your scripts, settings and logs. Now I'm getting Mobius's own source code, to see what halve and undo really do to the timing.

I've got Mobius's documentation now. Next I'm checking what it says about waits, halving, undo and realign.

The old crash log already shows the halve bug: Mobius kept the second half in 10 of its 11 halves. I'm checking one more detail before writing the fix.

Found two root causes for halve and undo. The crash log also shows a script error, so I'm checking that before writing anything.

Writing the patch now.

I made the patch file `phase7s.md` to fix undo and halve. It applies cleanly to a copy of your repo, but **the new scripts aren't tested in Mobius**.

- **Halve kept the second half:** the script jumped to the end of the loop before cutting. Your crash log shows the second half kept in 10 of 11 halves.
- **Undo went off beat:** it didn't wait for the first beat of your original loop. It waited for the end of the short loop, which comes 16 times as often at 1/16.

The fix keeps the loop at full length and repeats the first piece inside it, so the position has nothing to slip from. You don't need realign for this.

**The catch:** halve, undo and redo now happen at the next loop start, so on a long loop you'll wait. To reach 1/16, hold Left four times before the loop comes round, and one undo brings the whole loop back.

On your listener question: the debug ones run outside the plugin, so they're unlikely to crash it. The file's notes cover two better suspects, plus how to apply, test and roll back.

Sources:
- [Mobius reference: Divide and InstantMultiply](https://mobiuslooper.com/olddocs/reference.htm)
- [MSL script documentation](https://github.com/mobius-looper/doc-script)
- [Mobius 3 documentation: Realign](https://github.com/mobius-looper/doc-main)