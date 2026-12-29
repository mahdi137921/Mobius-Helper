# Phase 7e: tempo range, 1/4 bar recording, FL follows the tempo (not tested)

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
  Set-Value $set "recordUnit" "bar" "enum" 2
```
```powershell
  Set-Value $set "recordUnit" "beat" "enum" 1              # 1 beat = 1/4 bar
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
Set-Value $default "transportClocks" "false" "bool"
```
```powershell
Set-Value $default "transportClocks" "false" "bool"
Set-Value $default "transportMinTempo" "80" "int"        # one octave, so the guess
Set-Value $default "transportMaxTempo" "160" "int"       # cannot be half or double
```

[Edit][ReplaceWith][`mobius/SimFeedback.msl`]
```text
  MidiOut("control" 15 (trackNumber + 10) pos)
```
```text
  MidiOut("control" 15 (trackNumber + 10) pos)

  // tempo for FL, sent once per run, offset by 60 to fit in 0-127
  if trackNumber == 1 and syncTempo >= 60 and syncTempo <= 187 {
    MidiOut("control" 15 19 (syncTempo - 60))
  }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
byte ticks;
```
```cpp
byte ticks;
byte sentTempo = 255;  // last tempo passed to FL
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
```
```cpp
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
      else if (n == 19 && v != sentTempo) { sentTempo = v; sendCC(80, v); }
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    n = event.data1
    if n in (20, 21):
```
```python
    n = event.data1
    if n == 80:  # Mobius tempo minus 60
        event.handled = True
        general.processRECEvent(midi.REC_Tempo, (event.data2 + 60) * 1000,
                                midi.REC_Control | midi.REC_UpdateControl)
    elif n in (20, 21):
```

[End]
6 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 6, DeleteFrom: 0 -> 4 files written, 0 deleted

I'll check your other log, then look up how Mobius times a recording and how an FL script can set the tempo.

Your logs show both problems, and `phase7e.md` addresses them. **It isn't tested.**

- **Tempo 30–40:** you were right about 140. Your first loop lasted 1.72 s, which is one bar at 139 BPM. Mobius took the whole loop as **one beat**, about 35 BPM.
- **Hi-hat wouldn't work:** tracks could only end on a full bar. With that wrong tempo, a "bar" was four times your first loop.
- **FL tempo:** setting it by hand does nothing to your loops, because Mobius now leads. The patch sends Mobius's tempo to FL, only when it changes.

The patch limits the tempo guess to 80–160 and lets loops end on any beat (1/4 bar). The catch is that a real 70 BPM loop will read as 140.

## 1. Apply (FL closed)
Save the file as `patches\phase7e.md`, then run these in the project folder:

```powershell
python .apply.py patches\phase7e.md . --dry
python .apply.py patches\phase7e.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

The last one copies the new FL script. Then upload `firmware\looper_brain\looper_brain.ino` (board: Arduino Leonardo).

## 2. Check, one at a time
1. Clear all, then record one bar of kick and snare at about 140 on track 1. **Check:** Mobius shows about 140.
2. **Check:** FL's tempo shows the same, rounded to a whole number.
3. On track 2, record one hi-hat and push Up again within that beat. **Check:** it ends after 1/4 of track 1 and repeats four times.
4. Hold Left on track 2. **Check:** it becomes 1/8. Hold Left again for 1/16.
5. Record a 4 bar loop at 90, after clearing all. **Check:** both show about 90.

For check 4, the halve waits for the end of the current loop, so give it a moment.

## Still missing from your length list
- **1/8 and 1/16:** for now you get them by halving, not by recording them directly.
- **Odd lengths:** you can still end up with 3 beats or 3 bars. Forcing 1, 2, 4, 8 and so on needs a Mobius script that waits for the next allowed length. That's the next step, once these checks pass.

If check 2 fails but check 1 passes, tell me what tempo FL shows. The risky part is whether Mobius's script can read and send the tempo.