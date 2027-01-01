# Writes the looper settings into the real Mobius folder. Close FL first.
# A backup of every file it changes is made in the Backups subfolder.
# -NoFeedback turns SimFeedback off, to test whether it causes the crash
# a mistyped switch such as --Name must fail, not be read as the Mobius folder
[CmdletBinding(PositionalBinding = $false)]
param([string]$Mobius = (Join-Path $env:LOCALAPPDATA "Circular Labs\Mobius"),
      [switch]$NoFeedback,
      [switch]$NoWaitForLoopFeature,
      [switch]$NoSettingScripts,
      [switch]$PlainRecord)
$ErrorActionPreference = "Stop"
if (Get-Process FL64 -ErrorAction SilentlyContinue) { throw "Close FL Studio first" }
if (-not (Select-String -Path (Join-Path $Mobius "symbols.xml") -Pattern 'name=.recordUnit.' -Quiet)) {
  throw "symbols.xml does not belong to Mobius build 47 (no recordUnit). Reinstall build 47 first."
}

$sessionPath = Join-Path $Mobius "sessions\Default\session.xml"
$systemPath = Join-Path $Mobius "system.xml"
$registryPath = Join-Path $Mobius "scripts.xml"
$uiPath = Join-Path $Mobius "uiconfig.xml"

$backupDir = Join-Path $Mobius "Backups"
$backup = Join-Path $backupDir ("backup_" + (Get-Date -Format yyyyMMdd_HHmmss))
New-Item -ItemType Directory -Force $backupDir | Out-Null
New-Item -ItemType Directory $backup | Out-Null
Copy-Item $sessionPath, $systemPath, $registryPath, $uiPath $backup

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
  Set-Value $set "recordStart" "recordUnit" "enum" 0       # Free Start off
  Set-Value $set "recordAlign" "pad" "enum" 0
  Set-Value $set "speedStepRange" "1" "int"                # track type: Grid
  Set-Value $set "quantize" "loop" "enum" 3                # Overdub waits for the loop (default)
  Set-Value $set "masterAcceptance" "manual" "enum" 1      # only P7Record picks the master
}
$free = $session.SelectSingleNode("/Session/Track[@id='8']/ValueSet")
Set-Value $free "recordUnit" "none" "enum" 0
Set-Value $free "masterRequest" "false" "bool"
Set-Value $free "masterAcceptance" "never" "enum" 4
Set-Value $free "leaderAcceptance" "never" "enum" 4
Set-Value $free "quantize" "loop" "enum" 3               # Overdub waits for its own loop start

$shot = $session.SelectSingleNode("/Session/Track[7]/ValueSet")   # one-shot
Set-Value $shot "recordUnit" "none" "enum" 0
Set-Value $shot "masterRequest" "false" "bool"
Set-Value $shot "masterAcceptance" "never" "enum" 4
Set-Value $shot "leaderAcceptance" "never" "enum" 4
Set-Value $shot "quantize" "off" "enum" 0
Set-Value $shot "speedStepRange" "3" "int"
Set-Value $free "speedStepRange" "2" "int"

Set-Value $default "periodicScriptHigh" ""   # the FL script triggers SimFeedback

Set-Value $default "recordThreshold" "0" "enum" 0
Set-Value $default "syncStoppedRecord" "ignore" "enum" 1
Set-Value $default "unmuteQuantize" "off" "enum" 0
Set-Value $default "resetMode" "content" "enum" 1
Set-Value $default "loopCount" "1" "int"
Set-Value $default "maxRedo" "16" "int"                  # one halve takes two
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
Set-Value $options "Overdub.quantize" "session"          # use the track's Quantize
# these already run at the right moment, so the overdub setting must not delay them
Set-Value $options "Divide.quantize" "off"
Set-Value $options "InstantMultiply.quantize" "off"
Set-Value $options "Reverse.quantize" "off"

