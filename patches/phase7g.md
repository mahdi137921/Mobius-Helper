# Phase 7g: health log, MIDI flood guard, no length rounding on the board (not tested)

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
byte ticks;
// loop lengths allowed: 1, 2, 4, 8 ... beats (1/4, 1/2, 1, 2 ... 64 bars)
uint32_t loopBeat;      // Mobius beat in ms, learned from the first loop (0 = unknown)
uint32_t pressedAt[8];  // when the recording was started
uint32_t stopAt[8];     // when to send a delayed stop (0 = nothing pending)
```
```cpp
byte ticks;
uint16_t midiIn, midiOut;  // counted for the health log
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
void sendCC(byte n, byte v) { MidiUSB.sendMIDI({0x0B, 0xB1, n, v}); }  // channel 2

void tapNote(byte n) {  // channel 1, note off 50 ms later
  MidiUSB.sendMIDI({0x09, 0x90, n, 127});
```
```cpp
void sendCC(byte n, byte v) { midiOut++; MidiUSB.sendMIDI({0x0B, 0xB1, n, v}); }  // channel 2

void tapNote(byte n) {  // channel 1, note off 50 ms later
  midiOut++;
  MidiUSB.sendMIDI({0x09, 0x90, n, 127});
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    firstRec[i] = false;
    stopAt[i] = 0;  // recording ended some other way (mute, reset)
```
```cpp
    firstRec[i] = false;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  for (;;) {
    midiEventPacket_t p = MidiUSB.read();
    if (!p.header) return;
```
```cpp
  for (byte k = 0; k < 64; k++) {  // a MIDI flood must not freeze the sticks
    midiEventPacket_t p = MidiUSB.read();
    if (!p.header) return;
    midiIn++;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  stopAt[i] = 0;
  flash(i, CRGB(255, 0, 0), F_TWICE);
```
```cpp
  flash(i, CRGB(255, 0, 0), F_TWICE);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
// Mobius ends a recording on the first whole beat (counted from its start)
// after the stop note, so a late enough stop note picks the length.
void stopPending() {
  for (byte i = 0; i < 8; i++) {
    if (stopAt[i] && (int32_t)(millis() - stopAt[i]) >= 0) {
      stopAt[i] = 0;
      tapNote(i * 8 + N_REC);
    }
  }
}

void trackUp(byte i) {
  bool record = mode[i] == M_EMPTY || mode[i] == M_REC || mode[i] == M_WAIT;
  if (!record) {
    tapNote(i * 8 + N_DUB);
    return;
  }
  uint32_t now = millis();
  if (mode[i] == M_EMPTY) {  // start; first loop = tracks 1-7 hold nothing else
    firstRec[i] = i < 7;
    for (byte t = 0; t < 7; t++)
      if (t != i && mode[t] != M_EMPTY) firstRec[i] = false;
    pressedAt[i] = now;
    stopAt[i] = 0;
    tapNote(firstRec[i] ? 65 + i : i * 8 + N_REC);
    return;
  }
  if (stopAt[i]) return;  // already waiting for the right length
  uint32_t elapsed = now - pressedAt[i];
  if (firstRec[i]) {  // learn the beat, same 80-160 BPM range as Mobius
    uint32_t beat = elapsed;
    while (beat > 750) beat /= 2;
    while (beat && beat < 375) beat *= 2;
    loopBeat = beat;
    tapNote(65 + i);
  } else if (i < 7 && loopBeat && pressedAt[i]) {
    uint32_t n = 1;
    while (n * loopBeat < elapsed) n *= 2;  // round up: 3 -> 4, 7 -> 8
    stopAt[i] = pressedAt[i] + n * loopBeat - loopBeat / 2;
  } else {
    tapNote(i * 8 + N_REC);  // track 8 is free length
  }
}
```
```cpp
// Loop lengths are Mobius's job; the board only says which button was used.
void trackUp(byte i) {
  if (mode[i] == M_EMPTY) {  // first loop = tracks 1-7 hold nothing else
    firstRec[i] = i < 7;
    for (byte t = 0; t < 7; t++)
      if (t != i && mode[t] != M_EMPTY) firstRec[i] = false;
  }
  bool record = mode[i] == M_EMPTY || mode[i] == M_REC || mode[i] == M_WAIT;
  tapNote(!record ? i * 8 + N_DUB : firstRec[i] ? 65 + i : i * 8 + N_REC);
}
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  stopPending();
  releaseNotes();
  MidiUSB.flush();
```
```cpp
  releaseNotes();
  MidiUSB.flush();

  // health line for the bridge log, once a second
  static uint32_t prev, statAt;
  static uint16_t worst;
  uint32_t now = millis();
  if (now - prev > worst) worst = now - prev;
  prev = now;
  if (now - statAt >= 1000) {
    statAt = now;
    Serial.print(F("# up=")); Serial.print(now / 1000);
    Serial.print(F(" midiIn=")); Serial.print(midiIn);
    Serial.print(F(" midiOut=")); Serial.print(midiOut);
    Serial.print(F(" worstLoopMs=")); Serial.println(worst);
    worst = midiIn = midiOut = 0;
  }
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
    $checked = $last
```
```powershell
    $checked = $last; $rx = 0; $slow = 0
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
      if ($b.Length) { $out.Write($b, 0, $b.Length); $last = $now }
```
```powershell
      if ($b.Length) {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $out.Write($b, 0, $b.Length); $last = $now
        $rx += $b.Length; $slow = [Math]::Max($slow, $sw.ElapsedMilliseconds)
      }
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
        if ($Test) { Write-Host -NoNewline $text }
```
```powershell
        if ($Test) { Write-Host -NoNewline $text }
        else { Add-Content $log $text.TrimEnd() }
```

[Edit][ReplaceWith][`bridge/looper_bridge.ps1`]
```powershell
        $checked = $now
```
```powershell
        $checked = $now
        if (-not $Test) { Add-Content $log "$(Get-Date -Format T) inputBytes=$rx slowestWrite=$slow ms" }
        $rx = 0; $slow = 0
```

[End]
11 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 11, DeleteFrom: 0 -> 2 files written, 0 deleted


I've read the files. Before writing the Mobius length script, I'm checking the MSL `wait` syntax so I don't guess it.

Writing the patch now: it adds health logging, fixes one firmware hang risk and takes length rounding off the board.

`phase7g.md` should show **where input stops**. I haven't compiled or tested it, and reading the code didn't show me the cause. The last patch only changed record-stop timing and tempo sending, so I can't see how it would break your knobs.

**What the patch does**
- **Health log:** the bridge and board record what's happening every second.
- **Hang fix:** a flood of incoming MIDI could freeze the board's sticks. It now can't.
- **Length rounding:** removed from the board. Until the Mobius script exists, loops after the first can end on any beat.

## Apply (FL closed)
```powershell
python .apply.py patches\phase7g.md . --dry
python .apply.py patches\phase7g.md .
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```
Upload `looper_brain.ino` (Arduino Leonardo). Then watch the log in PowerShell:
```powershell
Get-Content "$env:LOCALAPPDATA\LooperBridge.log" -Wait -Tail 10
```

## Test in this order
First, in FL press **F10** and check **External clock sync** is **none**. If it's still set to the Arduino, FL is waiting for a clock the board no longer sends.

1. FL **without Mobius**: move one knob, then push one stick.
2. Add Mobius and repeat.
3. Record with the Mobius UI button.

| Log shows | It points to |
|---|---|
| `Not connected: ...` | The message names the failing part |
| `inputBytes=0` | Input board or serial adapter |
| Large `slowestWrite` or `worstLoopMs` (hundreds) when you move a knob | The board is stuck sending MIDI, so nothing is reading it |
| `midiIn` in the thousands | A MIDI loop |
| `up=` restarts near 0 | The LED board is rebooting |
| All normal, but FL ignores the knob | FL side: check **View > Script output** for errors |

If FL still glitches on record with the bridge removed (`install_bridge.ps1 -Uninstall`) and the board unplugged, the controller isn't the cause. Then try turning **Make bridged** off for Mobius.

## Tempo
A Mobius UI record not setting the tempo is expected: only a stick press on the board asks for that. FL also no longer follows, because the last patch removed tempo sending.

## Next
Send me the log lines from whichever test fails. Once input is stable:
1. A Mobius script for the 1/8 to 64 bar lengths and first-loop tempo, so sticks and UI can both call it. I haven't confirmed the script commands for waiting until a given length, so I didn't ship a guess.
2. SuperConfig and the Patcher work.