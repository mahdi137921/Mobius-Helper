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