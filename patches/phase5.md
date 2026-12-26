# Phase 5: test with the box closed (PC bridge)

[New][`bridge/looper_bridge.ps1`]
```powershell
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
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
// Wiring: Pro Micro #1 TXO -> this RXI, common GND. LED data on pin 6.
```
```cpp
// Input data arrives over USB serial from bridge/looper_bridge.ps1. LED data on pin 6.
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
// ---------- input ----------
```
```cpp
// ---------- input ----------
void command(char c) {
  if (c == 'i') Serial.println(F("LOOPER"));  // lets the bridge find this board
  if (c != 'r') return;
  for (byte i = 0; i < 36; i++) {
    Serial.print(i); Serial.print('='); Serial.print(raw[i]); Serial.print(' ');
  }
  Serial.print(F("push=")); Serial.println(pushBits, BIN);
}

```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  while (Serial1.available()) {
    byte b = Serial1.read();
    if (at == 0) at = (b == 0xA5);
```
```cpp
  while (Serial.available()) {
    byte b = Serial.read();
    if (at == 0) { if (b == 0xA5) at = 1; else command(b); }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  Serial.begin(115200);   // USB: debug text
  Serial1.begin(57600);   // from the input board
```
```cpp
  Serial.begin(115200);   // USB: frames from the bridge, text back
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
render();  // the link is quiet right after a frame
```
```cpp
render();
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  MidiUSB.flush();

  if (Serial.read() == 'r') {  // send r in Serial Monitor for raw values
    for (byte i = 0; i < 36; i++) {
      Serial.print(i); Serial.print('='); Serial.print(raw[i]); Serial.print(' ');
    }
    Serial.print(F("push=")); Serial.println(pushBits, BIN);
  }
}
```
```cpp
  MidiUSB.flush();
}
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
State as of 25 December 2026. Read this whole file before changing anything.
```
```markdown
State as of 26 December 2026. Read this whole file before changing anything.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
controls -> Pro Micro #1 --serial 57600--> Pro Micro #2 --USB MIDI--> FL Studio + Mobius
```
```markdown
controls -> Pro Micro #1 --serial adapter--> PC bridge --USB serial--> Pro Micro #2
                                           Pro Micro #2 --USB MIDI--> FL Studio + Mobius
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `firmware/input_board/` | Pro Micro #1: scans controls |
```
```markdown
| `firmware/input_board/` | Pro Micro #1: scans controls |
| `bridge/looper_bridge.ps1` | Temporary: passes #1 data to #2 while the box is closed |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- Both new firmwares (not compiled yet) and the FL script.
```
```markdown
- Both firmwares, the bridge and the FL script.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- #1 is powered only by the serial adapter's 5 V. Never add a second 5 V source.
```
```markdown
- #1 is powered only by the serial adapter's 5 V. Never add a second 5 V source.
- The box is glued shut: no access to wires, reset or ISP pins. So keep `checkBoot()`
  on #1. A crashing sketch on #2 may need the box opened. ISP recovery needs it too.
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
- #1 to #2: `A5 5A`, 36 x uint16, uint16 push bits, sum byte. 57600.
```
```markdown
- #1 to #2 (through the bridge): `A5 5A`, 36 x uint16, uint16 push bits, sum byte.
  #1 sends at 57600. #2 also takes `i` (replies `LOOPER`) and `r` (raw values).
```

[Edit][AddAt][`PROJECT.md`][After]
```markdown
- Windows multi-client MIDI: https://blogs.windows.com/windowsexperience/2026/02/17/making-music-with-midi-just-got-a-real-boost-in-windows-11/
```
```markdown

## 13. Final phase: open the box (later, number not decided)
Goal: no program on the PC.
1. Commit to git, and check that everything works with the bridge first.
2. Unplug the hub, then open the box.
3. Wire #1 TXO to #2 RXI (pin 0), and GND to GND. Do not join VCC.
4. Keep the serial adapter connected: it powers #1 and uploads to it.
5. In `looper_brain.ino`, read frames from `Serial1` (begin at 57600) instead of
   `Serial`. Keep the `r` command on USB.
6. Update the LEDs right after a frame, as now, so no serial bytes are lost.
7. Delete `bridge/`.
8. While it is open: bring reset and the ISP pins of both boards to somewhere
   reachable, and close it with screws or clips instead of glue.
9. Optional: repair the USB port on #1.
10. Test all sticks, knobs, sliders and LEDs before closing.
```

[Delete][`patches/phase4.md`]

[End]
15 steps ok | New: 1, Delete: 1, Rename: 0, Move: 0, Duplicate: 0, AddAt: 1, ReplaceWith: 12, DeleteFrom: 0 -> 3 files written, 1 deleted

---

# Test it

Phase 4 must be applied first. Nothing needs opening.

## 1. Apply
    python .apply.py patches\phase5.md . --dry
    python .apply.py patches\phase5.md .

## 2. Input board (skip if you already uploaded `input_board.ino`)
1. Arduino IDE: **File > Open**, `firmware\input_board\input_board.ino`.
2. **Tools > Board > Looper Boards > Looper Input (serial adapter)**.
3. **Tools > Port**: COM9. Click **Upload**.

**Check:** "Uploaded and verified."

## 3. LED board
1. **Tools > Manage Libraries**: install **MIDIUSB** by Arduino.
2. **File > Open**, `firmware\looper_brain\looper_brain.ino`.
3. **Tools > Board > Arduino AVR Boards > Arduino Leonardo**.
4. **Tools > Port**: the LED board's port. Click **Upload**.
5. Close the Serial Monitor.

**Check:** green flash, then LED 1 turns purple.

## 4. Bridge
    powershell -ExecutionPolicy Bypass -File .\bridge\looper_bridge.ps1

**Check:** "Connected: ..." appears and purple goes off. Push each stick: you see
`stick N dir N press` (1 up, 2 down, 3 left, 4 right, 5 push). Press `r` in that
window for raw values. **Press Ctrl+C before any upload**, because the bridge holds
both ports.

## 5. FL Studio
1. Copy `fl\device_LooperController.py` to
   `Documents\Image-Line\FL Studio\Settings\Hardware\LooperController\`.
2. Start FL and press **F10**.
3. **Input**: click **Arduino Leonardo**, **Enable** on, **Port** 1,
   **Controller type** Looper Controller.
4. **Output**: click **Arduino Leonardo**, turn **Send master sync** on and
   "Send all notes off" off.

**Check:** move a slider and FL's hint bar reacts. A track stick plays no sound.

## 6. Mobius
On the MIDI devices page where you ticked `SimToMobius`, in the plugin columns:
input **Arduino Leonardo** with Plugin Enable, output **Arduino Leonardo** with
Plugin Enable and Plugin Export. Turn the old loopMIDI ports off.

**Check:** track 1 Up records (red ring), Up again plays (green ring).

## Tell me
Which check failed first, and what the screen showed. Autostart for the bridge can
come once this works.
