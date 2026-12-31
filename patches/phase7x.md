# Phase 7x: no `wait loop` after the first loop (not tested)

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
    TransportMaster(trackNumber)
    wait loop
```
```text
    TransportMaster(trackNumber)
    // wait until just after the next loop start, timed instead of "wait loop",
    // which is where Mobius hung in both traces
    var gap = loopFrames - loopFrame
    var gapms = gap / 441
    gapms = gapms * 10
    gapms = gapms + 10
    wait msec gapms
```

[Edit][AddAt][`PROJECT.md`][Before]
```markdown
- FL gets its tempo from the first loop only.
```
```markdown
- 29 Dec, two traces: Mobius hung right as `P7Record` resumed from `wait loop`
  after the first loop. 7x times that wait with `wait msec` instead. Not proven.
```

[New][`Developer.Message.md`]
````markdown
# Mobius 3: hang when an MSL script resumes from `wait loop` (VST in FL Studio)

Hi, I'm building a hardware looper controller on Mobius 3 and hit an intermittent hang.

**Build:** (fill in your Mobius build number)
**Host:** FL Studio on Windows 11, sample rate 44100

**Sequence**
1. A script ends the first recording (`Record`, `wait last`).
2. It calls `TransportMaster(trackNumber)`, then `wait loop`.
3. When the wait finishes, Mobius sometimes hangs. It worked 5 times, then hung on the 6th.

**Last lines of the trace**
```
Transport: Starting unitPlayHead 0 unitLength 20736
LogicalTrack::mslWait loop
EventManager: Add event Script( ) 0
TrackManager: MslWait scheduled at frame 0
E: Script 0
Supervisor: Mobius is late on a refresh request   (repeats forever)
```

A periodic script (`#meta periodic 1`, every 0.1 s) is also running. I have not seen the hang with it off.

In one trace I also got these errors, although `pos` is declared in that periodic script:
```
ERROR: MslSession: Reference to unresolved symbol pos
ERROR: MslSession: Missing operand
```

I can send the full traces, scripts and session file. Thank you!
````

[End]
3 steps ok | New: 1, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 1, ReplaceWith: 1, DeleteFrom: 0 -> 3 files written, 0 deleted

---

# Summary

**What the traces show.** Both stop at the same place: the first loop closes, `P7Record` waits for the loop start, resumes, and Mobius stops responding. In the second trace that worked 5 times before failing.

**I was wrong about the one-shot** being the lead.

**The change.** The same moment is now reached with a timed wait. Every feature stays, and the timing stays in Mobius. FL may restart up to about 10 ms after the loop start.

**Not proven.** The fault could be in the lines that run after the wait, and not in the wait itself. Test 1 tells us.

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7x"
python .apply.py patches\phase7x.md . --dry
python .apply.py patches\phase7x.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

No sketch upload is needed.

# How to test

1. **First loop, 20 times.** Record track 1, wait until it has played through once, clear it, repeat. Use different lengths.
2. **Tempo.** FL should still take the tempo and start on the loop's downbeat.
3. **Normal use** for 30 minutes.

# What to do next

| Result | Do this |
|---|---|
| Hangs after `E: Script 0` again | Send the trace. The wait is then less likely the cause, and I'd move the tempo lines into their own script. |
| Hangs somewhere else | Send the trace. |
| No hang | Keep using it, and send the developer message anyway. |
