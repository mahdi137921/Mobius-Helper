param([Parameter(Mandatory)][string]$Port, [Parameter(Mandatory)][string]$App)
$ErrorActionPreference = "Stop"

function Read-Hex($path) {
  $mem = New-Object byte[] 32768
  for ($i = 0; $i -lt 32768; $i++) { $mem[$i] = 255 }
  foreach ($line in Get-Content $path) {
    if (-not $line.StartsWith(":")) { continue }
    $n = [Convert]::ToInt32($line.Substring(1, 2), 16)
    $a = [Convert]::ToInt32($line.Substring(3, 4), 16)
    if ($line.Substring(7, 2) -ne "00") { continue }
    for ($i = 0; $i -lt $n; $i++) { $mem[$a + $i] = [Convert]::ToByte($line.Substring(9 + 2 * $i, 2), 16) }
  }
  return ,$mem
}

$mem = Read-Hex (Resolve-Path $App)
for ($i = 0x7000; $i -lt 0x8000; $i++) { if ($mem[$i] -ne 255) { throw "App is too big or includes a bootloader" } }
$backup = Read-Hex (Join-Path $PSScriptRoot "flash.hex")
[Array]::Copy($backup, 0x7000, $mem, 0x7000, 0x1000)   # keep the original bootloader

$p = New-Object System.IO.Ports.SerialPort $Port, 115200
$p.DtrEnable = $true; $p.ReadTimeout = 5000; $p.NewLine = "`n"
$p.Open()
function Send($cmd) {
  $p.WriteLine($cmd)
  $r = $p.ReadLine().Trim()
  if ($r -ne "OK") { throw "Programmer said: $r" }
}
try {
  Send "E"
  for ($a = 0; $a -lt 32768; $a += 128) {
    $chunk = $mem[$a..($a + 127)]
    if (-not ($chunk | Where-Object { $_ -ne 255 })) { continue }
    Send ("P{0:X4}{1}" -f $a, (($chunk | ForEach-Object { $_.ToString("X2") }) -join ""))
  }
  Send "X"
  "Flashed and verified."
} finally { $p.Close() }