# Phase 7af: crash tests for the length feature, docs (not tested)

No sketch upload. No board is touched. `symbols.xml` is not touched.

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
[switch]$NoWaitForLoopFeature)
```
```powershell
[switch]$NoWaitForLoopFeature,
      [switch]$NoSettingScripts,
      [switch]$PlainRecord)
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
$system.Save($systemPath)
```
```powershell
# test switches: fewer scripts around a recording
if ($NoSettingScripts -or $PlainRecord) {
  foreach ($b in @($base.SelectNodes("Binding"))) {
    if ($b.GetAttribute("symbol") -match '^P7(Len|Slip|Q)\d+$') { [void]$base.RemoveChild($b) }
  }
}
if ($PlainRecord) {   # Mobius's own Record; lengths come from the track's Record Unit
  foreach ($b in $base.SelectNodes("Binding[@symbol='P7Record']")) { $b.SetAttribute("symbol", "Record") }
}
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
$ui.Save($uiPath)
```
```powershell
if ($PlainRecord) {
  foreach ($b in $ui.SelectNodes("/UIConfig/ButtonSet/Button[@action='P7Record']")) {
    $b.SetAttribute("action", "Record")
  }
}
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
"Done. Backup: $backup"
```
```powershell
if ($NoSettingScripts) { "TEST MODE: setting scripts are unbound." }
if ($PlainRecord) { "TEST MODE: plain Record, no setting scripts." }
```

[Edit][AddAt][`PROJECT.md`][After]
```markdown
- Don't remove features to work around the freeze without asking.
```
```markdown
- Never edit `symbols.xml`, `static.xml` or `help.xml`. They belong to the Mobius installer.
```

[Edit][AddAt][`PROJECT.md`][After]
```markdown
- FL sees only Bypass as a Mobius plugin parameter.
```
```markdown
- Crash history, test switches and next tests: `docs/phase7.md`, "Crash work".
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
1. Choose a crash option (see the end of phase 7ac). Test 7w features.
```
```markdown
1. Crash tests (`docs/phase7.md`, "Crash work"). Then test the 7w features.
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
  `Quantize = loop` with `Overdub.quantize = session`; no separate parameter yet.
```
```markdown
  `Quantize = loop` with `Overdub.quantize = session`. 7w made it selectable.
```

[Edit][ReplaceWith][`docs/phase7.md`]
```markdown
## Crash work (7v to 7ab, 31 Dec 2026)

- State kept: 7y. 7z (reports on request) has no clear test result.
- 7aa and 7ab were for undoing 7z and trying build 45. Dropped.
- Decided: stay on build 47. No features removed without asking.
- 7ad: FL script triggers SimFeedback. Works, but still freezes.
- 7ae: `-NoWaitForLoopFeature` test switch.
```
```markdown
## Crash work (7v to 7af, 31 Dec 2026)

**Not fixed.** Mobius stops responding ("late on a refresh request"). Decided:
stay on build 47, and no features are removed without asking.

| Tried | Result |
|---|---|
| Sticks without waiting scripts (7v) | No freeze in a short test, features off |
| `SimFeedback` off | No freeze in short tests. Unusable: the board sees every track as empty |
| Timed wait after the first loop (7x) | Still froze |
| `SimFeedback` without variables (7y) | Still froze |
| LED data through FL plugin parameters | Mobius shows only `Bypass` |
| Board asks for reports (7z) | No clear result. Rolled back |
| Mobius build 45 (7ab) | Script errors, heavy CPU. Dropped |
| FL script triggers `SimFeedback` (7ad) | Works, still froze |
| Reinstall build 47 (7ac) | Fixed "record does nothing", not the freeze |
| Track 8 from the UI `P7Record` button | Froze. Track 8 records without waits |
| `-NoWaitForLoopFeature` (7ae) | No result reported yet |

**Errors in traces:** `Lingering child result / bindings / inList in pooled stack`,
`Unresolved symbol pos / lead`, `Missing operand`, `Missing arguments`,
`MidiOut: Invalid status 15`, `Freeing event still on a list`. This looks like a
fault in Mobius's script engine. Not proven.

**Open theory:** it began with the preset lengths. Since then, Up on an empty
track runs up to three setting scripts 10 ms before `P7Record`.

**Test switches** (`apply_settings.ps1`; run without switches for normal):

| Switch | Effect |
|---|---|
| `-NoSettingScripts` | Length Auto, Free Start and overdub quantize fixed at defaults |
| `-PlainRecord` | Also uses Mobius's own `Record`. No `P7Record` at all |
| `-NoWaitForLoopFeature` | Unbinds halve, undo, redo |
| `-NoFeedback` | No `SimFeedback`; the board stops working properly |

**Idea, not built:** one Mobius event script instead of `SimFeedback`. First log
which changes fire an event. The board would have to work out ring positions.

**Report for the developer:** `Developer.Message.md`, with traces.
```

[Move][`patches/phase7ae.md`][`Patches_Backup/phase7ae.md`]

[End]
10 steps ok | New: 0, Delete: 0, Rename: 0, Move: 1, Duplicate: 0, AddAt: 5, ReplaceWith: 4, DeleteFrom: 0 -> 4 files written, 1 deleted

---

# Apply (FL closed)

```powershell
git add -A
git commit -m "before 7af"
python .apply.py patches\phase7af.md . --dry
python .apply.py patches\phase7af.md .
```

# What to do next

## Test 1: setting scripts off

```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1 -NoSettingScripts
```

Lengths stay on **Auto**. Followers still round up to 1/8, 1/4, 1/2, 1, 2, 4 ... bars, so this is the closest to your list. Record and clear many times, for at least 30 minutes. Config mode and the overdub quantize stick will change nothing.

## Test 2: only if test 1 freezes

```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1 -PlainRecord
```

This is Mobius alone, by settings (Record Unit = beat on tracks 1-6). Mobius has no setting that allows only powers of two.

| Length you want | How you get it |
|---|---|
| 1/4, 1/2, 1, 2, 4, 8, 16 bars | Press stop at the right time. It rounds to a beat, so 3/4 or 3 bars are also possible |
| 1/8 and 1/16 | Record 1/4 and halve once or twice (sound repeats inside the same loop) |

In this mode, FL does **not** take the tempo from your first loop, and track 7 does not mute itself after recording.

## Back to normal

```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

## Reading the results

| Result | Next step |
|---|---|
| Test 1 does not freeze | The setting scripts are a likely trigger. Pass those values another way |
| Test 1 freezes, test 2 does not | `P7Record` is a likely trigger. Simplify it and add parts back one at a time |
| Both freeze | Our length feature is probably not the cause. Send the developer the report and traces, then try the event script log test |

## For a new chat

Paste this:

> Read PROJECT.md and docs/phase7.md ("Crash work"). Mobius 47, phase 7af applied. My test result is: ... Attached is the latest tracelog.

After the crash: test the 7w features, then the rest of config mode, then SuperConfig and the track bus.
