# Mirrors the Mobius AppData folder into the repo's MobiusAppDataFolderMirror, excluding Backups, .git, and .gitignore.
param(
  [string]$Mobius = (Join-Path $env:LOCALAPPDATA "Circular Labs\Mobius"),
  [string]$Destination = (Join-Path $PSScriptRoot "..\MobiusAppDataFolderMirror")
)
$ErrorActionPreference = "Stop"

$backupDir = Join-Path $Mobius "Backups"
$gitDir = Join-Path $Mobius ".git"
New-Item -ItemType Directory -Force $Destination | Out-Null

# robocopy exits with 0-7 for success (including files copied/deleted), >=8 on failure
robocopy $Mobius $Destination /MIR /XD $backupDir $gitDir /XF .gitignore /NFL /NDL /NJH /NJS | Out-Null
if ($LASTEXITCODE -ge 8) { throw "Robocopy failed with exit code $LASTEXITCODE" }

"Mirrored $Mobius -> $Destination"
