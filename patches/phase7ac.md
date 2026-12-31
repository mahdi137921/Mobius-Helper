# Phase 7ac: arduino-cli, record fix check, cleanup (not tested)

No sketch is changed. **Do not upload anything to apply this patch.**

[New][`upload.ps1`]
```powershell
# Builds and uploads a sketch with arduino-cli.
#   upload.ps1 brain   = LED board (USB)
#   upload.ps1 input   = input board (serial adapter, through flash_serial.ps1)
param(
  [Parameter(Mandatory)][ValidateSet("brain", "input")][string]$Board,
  [string]$Port,
  [switch]$CompileOnly)
$ErrorActionPreference = "Stop"
$fqbn = "arduino:avr:leonardo"   # both boards are 5 V 16 MHz ATmega32U4. Never change this.
$name = @{ brain = "looper_brain"; input = "input_board" }[$Board]
$sketch = Join-Path $PSScriptRoot "firmware\$name"
$out = Join-Path $PSScriptRoot "build\$name"

# without this call the input board cannot be restarted from the PC
if ($Board -eq "input" -and -not (Select-String -Path (Join-Path $sketch "$name.ino") -Pattern '^\s*checkBoot\(\);' -Quiet)) {
  throw "checkBoot() is missing from the loop. Nothing uploaded."
}

arduino-cli compile -b $fqbn --output-dir $out $sketch
if ($LASTEXITCODE) { throw "Compile failed. Nothing uploaded." }
if ($CompileOnly) { "Compiled only. No board was touched."; exit }

if (Get-Process FL64, "Arduino IDE" -ErrorAction SilentlyContinue) { throw "Close FL Studio and Arduino IDE first" }

# brain = the port seen as a Leonardo. input = the USB port with no board name.
$list = arduino-cli board list --format json | Out-String | ConvertFrom-Json
$found = @($list.detected_ports | Where-Object {
    $_.port.properties.vid -and $(
      if ($Board -eq "brain") { $_.matching_boards.fqbn -contains $fqbn }
      else { -not $_.matching_boards })
  } | ForEach-Object { $_.port.address })
if ($Port) { $found = @($found | Where-Object { $_ -eq $Port }) }
if ($found.Count -ne 1) {
  throw "Need exactly one port for '$Board', found: $($found -join ', '). Nothing uploaded."
}
"Uploading $name to $($found[0])"

if ($Board -eq "brain") {
  arduino-cli upload -b $fqbn -p $found[0] --input-dir $out $sketch
  if ($LASTEXITCODE) { throw "Upload failed" }
} else {
  & (Join-Path $PSScriptRoot "flash_serial.ps1") -Port $found[0] -App (Join-Path $out "$name.ino.hex")
}
```

[Edit][AddAt][`mobius/apply_settings.ps1`][After]
```powershell
if (Get-Process FL64 -ErrorAction SilentlyContinue) { throw "Close FL Studio first" }
```
```powershell
if (-not (Select-String -Path (Join-Path $Mobius "symbols.xml") -Pattern 'name=.recordUnit.' -Quiet)) {
  throw "symbols.xml does not belong to Mobius build 47 (no recordUnit). Reinstall build 47 first."
}
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
$system.Save($systemPath)
```
```powershell
# left over from 7z
foreach ($b in @($base.SelectNodes("Binding[@symbol='P7Report']"))) { [void]$base.RemoveChild($b) }
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
$registry.Save($registryPath)
```
```powershell
foreach ($e in @($files.SelectNodes("File[@name='P7Report']"))) { [void]$files.RemoveChild($e) }
Remove-Item (Join-Path $Mobius "scripts\P7Report.msl") -ErrorAction SilentlyContinue
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
State as of 29 December 2026.
```
```markdown
State as of 31 December 2026. Mobius **build 47**, code at the 7y state plus 7ac.
```

