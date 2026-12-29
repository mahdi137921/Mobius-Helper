# Phase 7j: read the tempo from transportTempo (not tested)

[Edit][ReplaceWith][`mobius/SimFeedback.msl`]
```text
  if trackNumber == 1 and syncTempo >= 60 and syncTempo <= 187 {
    MidiOut("control" 15 19 (syncTempo - 60))
  }
```
```text
  if trackNumber == 1 and transportTempo >= 60 and transportTempo <= 187 {
    MidiOut("control" 15 19 (transportTempo - 60))
  }
```

[End]
1 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 1, DeleteFrom: 0 -> 1 files written, 0 deleted

The trace log shows the cause: Mobius can't read the variable my script uses for tempo. `Unhandled query on variable syncTempo` means it never gets a value, so nothing is sent, which is why your log says `tempoFromMobius=0`. I'll switch it to `transportTempo`.

With FL closed, apply `phase7j.md` and copy the script into Mobius. No board upload is needed.

```powershell
python .apply.py patches\phase7j.md . --dry
python .apply.py patches\phase7j.md .
Copy-Item .\mobius\SimFeedback.msl "$env:LOCALAPPDATA\Circular Labs\Mobius\scripts\" -Force
```

Then start FL, open Mobius and set its tempo to 100. **FL should change to 100.**

I haven't confirmed that Mobius lets scripts read `transportTempo` either. If FL doesn't change, send me the `tempoFromMobius` value from your log and the output of this, run after closing FL:

```powershell
Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -Pattern "transportTempo" | Select-Object -First 5
```

That saves you sending or cleaning the whole trace log. The repeated lines were that same error firing over and over, which may also be part of the lag you noticed. Check whether the lag is gone after this change.