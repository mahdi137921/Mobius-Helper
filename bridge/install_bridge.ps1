# Run once: starts the bridge hidden at every login and copies the FL script.
# Run again if you move the project folder. -Uninstall removes the autostart.
param([switch]$Uninstall)
$ErrorActionPreference = "Stop"
$lnk = Join-Path ([Environment]::GetFolderPath("Startup")) "LooperBridge.lnk"

Get-CimInstance Win32_Process -Filter "Name='powershell.exe'" |
  Where-Object { $_.ProcessId -ne $PID -and $_.CommandLine -like '*-File*looper_bridge.ps1*' } |
  ForEach-Object { Stop-Process -Id $_.ProcessId -Force }

if ($Uninstall) {
  if (Test-Path $lnk) { Remove-Item $lnk }
  "Removed."
  exit
}

$fl = Join-Path ([Environment]::GetFolderPath("MyDocuments")) "Image-Line\FL Studio\Settings\Hardware\LooperController"
New-Item -ItemType Directory -Force $fl | Out-Null
Copy-Item (Join-Path $PSScriptRoot "..\fl\device_LooperController.py") $fl -Force

$script = Join-Path $PSScriptRoot "looper_bridge.ps1"
$runArgs = "--headless powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$script`""
$s = (New-Object -ComObject WScript.Shell).CreateShortcut($lnk)
$s.TargetPath = "$env:SystemRoot\System32\conhost.exe"
$s.Arguments = $runArgs
$s.Save()
Start-Process "$env:SystemRoot\System32\conhost.exe" -ArgumentList $runArgs
"Installed. FL script copied to $fl"