[Edit][AddAt][`PROJECT.md`][After]
```markdown
- Loop length rules belong in Mobius scripts, not on the board.
```
```markdown
- Upload with `upload.ps1` (arduino-cli), not the Arduino IDE.
- **Never risk a board.** The box is glued shut and no reset button can be reached.
- Old patches are moved (`[Move]`) to `Patches_Backup/`, not deleted. Patches only.
- `MobiusAppDataFolderMirror/` is an exact copy of the live Mobius folder, without
  `.git`, `.gitignore` and `Backups`. `apply_settings.ps1` refreshes it. The latest
  `tracelog.txt` is in it.
- Don't remove features to work around the freeze without asking.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `patches/` | Latest patch for `.apply.py`; older ones are in git history |
```
```markdown
| `patches/` | Latest patch for `.apply.py`; older ones in `Patches_Backup/` (not in git) |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `MobiusAppDataFolder/` | Mobius configuration and logs |
```
```markdown
| `MobiusAppDataFolderMirror/` | Copy of the live Mobius folder: configuration and logs |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `arduino/`, `install_board.ps1`, `flash_serial.ps1`, `bootloader/` | Upload to #1 |
```
```markdown
| `upload.ps1` | Builds and uploads both boards |
| `flash_serial.ps1`, `bootloader/` | Serial upload to #1 |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- Intermittent crash, **not fixed**. Not seen with `-NoFeedback`. With normal
  settings it sometimes runs 30 minutes. Log shows `Freeing event still on a list`
  (one-shot retrigger) and `MslSession: Missing operand`; cause not proven.
- No features are to be removed to work around it.
- 29 Dec, two traces: Mobius hung right as `P7Record` resumed from `wait loop`
  after the first loop. 7x times that wait with `wait msec` instead. Not proven.
```
```markdown
- Mobius 47 freezes at times ("late on a refresh request"). Not fixed. Traces
  suggest the MSL engine corrupts its own data; cause not proven.
- Build 45 was tried and dropped: no recordUnit/recordStart/TransportMaster,
  script errors, heavy CPU with SimFeedback. Stay on 47.
- 31 Dec: record did nothing because the live `symbols.xml` had no `recordUnit`.
  Fix: reinstall build 47. `apply_settings.ps1` now checks for this.
- FL sees only Bypass as a Mobius plugin parameter.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
1. Try to reproduce the crash with one-shot retriggers, send `Developer.Message.md`, test 7w.
```
```markdown
1. Choose a crash option (see the end of phase 7ac). Test 7w features.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `looper_brain` | Upload from Arduino IDE (board: Arduino Leonardo) |
```
```markdown
| `firmware/looper_brain/` (#2, COM5) | `powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain` |
| `firmware/input_board/` (#1, COM9) | `powershell -ExecutionPolicy Bypass -File .\upload.ps1 input` |
```

[Edit][AddAt][`docs/phase7.md`][After]
```markdown
record, big stick hold actions, visualizer (phase 8).
```
```markdown

## Crash work (7v to 7ab, 31 Dec 2026)

- State kept: 7y. 7z (reports on request) has no clear test result.
- 7aa and 7ab were for undoing 7z and trying build 45. Dropped.
- Decided: stay on build 47. No features removed without asking.
```

[New][`Developer.Message.md`]
````markdown
# Mobius 3 build 47: intermittent hang with MSL scripts (VST3 in FL Studio)

Hi, I'm building a hardware looper controller on Mobius 3 and hit an intermittent hang.

**Host:** FL Studio on Windows 11, sample rate 44100, block size 256

**Setup:** 8 tracks. A periodic script loops `in all` and sends 3 MIDI CCs per track.
Other scripts run from MIDI notes and use `wait last`, `wait loop`, `wait cycle`, `wait msec`.

**Symptom:** Mobius stops responding and the log repeats
`Supervisor: Mobius is late on a refresh request`.

**Errors seen in traces**
```
MslPools: Lingering child result in pooled stack
MslSession: Reference to unresolved symbol pos     (pos is declared)
MslSession: Reference to unresolved symbol lead    (lead is declared)
MslSession: Missing operand
MidiOut: Invalid status 15
Freeing event still on a list
```

It still happens after removing all variables from the periodic script, and after
replacing `wait loop` with `wait msec`. I have not seen it with the periodic script off.

I can send the traces, scripts and session file. Thank you!
````

[Edit][ReplaceWith][`.gitignore`]
```text
MobiusAppDataFolder/tracelog.txt
Patches_Backup/
```
```text
Patches_Backup/
```

[Delete][`install_board.ps1`]
[Delete][`arduino/hardware/looper/avr/boards.txt`]
[Delete][`arduino/hardware/looper/avr/platform.txt`]

[Move][`patches/phase7w.md`][`Patches_Backup/phase7w.md`]
[Move][`patches/phase7x.md`][`Patches_Backup/phase7x.md`]
[Move][`patches/phase7y.md`][`Patches_Backup/phase7y.md`]

