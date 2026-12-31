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