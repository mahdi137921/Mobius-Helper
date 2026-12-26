# Forwards input board (serial adapter) -> LED board (USB). Ctrl+C to stop.
# Finds both ports by what they say, and reconnects by itself.
$ErrorActionPreference = "Stop"

function Open-Port($name, $baud, $dtr) {
  $p = New-Object System.IO.Ports.SerialPort $name, $baud
  $p.DtrEnable = $dtr; $p.ReadTimeout = 300; $p.WriteTimeout = 500
  $p.Open()
  return $p
}

function Read-Bytes($p) {
  $b = New-Object byte[] $p.BytesToRead
  if ($b.Length) { [void]$p.Read($b, 0, $b.Length) }
  return ,$b
}

function Test-Frame($b) {
  for ($i = 0; $i + 76 -lt $b.Length; $i++) {
    if ($b[$i] -ne 0xA5 -or $b[$i + 1] -ne 0x5A) { continue }
    $sum = 0
    for ($j = 2; $j -lt 76; $j++) { $sum += $b[$i + $j] }
    if (($sum % 256) -eq $b[$i + 76]) { return $true }
  }
  return $false
}

function Find-Brain {
  foreach ($n in [System.IO.Ports.SerialPort]::GetPortNames()) {
    $p = $null
    try {
      $p = Open-Port $n 115200 $true
      $p.DiscardInBuffer()
      $p.Write("i" * 80)
      Start-Sleep -Milliseconds 300
      if ($p.ReadExisting().Contains("LOOPER")) {
        Start-Sleep -Milliseconds 200
        $p.DiscardInBuffer()
        return $p
      }
      $p.Close()
    } catch { if ($p) { try { $p.Close() } catch {} } }
  }
}

function Find-Input {
  foreach ($n in [System.IO.Ports.SerialPort]::GetPortNames()) {
    $p = $null
    try {
      $p = Open-Port $n 57600 $false
      Start-Sleep -Milliseconds 300
      if (Test-Frame (Read-Bytes $p)) { return $p }
      $p.Close()
    } catch { if ($p) { try { $p.Close() } catch {} } }
  }
}

while ($true) {
  $in = $null; $out = $null
  try {
    "Searching..."
    $out = Find-Brain
    if (-not $out) { throw "LED board not found" }
    $in = Find-Input
    if (-not $in) { throw "input board not found" }
    "Connected: input $($in.PortName), LED board $($out.PortName). r = raw values, Ctrl+C = stop."
    $in.DiscardInBuffer()
    $last = [DateTime]::Now
    while ($true) {
      $b = Read-Bytes $in
      if ($b.Length) { $out.Write($b, 0, $b.Length); $last = [DateTime]::Now }
      elseif (([DateTime]::Now - $last).TotalSeconds -gt 2) { throw "no data from the input board" }
      if ($out.BytesToRead) { Write-Host -NoNewline $out.ReadExisting() }
      if ([Console]::KeyAvailable -and [Console]::ReadKey($true).KeyChar -eq 'r') { $out.Write("r") }
      Start-Sleep -Milliseconds 2
    }
  } catch {
    "Not connected: $($_.Exception.Message)"
  } finally {
    foreach ($p in $in, $out) { if ($p) { try { $p.Close() } catch {} } }
  }
  Start-Sleep -Seconds 2
}