# Phase 7ae: -NoWaitForLoopFeature switch, developer report (not tested)

No sketch upload. No board is touched.

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
[switch]$NoFeedback)
```
```powershell
[switch]$NoFeedback,
      [switch]$NoWaitForLoopFeature)
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
param([string]$Mobius
```
```powershell
# a mistyped switch such as --Name must fail, not be read as the Mobius folder
[CmdletBinding(PositionalBinding = $false)]
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
$system.Save($systemPath)
```
```powershell
# test switch: unbind the three scripts that use "wait loop"
$waiting = "P7Halve", "P7Undo", "P7Redo"
if ($NoWaitForLoopFeature) {
  foreach ($b in @($base.SelectNodes("Binding"))) {
    if ($waiting -contains $b.GetAttribute("symbol")) { [void]$base.RemoveChild($b) }
  }
} elseif (-not $base.SelectSingleNode("Binding[@trigger='key'][@value='69']")) {
  $b = $system.CreateElement("Binding")   # E key = halve
  $b.SetAttribute("symbol", "P7Halve")
  $b.SetAttribute("trigger", "key")
  $b.SetAttribute("value", "69")
  [void]$base.AppendChild($b)
}
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
"Done. Backup: $backup"
```
```powershell
if ($NoWaitForLoopFeature) { "TEST MODE: halve, undo and redo are unbound." }
```

[New][`Developer.Message.md`]
````markdown
# Mobius 3 build 47: intermittent hang with MSL scripts (VST3 in FL Studio)

Hi, I'm building a hardware looper controller on Mobius 3 and hit an intermittent hang.

**Host:** FL Studio on Windows 11, sample rate 44100, block size 256

**Setup:** 8 tracks. A status script (`SimFeedback`) runs every 0.1 s, loops `in all`
and sends 3 MIDI CCs per track. Other scripts run from MIDI notes and use
`wait last`, `wait loop`, `wait cycle` and `wait msec`.

**Symptom:** Mobius stops responding and the log repeats
`Supervisor: Mobius is late on a refresh request`.

**Errors seen in traces**
```
MslPools: Lingering child result in pooled stack
MslPools: Lingering bindings in pooled stack
MslPools: Lingering inList in pooled stack
MslSession: Reference to unresolved symbol pos     (pos is declared)
MslSession: Reference to unresolved symbol lead    (lead is declared)
MslSession: Missing operand
MslSession: Missing arguments
MidiOut: Invalid status 15
Freeing event still on a list
```

**What I tried**
- It hangs with `SimFeedback` run by `#meta periodic`, and also when the same
  script is run by a MIDI note every 0.1 s.
- It hangs after removing all variables from `SimFeedback`.
- It hangs after replacing `wait loop` with `wait msec` in the recording script.
- I have not seen it with `SimFeedback` off (short tests only).

**One hang happened right after a script started `wait loop`**
```
LogicalTrack::mslWait loop
EventManager: Add event Script( ) 0
TrackManager: MslWait scheduled at frame 0
```

**Another happened while recording, with no `wait loop` involved**
```
MslSession: Missing arguments
MslSession: Missing operand
...
(recording tracks 1, 2 and 3)
MslPools: Lingering bindings in pooled stack
MslPools: Lingering inList in pooled stack
Supervisor: Mobius is late on a refresh request
```

I can send the full traces, scripts and session file. Thank you!
````

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- 7ad: SimFeedback is run by the FL script, not `#meta periodic`. Being tested.
```
```markdown
- 7ad: SimFeedback is run by the FL script. It still freezes, so `#meta periodic`
  was not the cause.
- Test switch: `apply_settings.ps1 -NoWaitForLoopFeature` unbinds `P7Halve`,
  `P7Undo` and `P7Redo` (the scripts with `wait loop`).
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
- 7ad: trying the FL script as the SimFeedback trigger.
```
```markdown
- 7ad: FL script triggers SimFeedback. Works, but still freezes.
- 7ae: `-NoWaitForLoopFeature` test switch.
```

[Move][`patches/phase7ad.md`][`Patches_Backup/phase7ad.md`]

[End]
8 steps ok | New: 1, Delete: 0, Rename: 0, Move: 1, Duplicate: 0, AddAt: 3, ReplaceWith: 3, DeleteFrom: 0 -> 5 files written, 1 deleted

---

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7ae"
python .apply.py patches\phase7ae.md . --dry
python .apply.py patches\phase7ae.md .
```

# Run

The switch takes **one** dash in PowerShell, not two.

```powershell
# test mode: halve, undo and redo off
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1 -NoWaitForLoopFeature

# normal: all three back
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

# While in test mode

- Left, Hold Left and Right on a track stick do nothing in Mobius. The ring may still flash.
- **Don't double (Hold Right) either.** `P7Double` stays bound, but it waits too (`wait cycle`), which would blur the result.
- Your 11:14 log froze during a record with no `wait loop` involved, so it may still freeze. That is a useful result too.

Then send `Developer.Message.md` with both traces.
