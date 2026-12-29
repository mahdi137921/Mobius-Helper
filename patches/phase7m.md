# Phase 7m: find which P7Record line Mobius rejects (temporary, not tested)

[New][`mobius/probe.ps1`]
```powershell
# Registers tiny test scripts in Mobius. They are only loaded, never run.
# Close FL first. Use -Remove afterwards.
param([switch]$Remove)
$ErrorActionPreference = "Stop"
if (Get-Process FL64 -ErrorAction SilentlyContinue) { throw "Close FL Studio first" }
$Mobius = Join-Path $env:LOCALAPPDATA "Circular Labs\Mobius"

$probes = [ordered]@{
  A1 = 'var a = 0  if trackNumber != a and trackNumber < 8 { a = 1 }'
  A2 = 'var a = 0  in all { if loopFrames > 0 { a = 1 } }'
  A3 = 'var a = 1  var x = (a - 2 / 2 - loopFrame) * 1000 / 44100'
  A4 = 'var a = 1  if a > 0 { wait msec a }'
  A5 = 'wait last  wait loop'
  A6 = 'var beat = 1  var len = beat / 2  if len < beat { len = len * 2 }'
  A7 = 'recordUnit = "none"  TransportMaster(trackNumber)'
  A8 = 'var a = mode == "Record"  if a { Record } else if mode != "Record" { Record } else { Divide }'
}

$registryPath = Join-Path $Mobius "scripts.xml"
$registry = New-Object System.Xml.XmlDocument
$registry.Load($registryPath)
$files = $registry.SelectSingleNode("/ScriptRegistry/Machine/Files")

foreach ($name in $probes.Keys) {
  $path = Join-Path $Mobius "scripts\$name.msl"
  $entry = $files.SelectSingleNode("File[@name='$name']")
  if ($Remove) {
    if ($entry) { [void]$files.RemoveChild($entry) }
    if (Test-Path $path) { Remove-Item $path }
    continue
  }
  Set-Content $path "#name $name`n$($probes[$name])" -Encoding ASCII
  if (-not $entry) {
    $entry = $registry.CreateElement("File")
    $entry.SetAttribute("path", $path)
    $entry.SetAttribute("name", $name)
    $entry.SetAttribute("added", "$([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds())")
    [void]$files.AppendChild($entry)
  }
}
$registry.Save($registryPath)
if ($Remove) { "Probes removed." } else { "Probes added. Open FL, open Mobius, then close FL." }
```

[End]
1 steps ok | New: 1, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 0, DeleteFrom: 0 -> 1 files written, 0 deleted

Check 1 found the real error: `Invalid unary operator`. So my `recordUnit` guess wasn't the whole problem. I'll look it up in the Mobius parser source instead of guessing again.

Mobius rejects `P7Record` while loading it, but the log doesn't say which line. I couldn't download the Mobius source, so `phase7m.md` tests it: eight tiny scripts, each with one part of `P7Record`. They're only loaded, never run.

Save it into `patches\`, then with FL closed:

```powershell
python .apply.py patches\phase7m.md .
powershell -ExecutionPolicy Bypass -File .\mobius\probe.ps1
```

Open FL, open the Mobius window, close FL, then run:

```powershell
Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -CaseSensitive -Pattern "^\s*Error:" -Context 3,0
```

Send me that output. The `Unit install` line above each error shows which test failed (`A1` to `A8`). `P7Re` will probably show up too, which is expected. If none of the `A` tests fail, that's useful to know as well.

Then remove the test scripts (FL closed):

```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\probe.ps1 -Remove
```

The probe script hasn't been run, so if PowerShell reports an error, paste it to me. Stick and button recording will stay broken until we fix the line this finds.