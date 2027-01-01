# Builds and uploads a sketch with arduino-cli.
#   upload.ps1 brain           = LED board (USB)
#   upload.ps1 brain -Replug   = LED board, when it refuses to restart by itself
#   upload.ps1 input           = input board (serial adapter, through flash_serial.ps1)
param(
  [Parameter(Mandatory)][ValidateSet("brain", "input")][string]$Board,
  [string]$Port,
  [switch]$CompileOnly,
  [switch]$Replug)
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

function Get-Ports { @([System.IO.Ports.SerialPort]::GetPortNames()) }

function Wait-NewPort($before, $ms) {
  $end = (Get-Date).AddMilliseconds($ms)
  while ((Get-Date) -lt $end) {
    $new = @(Get-Ports | Where-Object { $before -notcontains $_ })
    if ($new.Count) { return $new[0] }
    Start-Sleep -Milliseconds 50
  }
}

function Find-Port {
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
  return $found[0]
}

if ($Board -eq "input") {
  $p = Find-Port
  "Uploading $name to $p"
  & (Join-Path $PSScriptRoot "flash_serial.ps1") -Port $p -App (Join-Path $out "$name.ino.hex")
  exit
}

$avrdude = Get-ChildItem "$env:LOCALAPPDATA\Arduino15\packages\arduino\tools\avrdude" -Recurse -Filter avrdude.exe |
  Select-Object -Last 1
if (-not $avrdude) { throw "avrdude.exe not found. Nothing uploaded." }
$conf = Join-Path $avrdude.Directory.Parent.FullName "etc\avrdude.conf"
$hex = Join-Path $out "$name.ino.hex"

if ($Replug) {
  Read-Host "Unplug the box's USB cable, then press Enter"
  $without = Get-Ports
  "Now plug it in (60 s)..."
  $p = Wait-NewPort $without 60000
  if (-not $p) { throw "No board appeared. Nothing uploaded." }
} else {
  $p = Find-Port
}
$before = Get-Ports
$boot = $null

function Open-Touch($baud, $text) {
  for ($try = 0; $try -lt 20; $try++) {
    try {
      $s = New-Object System.IO.Ports.SerialPort $p, $baud
      $s.DtrEnable = $true
      $s.Open()
      if ($text) { $s.Write($text); Start-Sleep -Milliseconds 100 }
      else { $s.DtrEnable = $false }
      $s.Close()
      return
    } catch { Start-Sleep -Milliseconds 50 }
  }
}

if (-not $Replug) {   # new firmware restarts itself on request
  Open-Touch 115200 "BOOT!"
  $boot = Wait-NewPort $before 2500
}
if (-not $boot) {     # old firmware: the usual 1200 baud touch
  Open-Touch 1200 $null
  $boot = Wait-NewPort $before 4000
}
if (-not $boot) {
  throw "The board did not enter its bootloader. Nothing was changed. Try: upload.ps1 brain -Replug"
}
"Bootloader on $boot. Do not unplug."
Start-Sleep -Milliseconds 300
& $avrdude.FullName -C $conf -patmega32u4 -cavr109 -P $boot -b57600 -D "-Uflash:w:${hex}:i"
if ($LASTEXITCODE) { throw "Upload failed" }
"Uploaded."