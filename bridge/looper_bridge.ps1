# Forwards input board (serial adapter) -> LED board (USB), only while FL Studio runs.
# Installed by install_bridge.ps1. For debugging: close FL, then run with -Test.
param([switch]$Test)
$ErrorActionPreference = "Stop"
$log = Join-Path $env:LOCALAPPDATA "LooperBridge.log"

if (-not $Test) {
  $mutex = New-Object System.Threading.Mutex($false, "LooperBridge")
  if (-not $mutex.WaitOne(0)) { exit }
  Set-Content $log "started $(Get-Date)"
}

# a failed log write must never break the connection
function Write-Log($line) { try { Add-Content $log $line } catch {} }

$script:lastSaid = ""
function Say($text) {
  if ($text -eq $script:lastSaid) { return }
  $script:lastSaid = $text
  Write-Host $text
  if (-not $Test) { Write-Log "$(Get-Date -Format T) $text" }
}

function Test-Wanted { $Test -or [bool](Get-Process -Name FL64 -ErrorAction SilentlyContinue) }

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
  if (-not (Test-Wanted)) { Say "Waiting for FL Studio"; Start-Sleep -Seconds 2; continue }
  $in = $null; $out = $null
  try {
    $out = Find-Brain
    if (-not $out) { throw "LED board not found" }
    $in = Find-Input
    if (-not $in) { throw "input board not found" }
    Say "Connected: input $($in.PortName), LED board $($out.PortName)"
    if ($Test) { Write-Host "r = raw values, Ctrl+C = stop" }
    $in.DiscardInBuffer()
    $last = [DateTime]::Now
    $checked = $last; $rx = 0; $slow = 0
    while ($true) {
      $now = [DateTime]::Now
      $b = Read-Bytes $in
      if ($b.Length) {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $out.Write($b, 0, $b.Length); $last = $now
        $rx += $b.Length; $slow = [Math]::Max($slow, $sw.ElapsedMilliseconds)
      }
      elseif (($now - $last).TotalSeconds -gt 2) { throw "no data from the input board" }
      if ($out.BytesToRead) {
        $text = $out.ReadExisting()
        if ($Test) { Write-Host -NoNewline $text }
        else { Write-Log $text.TrimEnd() }
      }
      if ($Test -and [Console]::KeyAvailable -and [Console]::ReadKey($true).KeyChar -eq 'r') { $out.Write("r") }
      if (($now - $checked).TotalSeconds -gt 1) {
        $checked = $now
        if (-not $Test) { Write-Log "$(Get-Date -Format T) inputBytes=$rx slowestWrite=$slow ms" }
        $rx = 0; $slow = 0
        if (-not (Test-Wanted)) { break }
      }
      Start-Sleep -Milliseconds 2
    }
  } catch {
    Say "Not connected: $($_.Exception.Message)"
  } finally {
    foreach ($p in $in, $out) { if ($p) { try { $p.Close() } catch {} } }
  }
  Start-Sleep -Seconds 2
}