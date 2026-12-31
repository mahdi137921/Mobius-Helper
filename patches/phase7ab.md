# Phase 7ab: run on build 45 (not tested)

Build 45 has no `recordUnit`, `recordStart` or `TransportMaster`. It uses `syncSource`, `syncUnit`, `trackSyncUnit` and `SyncMasterTransport`.

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
  if loose == 1 { recordUnit = "none" }
  else { recordUnit = "beat" }
```
```text
  if loose == 1 { syncSource = "none" }
  else { syncSource = "transport" }
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
    recordUnit = "none"
    Record
    // one-shot
```
```text
    syncSource = "none"
    Record
    // one-shot
```

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
    recordUnit = "none"
    Record
    wait last
    TransportMaster(trackNumber)
```
```text
    syncSource = "none"
    Record
    wait last
    SyncMasterTransport(trackNumber)
    SyncMasterTrack(trackNumber)
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
$settings["P7Slip0"] = 'recordStart = "recordUnit"'
$settings["P7Slip1"] = 'recordStart = "leaderSubcycle"'
```
```powershell
$settings["P7Slip0"] = 'trackSyncUnit = "loop"'       # Free Start off
$settings["P7Slip1"] = 'trackSyncUnit = "subcycle"'   # Free Start on
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
Set-Value $set "recordAlign" "pad" "enum" 0
```
```powershell
  Set-Value $set "syncSource" "transport" "enum" 1     # build 45: follow the Mobius transport
  Set-Value $set "syncUnit" "beat" "enum" 0            # on beats
  Set-Value $set "trackSyncUnit" "loop" "enum" 2
  Set-Value $set "switchQuantize" "off" "enum" 0       # 45 has no "beat" here
```

[Edit][AddAt][`PROJECT.md`][Before]
```markdown
- FL gets its tempo from the first loop only.
```
```markdown
- Trying Mobius build 45 (7ab): old sync settings, no padded recording.
```

[End]
6 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 2, ReplaceWith: 4, DeleteFrom: 0 -> 3 files written, 0 deleted

---

# Summary

`P7Record` and the Free Start scripts now use build 45's names, and the invalid `switchQuantize` value is fixed.

**One thing is not the same.** Free Start on 45 follows the first loop's subcycles for both start and stop, without padding. With a long first loop those are wider than a beat, and preset lengths may come out wrong. With Free Start off, loops should follow the beat as before.

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7ab"
python .apply.py patches\phase7ab.md . --dry
python .apply.py patches\phase7ab.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

No sketch upload is needed.

# How to test, one at a time

1. **Scripts load.** Open FL and Mobius. `tracelog.txt` should have no `Unresolved symbol` lines.
2. **First loop.** FL should take its tempo and restart with it.
3. **Second loop.** It should start and end on beats.
4. **Preset 1 bar.** It should stop by itself at 1 bar.
5. **Tracks 7 and 8.** They should record freely.
6. **Free Start on.** Try it last.
7. **Your crash recipe**, 5 times.

# What to do next

| Result | Do this |
|---|---|
| `Unresolved` or `invalid` lines | Send them. |
| Wrong timing | Tell me the test number and what you heard. |
| All good | Play for 30 minutes to see if it freezes. |
