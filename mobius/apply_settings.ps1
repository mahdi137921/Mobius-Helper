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
  Set-Value $set "recordUnit" "beat" "enum" 1              # 1 beat = 1/4 bar
  Set-Value $set "masterRequest" "false" "bool"            # the board picks the master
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
Set-Value $default "transportMidi" "false" "bool"
Set-Value $default "transportClocks" "false" "bool"
Set-Value $default "transportMinTempo" "80" "int"        # one octave, so the guess
Set-Value $default "transportMaxTempo" "160" "int"       # cannot be half or double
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
function Set-Arguments($note, $text) {
  $base.SelectSingleNode("Binding[@trigger='note'][@value='$note'][@channel='1']").SetAttribute("arguments", $text)
}
for ($t = 0; $t -lt 8; $t++) {
  Set-Binding (65 + $t) "Record" ($t + 1)            # free length record
  Set-Arguments (65 + $t) "recordUnit none"
  Set-Binding (73 + $t) "TransportMaster" ($t + 1)   # this loop sets the tempo
  Set-Arguments (73 + $t) "$($t + 1)"
}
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