$base = $system.SelectSingleNode("/SystemConfig/BindingSets/BindingSet[@name='Base']")
# Mobius omits value="0"; add it so note 0 is replaced, not duplicated
$base.SelectNodes("Binding[@trigger='note'][not(@value)]") | ForEach-Object { $_.SetAttribute("value", "0") }
function Set-Binding($note, $symbol, $scope, $channel = 1) {
  $b = $base.SelectSingleNode("Binding[@trigger='note'][@value='$note'][@channel='$channel']")
  if (-not $b) {
    $b = $system.CreateElement("Binding")
    $b.SetAttribute("trigger", "note")
    $b.SetAttribute("value", "$note")
    $b.SetAttribute("channel", "$channel")
    [void]$base.AppendChild($b)
  }
  $b.SetAttribute("symbol", $symbol)
  if ($scope) { $b.SetAttribute("scope", "$scope") }
}
for ($t = 0; $t -lt 8; $t++) {
  Set-Binding ($t * 8) "P7Record" ($t + 1)
  Set-Binding ($t * 8 + 4) "P7Undo" ($t + 1)
  Set-Binding ($t * 8 + 5) "P7Redo" ($t + 1)
  Set-Binding ($t * 8 + 6) "P7Halve" ($t + 1)
  Set-Binding ($t * 8 + 7) "P7Double" ($t + 1)
}
Set-Binding 49 "Overdub" 7        # one-shot play now uses channel 8
Set-Binding 58 "P7Mute" 8
# Mute also ends an overdub at once on tracks 1-6
foreach ($t in 0..6) { Set-Binding ($t * 8 + 2) "P7Mute" ($t + 1) }
# one-line setting scripts, sent by the board on MIDI channel 3
$settings = @{}
for ($n = 0; $n -le 10; $n++) { $settings["P7Len$n"] = "slipTime = $n" }
$settings["P7Slip0"] = 'recordStart = "recordUnit"'
$settings["P7Slip1"] = 'recordStart = "leaderSubcycle"'
$settings["P7Slip2"] = 'recordStart = "bar"'
$settings["P7Type0"] = "speedStepRange = 1`nmasterAcceptance = `"manual`"`nleaderAcceptance = `"accept`""
$settings["P7Type1"] = "speedStepRange = 2`nrecordUnit = `"none`"`nmasterAcceptance = `"never`"`nleaderAcceptance = `"never`""
$settings["P7Type2"] = "speedStepRange = 3`nrecordUnit = `"none`"`nmasterAcceptance = `"never`"`nleaderAcceptance = `"never`"`nquantize = `"off`""
for ($n = 0; $n -le 4; $n++) { $settings["P7Auto$n"] = "recordThreshold = `"$n`"" }
$settings["P7Again"] = "Move(0)"   # a playing one-shot starts over
# tempo source and tempo scripts are above
$settings["P7Then0"] = "windowSlideAmount = 1"   # after a stop: play
$settings["P7Then1"] = "windowSlideAmount = 2"   # after a stop: overdub
$settings["P7Src0"] = "speedBendRange = 1"   # tempo source: first loop
$settings["P7Src1"] = "speedBendRange = 2"   # tempo source: set by hand
for ($n = 0; $n -le 15; $n++) {   # tempo = 30 + high * 16 + low, sent as two notes
  $settings["P7TH$n"] = "pitchStepRange = $($n + 1)"
  $settings["P7TL$n"] = "var t = pitchStepRange * 16`nt = t + $(14 + $n)`ntransportTempo = t"
}
for ($n = 0; $n -le 7; $n++) { $settings["P7Cut$n"] = "windowEdgeAmount = $([int][Math]::Pow(2, $n))" }
$q = 0   # what overdub waits for
foreach ($v in "off", "subcycle", "cycle", "loop") { $settings["P7Q$q"] = "quantize = `"$v`""; $q++ }
for ($t = 0; $t -lt 8; $t++) {
  for ($n = 0; $n -le 10; $n++) { Set-Binding ($t * 16 + $n) "P7Len$n" ($t + 1) 3 }
  Set-Binding ($t * 16 + 11) "P7Slip0" ($t + 1) 3
  Set-Binding ($t * 16 + 12) "P7Slip1" ($t + 1) 3
  Set-Binding ($t * 16 + 13) "P7Slip2" ($t + 1) 3
  Set-Binding $t "RestartOnce" ($t + 1) 8
  Set-Binding ($t + 8) "P7Reverse" ($t + 1) 8
  Set-Binding ($t + 16) "P7Again" ($t + 1) 8
  for ($n = 0; $n -le 2; $n++) { Set-Binding ($t * 8 + $n) "P7Type$n" ($t + 1) 9 }
  for ($n = 0; $n -le 4; $n++) { Set-Binding ($t * 8 + 3 + $n) "P7Auto$n" ($t + 1) 9 }
  for ($q = 0; $q -lt 4; $q++) { Set-Binding ($t * 4 + $q) "P7Q$q" ($t + 1) 4 }
  Set-Binding ($t * 2) "P7Then0" ($t + 1) 6
  Set-Binding ($t * 2 + 1) "P7Then1" ($t + 1) 6
  for ($n = 0; $n -le 7; $n++) { Set-Binding ($t * 8 + $n) "P7Cut$n" ($t + 1) 7 }
}
for ($n = 0; $n -le 15; $n++) {
  Set-Binding $n "P7TH$n" 1 10
  Set-Binding (16 + $n) "P7TL$n" 1 10
}
for ($t = 0; $t -lt 8; $t++) {
  Set-Binding (16 + $t * 2) "P7Src0" ($t + 1) 6
  Set-Binding (17 + $t * 2) "P7Src1" ($t + 1) 6
}
Set-Binding 64 "TransportStop"
for ($n = 65; $n -le 80; $n++) {   # bindings the board no longer uses
  $old = $base.SelectSingleNode("Binding[@trigger='note'][@value='$n'][@channel='1']")
  if ($old) { [void]$base.RemoveChild($old) }
}
$key = $base.SelectSingleNode("Binding[@trigger='key'][@value='82']")
if ($key) { $key.SetAttribute("symbol", "P7Record") }
Set-Binding 60 "SimFeedback" 0 5   # sent by the FL script
if ($NoFeedback) {
  foreach ($b in @($base.SelectNodes("Binding[@channel='5'][@value='60']"))) { [void]$base.RemoveChild($b) }
}
# left over from 7z
foreach ($b in @($base.SelectNodes("Binding[@symbol='P7Report']"))) { [void]$base.RemoveChild($b) }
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
# test switches: fewer scripts around a recording
if ($NoSettingScripts -or $PlainRecord) {
  foreach ($b in @($base.SelectNodes("Binding"))) {
    if ($b.GetAttribute("symbol") -match '^P7(Len|Slip|Q|Type|Auto)\d+$') { [void]$base.RemoveChild($b) }
  }
}
if ($PlainRecord) {   # Mobius's own Record; lengths come from the track's Record Unit
  foreach ($b in $base.SelectNodes("Binding[@symbol='P7Record']")) { $b.SetAttribute("symbol", "Record") }
}
# the old Y key tempo probe is gone
foreach ($b in @($base.SelectNodes("Binding[@symbol='P7Tempo100']"))) { [void]$base.RemoveChild($b) }
$system.Save($systemPath)

# ---------- UI: the Record button runs the script too ----------
$ui = Read-Xml $uiPath
foreach ($b in $ui.SelectNodes("/UIConfig/ButtonSet/Button[@action='Record']")) {
  $b.SetAttribute("action", "P7Record")
}
if ($PlainRecord) {
  foreach ($b in $ui.SelectNodes("/UIConfig/ButtonSet/Button[@action='P7Record']")) {
    $b.SetAttribute("action", "Record")
  }
}
$ui.Save($uiPath)

# ---------- scripts ----------
$registry = Read-Xml $registryPath
$files = $registry.SelectSingleNode("/ScriptRegistry/Machine/Files")
$sources = "SimFeedback.msl", "scripts\P7Record.msl", "scripts\P7Halve.msl",
           "scripts\P7Double.msl", "scripts\P7Undo.msl", "scripts\P7Redo.msl",
           "scripts\P7Reverse.msl", "scripts\P7Mute.msl"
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
foreach ($name in $settings.Keys) {
  $dst = Join-Path $Mobius "scripts\$name.msl"
  [IO.File]::WriteAllText($dst, "#name $name`n$($settings[$name])`n")
  if (-not $files.SelectSingleNode("File[@name='$name']")) {
    $entry = $registry.CreateElement("File")
    $entry.SetAttribute("path", $dst)
    $entry.SetAttribute("name", $name)
    $entry.SetAttribute("added", "$([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds())")
    [void]$files.AppendChild($entry)
  }
}
foreach ($e in @($files.SelectNodes("File[@name='P7Report']"))) { [void]$files.RemoveChild($e) }
foreach ($e in @($files.SelectNodes("File[@name='P7Tempo100']"))) { [void]$files.RemoveChild($e) }
Remove-Item (Join-Path $Mobius "scripts\P7Tempo100.msl") -ErrorAction SilentlyContinue
Remove-Item (Join-Path $Mobius "scripts\P7Report.msl") -ErrorAction SilentlyContinue
$registry.Save($registryPath)

& (Join-Path $PSScriptRoot "mirror_appdata.ps1") -Mobius $Mobius

if ($NoWaitForLoopFeature) { "TEST MODE: halve, undo and redo are unbound." }
if ($NoSettingScripts) { "TEST MODE: setting scripts are unbound." }
if ($PlainRecord) { "TEST MODE: plain Record, no setting scripts." }
"Done. Backup: $backup"