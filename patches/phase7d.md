# Phase 7d: remove clock forwarding, stop Mobius sending clocks (not tested)

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    // pass Mobius clock, start, continue and stop on to FL
    // (FL must NOT send master sync to this board, or the clock loops)
    if (p.byte1 == 0xF8 || (p.byte1 >= 0xFA && p.byte1 <= 0xFC)) {
      MidiUSB.sendMIDI({0x0F, p.byte1, 0, 0});
      MidiUSB.flush();
    }
    if (p.byte1 == 0xFA) ticks = 0;
```
```cpp
    if (p.byte1 == 0xFA) ticks = 0;
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
Set-Value $default "transportMidi" "true" "bool"
```
```powershell
Set-Value $default "transportMidi" "false" "bool"
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
Set-Value $default "transportClocks" "true" "bool"
```
```powershell
Set-Value $default "transportClocks" "false" "bool"
```

[End]
3 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 3, DeleteFrom: 0 -> 2 files written, 0 deleted
I'll work out what broke, starting from the clock forwarding I added.

Sorry, that broke your setup. The clock forwarding I added was untested and is my main suspect, so `phase7d.md` takes it out and stops Mobius sending clocks.

My best guess is that the MIDI connection is being flooded or blocked. The board then stalls when you move a knob, the bridge drops it, and it reconnects. I haven't confirmed that.

## 1. Roll back
1. Close FL Studio.
2. Save the file as `patches\phase7d.md`, then run these in the project folder:

```powershell
python .apply.py patches\phase7d.md . --dry
python .apply.py patches\phase7d.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

3. Upload `firmware\looper_brain\looper_brain.ino` (board: Arduino Leonardo). If the upload fails, unplug the board's USB, plug it back in and try again.
4. **Restart the PC**, to clear a stuck MIDI connection.

## 2. Restore FL
Start FL **without Mobius** and press **F10**:

1. Set **External clock sync** back to none.
2. In the **Output** list, click **Arduino Leonardo** and turn **Send master sync on**, as you had it before.
3. In the **Input** list, check that Arduino Leonardo is enabled with type **Looper Controller**.

## 3. Check, one at a time
1. Without Mobius, move a slider and a knob. **Check:** the LEDs stay on without reconnecting.
2. Add Mobius. **Check:** CPU is normal and the LEDs don't lag.
3. Record a loop. **Check:** the ring follows it.

If check 1 still fails, stop there and tell me. The forwarding code would then not be the whole cause.

## What your log shows
- **Clocks:** Mobius's clock thread reported `pulseWait overflow`, followed by hundreds of late refreshes. That fits the lag.
- **Tempo:** the new first-loop method didn't work either. Both recordings still waited for a bar at 90 BPM when you stopped them.
- **`recordSyncThreshold` errors:** you can ignore these. They come from a name in Mobius's own `static.xml`.

Once all three checks pass, I suggest dropping the clock stream and using **option B**, our fallback. Mobius would report only the tempo, and the FL script would set FL's tempo to match. That sends a message only when the tempo changes. I'll also need to fix the first-loop tempo, as a separate step with its own check.