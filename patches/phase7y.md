# Phase 7y: SimFeedback without variables (experiment, not tested)

[New][`mobius/SimFeedback.msl`]
```text
#name SimFeedback
#meta periodic 1

// every 0.1 s, report each track on MIDI channel 16 (15 counting from 0)
// CC 1-8 = state, CC 11-18 = loop position, CC 31-38 = cycle count
// state: 0 empty, 1 record, 2 overdub, 3 mute, 4 play, 5 waiting
// NO VARIABLES here: the trace showed Mobius losing "pos" just before a hang.
in all {
  if mode == "Reset" { MidiOut("control" 15 trackNumber 0) }
  else if mode == "Record" { MidiOut("control" 15 trackNumber 1) }
  else if mode == "Overdub" { MidiOut("control" 15 trackNumber 2) }
  else if mode == "Mute" {
    // an empty track that was muted in advance is still empty
    if loopFrames == 0 { MidiOut("control" 15 trackNumber 0) }
    else { MidiOut("control" 15 trackNumber 3) }
  }
  else if mode == "Synchronize" or mode == "Threshold" { MidiOut("control" 15 trackNumber 5) }
  else { MidiOut("control" 15 trackNumber 4) }

  if loopFrames > 0 { MidiOut("control" 15 (trackNumber + 10) ScaleRange(loopFrame loopFrames 127)) }
  else { MidiOut("control" 15 (trackNumber + 10) 0) }

  MidiOut("control" 15 (trackNumber + 30) cycleCount)
}
```

[End]
1 step ok | New: 1, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 0, DeleteFrom: 0 -> 1 file written, 0 deleted

---

# Summary

`SimFeedback` now sends the same LED data without using any variables. No features are removed. This avoids the thing that visibly broke in your trace, but the fault is inside Mobius, so it **may still hang**.

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7y"
python .apply.py patches\phase7y.md . --dry
python .apply.py patches\phase7y.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

# How to test

1. **LEDs.** Record, mute, overdub and clear. The lights should behave as before. If they stay dark, send me the trace.
2. **Your crash recipe, 5 times.** Clear all, then record tracks 1, 2 and 3.
3. **Normal use** for 30 minutes.

# What to do next

| Result | Do this |
|---|---|
| No hang | Keep it. |
| Hangs | Send the lines before `late on a refresh`. |
| You need to play before it's fixed | Run `apply_settings.ps1 -NoFeedback`. It has not crashed in your tests, but the LEDs stop following Mobius. |
