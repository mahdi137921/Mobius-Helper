# Phase 7aa: everything back on (undoes 7z, not tested)

Live `SimFeedback` again, all scripts and waits as before. Use this only if 7z was applied.

[New][`mobius/SimFeedback.msl`]
```text
#name SimFeedback
#meta periodic 1

// every 0.1 s, report each track on MIDI channel 16 (15 counting from 0)
// CC 1-8 = state, CC 11-18 = loop position, CC 31-38 = cycle count
// state: 0 empty, 1 record, 2 overdub, 3 mute, 4 play, 5 waiting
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

[Delete][`mobius/scripts/P7Report.msl`]

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
"scripts\P7Report.msl", "scripts\P7Record.msl"
```
```powershell
"SimFeedback.msl", "scripts\P7Record.msl"
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
# SimFeedback is gone: take it out of the live Mobius folder
$gone = $files.SelectSingleNode("File[@name='SimFeedback']")
if ($gone) {
  if (Test-Path $gone.GetAttribute("path")) { Remove-Item $gone.GetAttribute("path") }
  [void]$files.RemoveChild($gone)
}
foreach ($path in $sessionPath, $systemPath) {   # and any periodic slot it was put in
  $x = Read-Xml $path
  foreach ($v in @($x.SelectNodes("//Value[starts-with(@name,'periodicScript')]"))) {
    [void]$v.ParentNode.RemoveChild($v)
  }
  $x.Save($path)
}
```
```powershell
# SimFeedback runs by itself (#meta periodic)
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
Set-Binding ($t * 16 + 12) "P7Slip1" ($t + 1) 3
  Set-Binding ($t * 16 + 13) "P7Report" ($t + 1) 3
```
```powershell
Set-Binding ($t * 16 + 12) "P7Slip1" ($t + 1) 3
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
// Track states, as sent by mobius/scripts/P7Report.msl
```
```cpp
// Track states, as sent by mobius/SimFeedback.msl
```

[Edit][DeleteFrom][`firmware/looper_brain/looper_brain.ino`][First[Find[`// reports: when to ask next`]]-[Last[Find[`bool askMore[8];`]]]]

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
offAt[n] = (uint16_t)(millis() + 50) | 1;
  if (n < 64) {  // a track was changed: ask about it shortly
    askAt[n / 8] = (millis() + 120) | 1;
    askMore[n / 8] = true;
  }
```
```cpp
offAt[n] = (uint16_t)(millis() + 50) | 1;
```

[Edit][DeleteFrom][`firmware/looper_brain/looper_brain.ino`][First[Find[`// ---------- reports ----------`]]-[Last[Find[`// ---------- MIDI in ----------`]]]]

[Edit][AddAt][`firmware/looper_brain/looper_brain.ino`][Before]
```cpp
void saveSettings() {
```
```cpp
// ---------- MIDI in ----------
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      else if (n >= 11 && n <= 18) {
        byte i = n - 11;
        pos[i] = posRep[i] = v;
        posAt[i] = now;
        planReport(i);
      }
```
```cpp
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
```

[Edit][DeleteFrom][`firmware/looper_brain/looper_brain.ino`][First[Find[`else if (n >= 51 && n <= 58) lenHi = v;`]]-[Last[Find[`loopMs[n - 61] =`]]]]

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  updateReports();
  releaseNotes();
```
```cpp
  releaseNotes();
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `mobius/scripts/P7Report.msl` | One track's LED data, when the board asks. No repeating script |
```
```markdown
| `mobius/SimFeedback.msl` | Reports state, position, cycle count every 0.1 s. Keep it tiny |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| From FL | - | MIDI clock |
| To Mobius | 3 | Note (track-1)*16+13: report this track (7z) |
| From Mobius | 16 | CC 51-58 / 61-68 loop length high/low, in 20 ms steps (7z) |
```
```markdown
| From FL | - | MIDI clock |
```

[End]
15 steps ok | New: 1, Delete: 1, Rename: 0, Move: 0, Duplicate: 0, AddAt: 1, ReplaceWith: 9, DeleteFrom: 3 -> 4 files written, 1 deleted

---

# Summary

This turns everything back on: live `SimFeedback`, your waiting scripts and the 7w features. The board no longer asks for reports.

**Build 45 may not run all of it.** Build 46 added padded recording and a new record sync model. On 45, Free Start, preset lengths and tempo following may fail. Build 46 has those, so **try 46 first** if you can get it.

# Apply (FL closed)

Back up the Mobius folder **before** installing the older build:

```powershell
Copy-Item "$env:LOCALAPPDATA\Circular Labs\Mobius" "$env:USERPROFILE\Documents\Mobius_47_backup" -Recurse
git add -A
git commit -m "before 7aa"
python .apply.py patches\phase7aa.md . --dry
```

If `--dry` says **ok**, run these:

```powershell
python .apply.py patches\phase7aa.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

Then upload `looper_brain` (**Tools > Board**: Arduino Leonardo).

If `--dry` says **FAILED**, don't force it. If you never applied 7z, you already have everything on. If you did, send me the failing line.

# How to test on the older build

| Check | Passes if |
|---|---|
| Mobius opens, `tracelog.txt` | No `Msl` errors |
| First loop | FL takes its tempo |
| Second loop, started off the beat | It stays in time |
| Preset 1 bar | It stops at 1 bar |
| Free Start on | Starts on a subcycle |
| Your crash recipe, 5 times, then 30 minutes | No freeze |

# What to do next

| Result | Do this |
|---|---|
| Features fail | Go back to 47 (install it, restore the backup folder) or try 46. |
| All work, no freeze | Stay on that build and tell the developer. |
| Freezes | Send the trace and the build number. |