[End]
21 steps ok | New: 2, Delete: 3, Rename: 0, Move: 3, Duplicate: 0, AddAt: 5, ReplaceWith: 8, DeleteFrom: 0 -> 9 files written, 6 deleted

---

# 1. Apply (FL closed)

```powershell
git add -A
git commit -m "before 7ac"
python .apply.py patches\phase7ac.md . --dry
python .apply.py patches\phase7ac.md .
```

The three moves overwrite files with the same names in `Patches_Backup`.

# 2. Fix record (FL closed)

**Cause.** Your `tracelog.txt` says `Symbol recordUnit is not a parameter` and `Unresolved symbol recordUnit / recordStart / TransportMaster`. `P7Record` stops at `recordUnit = ...`, before it reaches `Record`. The live `symbols.xml` has none of these, so it does not match build 47. I think it is left over from the build 45 try. The log also reads its files in a different order than your 29 Dec log, so the plugin itself may not be 47 either. Reinstalling covers both.

Move the three definition files out of the way (nothing is deleted):

```powershell
$m = "$env:LOCALAPPDATA\Circular Labs\Mobius"
New-Item -ItemType Directory -Force "$m\Backups\before47" | Out-Null
Move-Item "$m\symbols.xml","$m\static.xml","$m\help.xml" "$m\Backups\before47"
```

Run your **build 47** installer. Then check:

```powershell
Select-String -Path "$m\symbols.xml" -Pattern 'name=.recordUnit.' -Quiet
```

| Output | Do this |
|---|---|
| `True` | Continue below |
| `False` | That installer is not build 47. Get the right one |
| File not found | Move the three files back from `Backups\before47` and tell me |

```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

**Test:** open FL, push Up on track 1, push Up again. It should record, then play. If not, send the new `tracelog.txt`.

# 3. arduino-cli

## First time only

Close the Arduino IDE and stop using it for this project. Your core and libraries are already installed. Check that both sketches build. This does **not** touch any board:

```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
powershell -ExecutionPolicy Bypass -File .\upload.ps1 input -CompileOnly
```

Both must end with `Compiled only. No board was touched.`

## Every time after (FL closed)

Upload only the board whose sketch changed.

```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain    # LED board, COM5
powershell -ExecutionPolicy Bypass -File .\upload.ps1 input    # input board, COM9
```

The script finds the port itself. If it finds two unknown ports, add `-Port COM9`. For `input`, if it keeps waiting, unplug and replug the adapter.

## How safe is it

- **Input board (COM9): low risk.** Its bootloader listens at every power-up, and the upload cannot write over it. Replugging the adapter gets you back from a bad sketch.
- **LED board (COM5): same risk as with the IDE.** It uses the same board setting and upload tool. But a sketch that compiles and then crashes its USB would need the reset button. No script can rule that out, so I can't promise it.
- **So:** upload `brain` only when a patch changes it, and I will say when it does.
- **Never** run `burn-bootloader`, and never pick another board type (especially a 3.3 V / 8 MHz Pro Micro).

# 4. Crash: your options

The freeze is **not fixed** by this patch.

| Option | For | Against |
|---|---|---|
| A. Check if `SimFeedback` runs twice | Two-minute test, no code | May change nothing |
| B. Send `Developer.Message.md` with traces | The route to a real fix | Unknown wait |
| C. FL script triggers `SimFeedback` | Keeps all features and live LEDs | A guess, never built |
| D. Test 7z (board asks for reports) | Already written, less script traffic | Can still freeze, LEDs a bit late, needs a `brain` upload |
| E. Run `SimFeedback` less often | Small change | Choppy LEDs, probably only rarer freezes |
| F. No waits, board does the timing | Removes waiting scripts | Breaks your "length rules in Mobius" rule, needs a `brain` upload |
| G. `apply_settings.ps1 -NoFeedback` | Usable today | LEDs don't follow Mobius |

**I suggest A and B.**

**For A:** the script has `#meta periodic` and is also set as **Periodic Script High**. In Mobius, set Periodic Script High to none and record a loop. If the LEDs still move, it was running twice, so tell me and I'll remove the setting from `apply_settings.ps1` (running it puts the setting back). If the LEDs stop, set it back to `SimFeedback`.
