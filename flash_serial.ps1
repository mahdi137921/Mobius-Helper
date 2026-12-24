# Upload an app to the input board through the USB-to-serial adapter.
param([Parameter(Mandatory)][string]$Port, [Parameter(Mandatory)][string]$App)
$ErrorActionPreference = "Stop"
$mem = New-Object byte[] 32768
for ($i = 0; $i -lt 32768; $i++) { $mem[$i] = 255 }
$top = 0
foreach ($line in Get-Content $App) {
  if (-not $line.StartsWith(":") -or $line.Substring(7, 2) -ne "00") { continue }
  $n = [Convert]::ToInt32($line.Substring(1, 2), 16)
  $a = [Convert]::ToInt32($line.Substring(3, 4), 16)
  if ($a + $n -gt 0x7000) { throw "Use the plain .ino.hex, not with_bootloader" }
  for ($i = 0; $i -lt $n; $i++) { $mem[$a + $i] = [Convert]::ToByte($line.Substring(9 + 2 * $i, 2), 16) }
  $top = [Math]::Max($top, $a + $n)
}
$p = New-Object System.IO.Ports.SerialPort $Port, 57600
$p.ReadTimeout = 300
$p.Open()
function Ask([byte[]]$bytes) {
  $p.Write($bytes, 0, $bytes.Length)
  if ($p.ReadByte() -ne [int][char]'K') { throw "Board rejected the data" }
}
function Page($addr, [byte[]]$data) {
  $hi = $addr -shr 8; $lo = $addr -band 255
  $sum = $hi + $lo
  foreach ($b in $data) { $sum += $b }
  Ask ([byte[]](@([int][char]'P', $hi, $lo) + $data + @($sum % 256)))
}
try {
  "Waiting for the board (if nothing happens, unplug and replug the adapter)..."
  $found = $false
  for ($t = 0; $t -lt 60 -and -not $found; $t++) {
    try {
      $p.Write("BOOT!"); Start-Sleep -Milliseconds 100
      $p.DiscardInBuffer(); $p.Write("S")
      $found = $p.ReadByte() -eq [int][char]'K'
    } catch [System.TimeoutException] {}
  }
  if (-not $found) { throw "No answer from the bootloader" }
  Start-Sleep -Milliseconds 200; $p.DiscardInBuffer()
  $p.ReadTimeout = 3000
  $blank = [byte[]](,255 * 128)
  Page 0 $blank                       # page 0 goes last, so a failed upload stays safe
  for ($a = 128; $a -lt $top; $a += 128) { Page $a $mem[$a..($a + 127)] }
  Page 0 $mem[0..127]
  Ask ([byte[]]@([int][char]'X'))
  "Uploaded and verified."
} finally { $p.Close() }