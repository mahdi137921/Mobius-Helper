# Phase 7v: crash test switch (not tested)

`-PlainRecord` makes the sticks use Mobius's own functions, so no script waits. `SimFeedback` stays on.

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
[switch]$NoFeedback)
```
```powershell
[switch]$NoFeedback,
      [switch]$PlainRecord)
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
$system.Save($systemPath)
```
```powershell
if ($PlainRecord) {   # crash test: no script that waits
  for ($t = 0; $t -lt 8; $t++) {
    Set-Binding ($t * 8) "Record" ($t + 1)
    Set-Binding ($t * 8 + 4) "Undo" ($t + 1)
    Set-Binding ($t * 8 + 5) "Redo" ($t + 1)
    Set-Binding ($t * 8 + 6) "Divide" ($t + 1)
    Set-Binding ($t * 8 + 7) "InstantMultiply" ($t + 1)
  }
}
```

[End]
2 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 1, ReplaceWith: 1, DeleteFrom: 0 -> 1 files written, 0 deleted

---

# Test (FL closed)

```powershell
python .apply.py patches\phase7v.md . --dry
python .apply.py patches\phase7v.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1 -PlainRecord
```

Then record, clear and record again on several tracks for 5 minutes. **Use only the sticks.** Don't use the R key or the Record button in Mobius, because they still run `P7Record`.

During this test, lengths, tempo following and preset length won't work properly. Only the crash matters.

To go back, run the last command without `-PlainRecord`.

# What the result means

| Result | Next |
|---|---|
| No crash | Waiting scripts together with `SimFeedback` are the trigger. I rebuild so that no script waits, and keep the LEDs at full speed. Some timing features will need another method, which I have to check first. |
| Still crashes | `SimFeedback` is enough on its own. I replace it with reports sent only when something is pressed. |

Send me the new `tracelog.txt` if it crashes, and your Mobius build number either way.
