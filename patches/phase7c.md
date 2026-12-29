# Phase 7c: first loop sets the tempo, board forwards the clock to FL (not tested)

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
bool fxSend[8], startMuted[8];
```
```cpp
bool fxSend[8], startMuted[8], firstRec[8];
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
uint16_t offAt[65];  // 64 = transport stop
```
```cpp
uint16_t offAt[81];  // 64 transport stop, 65-72 first record, 73-80 make master
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  for (byte n = 0; n < 65; n++) {
```
```cpp
  for (byte n = 0; n < 81; n++) {
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  // Mobius keeps the mute itself; the flag only drives the dim blue ring
  if (mode[i] == M_REC && v != M_REC) startMuted[i] = false;
```
```cpp
  // Mobius keeps the mute itself; the flag only drives the dim blue ring
  if (mode[i] == M_REC && v != M_REC) {
    startMuted[i] = false;
    // the first loop has ended: its length becomes the tempo
    if (firstRec[i] && v != M_EMPTY) tapNote(73 + i);
    firstRec[i] = false;
  }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    uint32_t now = millis();
    if (p.byte1 == 0xFA) ticks = 0;
```
```cpp
    uint32_t now = millis();
    // pass Mobius clock, start, continue and stop on to FL
    // (FL must NOT send master sync to this board, or the clock loops)
    if (p.byte1 == 0xF8 || (p.byte1 >= 0xFA && p.byte1 <= 0xFC)) {
      MidiUSB.sendMIDI({0x0F, p.byte1, 0, 0});
      MidiUSB.flush();
    }
    if (p.byte1 == 0xFA) ticks = 0;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  startMuted[i] = false;
  flash(i, CRGB(255, 0, 0), F_TWICE);
```
```cpp
  startMuted[i] = false;
  firstRec[i] = false;
  flash(i, CRGB(255, 0, 0), F_TWICE);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
void trackUp(byte i) {
  bool record = mode[i] == M_EMPTY || mode[i] == M_REC || mode[i] == M_WAIT;
  tapNote(i * 8 + (record ? N_REC : N_DUB));
}
```
```cpp
void trackUp(byte i) {
  bool record = mode[i] == M_EMPTY || mode[i] == M_REC || mode[i] == M_WAIT;
  if (!record) {
    tapNote(i * 8 + N_DUB);
    return;
  }
  if (mode[i] == M_EMPTY) {  // first loop = tracks 1-7 hold nothing else
    firstRec[i] = i < 7;
    for (byte t = 0; t < 7; t++)
      if (t != i && mode[t] != M_EMPTY) firstRec[i] = false;
  }
  tapNote(firstRec[i] ? 65 + i : i * 8 + N_REC);
}
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
  Set-Value $set "masterRequest" "true" "bool"             # first loop sets the tempo
```
```powershell
  Set-Value $set "masterRequest" "false" "bool"            # the board picks the master
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
Set-Binding 64 "TransportStop"
```
```powershell
Set-Binding 64 "TransportStop"
function Set-Arguments($note, $text) {
  $base.SelectSingleNode("Binding[@trigger='note'][@value='$note'][@channel='1']").SetAttribute("arguments", $text)
}
for ($t = 0; $t -lt 8; $t++) {
  Set-Binding (65 + $t) "Record" ($t + 1)            # free length record
  Set-Arguments (65 + $t) "recordUnit none"
  Set-Binding (73 + $t) "TransportMaster" ($t + 1)   # this loop sets the tempo
  Set-Arguments (73 + $t) "$($t + 1)"
}
```

[End]
9 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 9, DeleteFrom: 0 -> 2 files written, 0 deleted

I'll work out why track 1 sets no tempo and how to get Mobius's clock into FL.

Your bridge idea is a good one, and `phase7c.md` does it. **I haven't compiled or tested it.**

**Tempo:** I relied on a "master request" setting, and it didn't make your first track the master. Track 1 was just following the transport's existing tempo, which is why its end waited for a beat. Now the board does it explicitly:

1. When tracks 1–7 are all empty, the first recording is free length, so it ends when you push.
2. The board then tells Mobius to [make that track the transport master](https://mobius-looper.github.io/doc-main/transport/transport-master/index.html), so its length becomes the tempo.

**FL:** the board now passes Mobius's clock, start and stop back to FL. loopMIDI is no longer needed.

## 1. Apply (FL closed)
Save the file as `patches\phase7c.md`, then in PowerShell in the project folder:

```powershell
python .apply.py patches\phase7c.md . --dry
python .apply.py patches\phase7c.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

Then upload `firmware\looper_brain\looper_brain.ino` again (board: Arduino Leonardo).

## 2. Change FL and Mobius
Do the first step **before recording anything**, or the clock will loop between FL and the board.

1. Start FL and press **F10**. In the **Output** list, click **Arduino Leonardo** and turn **Send master sync off**.
2. In the same window, under **External sync**, set **External clock sync** to **Arduino Leonardo**.
3. In the **Input** list, check that Arduino Leonardo is still enabled with type **Looper Controller**.
4. Open Mobius, go to **Configuration > MIDI Devices > Output Devices**, and untick **Plugin Enable** for `MobiusClock`. Leave the Arduino ticked.

## 3. Check, one at a time
1. Hold Down 2 s, then record about 4 seconds on track 1. **Check:** it ends the moment you push Up, and Mobius shows a new tempo.
2. **Check:** FL's tempo changes to the same value.
3. Record track 2. **Check:** it lines up with track 1 in whole bars.
4. Hold Down 2 s, then record a clearly longer or shorter loop on track 1. **Check:** both tempos change again.
5. Clear all, record on track 8 first, then track 1. **Check:** track 1 still sets the tempo.

If check 1 fails, tell me whether the end was instant and what tempo Mobius showed. If only check 2 fails, tell me whether the ring pulse matches the Mobius tempo. That shows whether the clock is reaching the board.

If the tempo comes out at exactly double or half what you'd expect, tell me the loop length and the number shown. We can then narrow Mobius's tempo range.