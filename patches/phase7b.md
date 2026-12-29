# Phase 7 fixes (not tested)

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  // muted record: mute as soon as the recording has ended
  if (mode[i] == M_REC && (v == M_PLAY || v == M_DUB) && startMuted[i]) {
    if (v == M_DUB) tapNote(i * 8 + N_DUB);
    tapNote(i * 8 + N_MUTE);
    startMuted[i] = false;
  }
```
```cpp
  // Mobius keeps the mute itself; the flag only drives the dim blue ring
  if (mode[i] == M_REC && v != M_REC) startMuted[i] = false;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    else if (empty) startMuted[i] = !startMuted[i];
    else {
      if (mode[i] == M_DUB) tapNote(i * 8 + N_DUB);  // stop overdub before muting
```
```cpp
    else {
      if (empty) startMuted[i] = !startMuted[i];
      if (mode[i] == M_DUB) tapNote(i * 8 + N_DUB);  // stop overdub before muting
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
uint16_t offAt[64];
```
```cpp
uint16_t offAt[65];  // 64 = transport stop
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  for (byte n = 0; n < 64; n++) {
```
```cpp
  for (byte n = 0; n < 65; n++) {
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    for (byte i = 0; i < 8; i++) clearTrack(i);  // super hold: clear all
```
```cpp
    for (byte i = 0; i < 8; i++) clearTrack(i);  // super hold: clear all
    tapNote(64);  // stop the transport, so the next first loop is free again
```

[Edit][ReplaceWith][`mobius/SimFeedback.msl`]
```text
  var pos = 0
```
```text
  // an empty track that was muted in advance is still empty
  if loopFrames == 0 and mode == "Mute" { code = 0 }

  var pos = 0
```

[New][`mobius/tests/P7Halve.msl`]
```text
#name P7Halve
// at the next cycle end, keep the FIRST half
wait cycle
if loopFrame >= loopFrames / 2 {
  Move(loopFrame - loopFrames / 2)
  wait last
}
Divide
```

[New][`mobius/tests/P7Undo.msl`]
```text
#name P7Undo
if mode != "Record" { wait cycle }
Undo
```

[New][`mobius/tests/P7Redo.msl`]
```text
#name P7Redo
if mode != "Record" { wait cycle }
Redo
```

[New][`mobius/apply_settings.ps1`]
```powershell
# Writes the looper settings into the real Mobius folder. Close FL first.
# A backup of every file it changes is made in that folder.
param([string]$Mobius = (Join-Path $env:LOCALAPPDATA "Circular Labs\Mobius"))
$ErrorActionPreference = "Stop"
if (Get-Process FL64 -ErrorAction SilentlyContinue) { throw "Close FL Studio first" }

$sessionPath = Join-Path $Mobius "sessions\Default\session.xml"
$systemPath = Join-Path $Mobius "system.xml"
$registryPath = Join-Path $Mobius "scripts.xml"
$backup = Join-Path $Mobius ("backup_" + (Get-Date -Format yyyyMMdd_HHmmss))
New-Item -ItemType Directory $backup | Out-Null
Copy-Item $sessionPath, $systemPath, $registryPath $backup

function Read-Xml($path) {
  $x = New-Object System.Xml.XmlDocument
  $x.Load($path)
  return $x
}

function Set-Value($set, $name, $value, $type, $ordinal) {
  $v = $set.SelectSingleNode("Value[@name='$name']")
  if (-not $v) {
    $v = $set.OwnerDocument.CreateElement("Value")
    $v.SetAttribute("name", $name)
    [void]$set.AppendChild($v)
  }
  $v.SetAttribute("value", "$value")
  if ($type) { $v.SetAttribute("type", $type) }
  if ($null -ne $ordinal) { $v.SetAttribute("ordinal", "$ordinal") }
}

# ---------- session ----------
$session = Read-Xml $sessionPath
$default = $session.SelectSingleNode("/Session/ValueSet")
$sets = @($default) + @($session.SelectNodes("/Session/Track/ValueSet"))
foreach ($set in $sets) {
  Set-Value $set "externalSyncSource" "internal" "enum" 0   # Mobius transport, not FL
  Set-Value $set "recordUnit" "bar" "enum" 2
  Set-Value $set "masterRequest" "true" "bool"             # first loop sets the tempo
}
$free = $session.SelectSingleNode("/Session/Track[@id='8']/ValueSet")
Set-Value $free "recordUnit" "none" "enum" 0
Set-Value $free "masterRequest" "false" "bool"
Set-Value $free "masterAcceptance" "never" "enum" 4
Set-Value $free "leaderAcceptance" "never" "enum" 4

Set-Value $default "recordThreshold" "0" "enum" 0
Set-Value $default "syncStoppedRecord" "ignore" "enum" 1
Set-Value $default "unmuteQuantize" "off" "enum" 0
Set-Value $default "resetMode" "content" "enum" 1
Set-Value $default "loopCount" "1" "int"
Set-Value $default "transportMidi" "true" "bool"
Set-Value $default "transportClocks" "true" "bool"
$session.Save($sessionPath)

# ---------- system: instant mute, stick bindings ----------
$system = Read-Xml $systemPath
$options = $system.SelectSingleNode("/SystemConfig/SymbolOptions/ValueSet")
Set-Value $options "Mute.quantize" "off"
Set-Value $options "RestartOnce.quantize" "off"

$base = $system.SelectSingleNode("/SystemConfig/BindingSets/BindingSet[@name='Base']")
function Set-Binding($note, $symbol, $scope) {
  $b = $base.SelectSingleNode("Binding[@trigger='note'][@value='$note'][@channel='1']")
  if (-not $b) {
    $b = $system.CreateElement("Binding")
    $b.SetAttribute("trigger", "note")
    $b.SetAttribute("value", "$note")
    $b.SetAttribute("channel", "1")
    [void]$base.AppendChild($b)
  }
  $b.SetAttribute("symbol", $symbol)
  if ($scope) { $b.SetAttribute("scope", "$scope") }
}
for ($t = 0; $t -lt 8; $t++) {
  Set-Binding ($t * 8 + 4) "P7Undo" ($t + 1)
  Set-Binding ($t * 8 + 5) "P7Redo" ($t + 1)
  Set-Binding ($t * 8 + 6) "P7Halve" ($t + 1)
  Set-Binding ($t * 8 + 7) "P7Double" ($t + 1)
}
Set-Binding 64 "TransportStop"
$system.Save($systemPath)

# ---------- scripts ----------
$registry = Read-Xml $registryPath
$files = $registry.SelectSingleNode("/ScriptRegistry/Machine/Files")
$sources = "SimFeedback.msl", "tests\P7Halve.msl", "tests\P7Double.msl",
           "tests\P7Undo.msl", "tests\P7Redo.msl"
foreach ($rel in $sources) {
  $src = Join-Path $PSScriptRoot $rel
  $name = [IO.Path]::GetFileNameWithoutExtension($src)
  $entry = $files.SelectSingleNode("File[@name='$name']")
  if ($entry) {
    $dst = $entry.GetAttribute("path")
  } else {
    $dst = Join-Path $Mobius "scripts\$name.msl"
    $entry = $registry.CreateElement("File")
    $entry.SetAttribute("path", $dst)
    $entry.SetAttribute("name", $name)
    $entry.SetAttribute("added", "$([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds())")
    [void]$files.AppendChild($entry)
  }
  if ([IO.Path]::GetFullPath($src) -ne [IO.Path]::GetFullPath($dst)) {
    Copy-Item $src $dst -Force
  }
}
$registry.Save($registryPath)

"Done. Backup: $backup"
```

[End]
10 steps ok | New: 4, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 6, DeleteFrom: 0 -> 6 files written, 0 deleted


I'll check the Mobius and FL Studio documentation on tempo sync and mute quantizing before changing anything.

Most of stage A passed. I've put fixes for the rest in `phase7b.md`, including a script that applies the Mobius settings for you. **None of it is tested.**

**What it changes**
- **Mute (5, T6):** mute and unmute become instant, and Down on an empty track sends a real Mute right away.
- **Halve, double, undo, redo (6, T1):** they wait for the cycle end, and halve keeps the first half.
- **Recording (10):** threshold goes back to 0, so normal recording works again. Lengths after the first loop round up to whole bars.
- **Tempo (T5):** Mobius leads instead of FL, so the first loop is free. Track 8 loops alone and never leads. I should have given you those settings before that test.
- **Clear all:** it also stops the Mobius transport, so your next first loop is free again.

**Not built yet:** choosing mute quantize on the track bus, the new big stick behaviour (11), per-track auto record and the full length list. I don't know yet why your kick was cut off.

## 1. Apply and upload (FL closed)
1. Save the downloaded file as `patches\phase7b.md`.
2. In File Explorer, open the project folder, click the address bar, type `powershell` and press Enter.
3. Run these one at a time. If the first one fails, stop and send me the text.

```powershell
python .apply.py patches\phase7b.md . --dry
python .apply.py patches\phase7b.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

4. In Arduino IDE, upload `firmware\looper_brain\looper_brain.ino` (board: Arduino Leonardo).

The last command edits your live Mobius files and backs them up first. It can't set FL's own settings.

## 2. Check, one at a time
1. Start FL and open Mobius. **Check:** no script errors, and the LEDs still follow the tracks.
2. Down on an empty track, then record. **Check:** silent from the very start.
3. Mute and unmute a playing loop. **Check:** instant.
4. Hold Down 2 s, then record on track 1. **Check:** recording starts the moment you push Up.
5. Record track 2. **Check:** it lines up with track 1 in whole bars.
6. Hold Left on track 2 while track 1 is selected. **Check:** only track 2 halves, keeping its first half. Then push Left and check the undo stays in time.
7. Clear all, record on track 8, then on track 1. **Check:** track 1 starts at once and doesn't follow track 8.

## 3. FL follows Mobius (after section 2 passes)
FL [can follow an external MIDI clock](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/envsettings_midi.htm), and Mobius can [open a MIDI device directly](https://mobius-looper.github.io/doc-main/track/midi/index.html) to send it.

1. Install loopMIDI, type `MobiusClock` as the new port name and click **+**.
2. Start FL and open Mobius. Go to the top menu **Configuration > MIDI Devices > Output Devices** tab.
3. On the `MobiusClock` row, tick **Plugin Enable**. Leave the Arduino ticked, and save.
4. In FL press **F10**. In the **Input** list, click `MobiusClock` and enable it.
5. In the same window, under **External sync**, set **External clock sync** to `MobiusClock`.
6. Record a first loop. **Check:** FL's tempo changes to match, and the LEDs still update.

If the LEDs stop updating, untick `MobiusClock` in Mobius and tell me. That would mean the two outputs clash.

**Your screenshots:** the ports are fine, since inputs 2 and 3 aren't mapped and inactive ports aren't processed. **Make bridged** is on, and turning it off might save some CPU. Try that separately, after everything else works.