# Phase 7o: find the failing line of P7Record (temporary, not tested)

[New][`mobius/probe2.ps1`]
```powershell
# Makes copies of the installed P7Record, each one line longer than the last.
# They are only loaded, never run. Close FL first. Use -Remove afterwards.
param([switch]$Remove)
$ErrorActionPreference = "Stop"
if (Get-Process FL64 -ErrorAction SilentlyContinue) { throw "Close FL Studio first" }
$Mobius = Join-Path $env:LOCALAPPDATA "Circular Labs\Mobius"
$registryPath = Join-Path $Mobius "scripts.xml"
$registry = New-Object System.Xml.XmlDocument
$registry.Load($registryPath)
$files = $registry.SelectSingleNode("/ScriptRegistry/Machine/Files")

# clear any earlier copies
foreach ($e in @($files.SelectNodes("File"))) {
  if ($e.GetAttribute("name") -match '^C\d\d$') {
    if (Test-Path $e.GetAttribute("path")) { Remove-Item $e.GetAttribute("path") }
    [void]$files.RemoveChild($e)
  }
}

if (-not $Remove) {
  $lines = @(Get-Content (Join-Path $Mobius "scripts\P7Record.msl") |
    Where-Object { $_.Trim() -and $_ -notmatch '^\s*(//|#)' })
  for ($i = 0; $i -lt $lines.Count; $i++) {
    $name = "C{0:D2}" -f ($i + 1)
    "$name  $($lines[$i])"
    if ($lines[$i].TrimEnd().EndsWith("{")) { continue }   # no empty blocks
    $text = $lines[0..$i] -join "`n"
    $depth = ($text -replace '[^{]').Length - ($text -replace '[^}]').Length
    $path = Join-Path $Mobius "scripts\$name.msl"
    Set-Content $path "#name $name`n$text`n$('}' * $depth)" -Encoding ASCII
    $entry = $registry.CreateElement("File")
    $entry.SetAttribute("path", $path)
    $entry.SetAttribute("name", $name)
    $entry.SetAttribute("added", "$([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds())")
    [void]$files.AppendChild($entry)
  }
}
$registry.Save($registryPath)
```

[End]
1 steps ok | New: 1, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 0, DeleteFrom: 0 -> 1 files written, 0 deleted


The bracket wasn't the whole story, so my `A3` reading was wrong or incomplete. The UI button fails for the same reason: it calls the same script, which isn't loading.

This time `phase7o.md` tests your actual installed `P7Record`, adding one line at a time. The first copy that fails shows the line, with no guessing.

Save it into `patches\`, then with FL closed:

```powershell
python .apply.py patches\phase7o.md .
powershell -ExecutionPolicy Bypass -File .\mobius\probe2.ps1
```

The second command prints your script with a number on each line. **Copy that list.** Then open FL, open the Mobius window, close FL, and run:

```powershell
Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -CaseSensitive -Pattern "^\s*Error:" -Context 3,0 | Select-Object -Skip 1 -First 1
```

The first error in the log is `P7Record` itself, so this skips it and shows the first failing copy. Send me that output and the numbered list.

Then remove the copies (FL closed):

```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\probe2.ps1 -Remove
```

If the `Select-String` command prints nothing, then none of the copies failed. Tell me that too.