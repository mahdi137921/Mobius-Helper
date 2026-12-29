# Phase 7i: trace each hop; logging can no longer drop the connection (not tested)

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
$script:lastSaid = ""
```
```powershell
# a failed log write must never break the connection
function Write-Log($line) { try { Add-Content $log $line } catch {} }

$script:lastSaid = ""
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
  if (-not $Test) { Add-Content $log "$(Get-Date -Format T) $text" }
```
```powershell
  if (-not $Test) { Write-Log "$(Get-Date -Format T) $text" }
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
        else { Add-Content $log $text.TrimEnd() }
```
```powershell
        else { Write-Log $text.TrimEnd() }
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
        if (-not $Test) { Add-Content $log "$(Get-Date -Format T) inputBytes=$rx slowestWrite=$slow ms" }
```
```powershell
        if (-not $Test) { Write-Log "$(Get-Date -Format T) inputBytes=$rx slowestWrite=$slow ms" }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    Serial.print(F(" worstLoopMs=")); Serial.println(worst);
```
```cpp
    Serial.print(F(" worstLoopMs=")); Serial.print(worst);
    Serial.print(F(" tempoFromMobius=")); Serial.println(tempoAt ? sentTempo + 60 : 0);
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    n = event.data1
    if n == 80:  # Mobius tempo minus 60
```
```python
    n = event.data1
    print("cc", n, event.data2)
    if n == 80:  # Mobius tempo minus 60
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    last_tempo = bpm
```
```python
    last_tempo = bpm
    print("set tempo", bpm)
```

[End]
7 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 7, DeleteFrom: 0 -> 3 files written, 0 deleted


FL loading the script without errors doesn't show that messages are getting through, so I'll add tracing at each hop. It also fixes a weak spot in my logging: a failed log write could drop the bridge's connection.

`phase7i.md` adds the tracing. Apply it with FL closed:

```powershell
python .apply.py patches\phase7i.md . --dry
python .apply.py patches\phase7i.md .
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

Upload `looper_brain.ino`, start FL, open **View > Script output**, and tail the log as before.

## Capture these two moments
1. **Disconnect:** move one knob once. Copy the Script output and the log from a few seconds before to about 5 seconds after.
2. **Tempo:** set Mobius to 100, wait 5 seconds, and copy both again.

## How to read it

| What you see | Where it breaks |
|---|---|
| Log says `Not connected: ...` | The bridge; the message says why |
| `up=` drops back near 0 | The LED board rebooted |
| `midiOut` rises, but FL prints no `cc` | Between the board and FL (USB MIDI or FL's port) |
| `tempoFromMobius=0` | Mobius's script isn't reaching the board |
| `tempoFromMobius=100`, no `cc 80` in FL | Between the board and FL |
| FL prints `set tempo 100`, tempo unchanged | FL's tempo command in my script |

For the **lag after recording**, also send `tracelog.txt` from `%LOCALAPPDATA%\Circular Labs\Mobius`, copied after you close FL.

If you need a working setup right now, the last patch is the first suspect, since input worked before it. To undo it, restore the files from your last commit (if you committed after `phase7g.md`), then re-upload the board and rerun the bridge installer. The `SimFeedback.msl` you copied into Mobius can stay, because the older board code ignores the tempo message.