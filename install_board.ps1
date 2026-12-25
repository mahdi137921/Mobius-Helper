# Adds the "Looper Input" board to Arduino IDE. Run again if flash_serial.ps1 changes.
param([string]$Sketchbook = (Join-Path ([Environment]::GetFolderPath("MyDocuments")) "Arduino"))
$ErrorActionPreference = "Stop"
$dst = Join-Path $Sketchbook "hardware\looper\avr"
New-Item -ItemType Directory -Force $dst | Out-Null
Copy-Item "$PSScriptRoot\arduino\hardware\looper\avr\*", "$PSScriptRoot\flash_serial.ps1" $dst -Force
"Installed to $dst. Restart Arduino IDE."