# Phase 7f: loop lengths 1, 2, 4 ... beats only; tempo sending removed

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
byte ticks;
byte sentTempo = 255;  // last tempo passed to FL
```
```cpp
byte ticks;
// loop lengths allowed: 1, 2, 4, 8 ... beats (1/4, 1/2, 1, 2 ... 64 bars)
uint32_t loopBeat;      // Mobius beat in ms, learned from the first loop (0 = unknown)
uint32_t pressedAt[8];  // when the recording was started
uint32_t stopAt[8];     // when to send a delayed stop (0 = nothing pending)
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
      else if (n == 19 && v != sentTempo) { sentTempo = v; sendCC(80, v); }
```
```cpp
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
    if (firstRec[i] && v != M_EMPTY) tapNote(73 + i);
    firstRec[i] = false;
```
```cpp
    if (firstRec[i] && v != M_EMPTY) tapNote(73 + i);
    firstRec[i] = false;
    stopAt[i] = 0;  // recording ended some other way (mute, reset)
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  firstRec[i] = false;
  flash(i, CRGB(255, 0, 0), F_TWICE);
```
```cpp
  firstRec[i] = false;
  stopAt[i] = 0;
  flash(i, CRGB(255, 0, 0), F_TWICE);
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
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

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
  releaseNotes();
  MidiUSB.flush();
```
```cpp
  stopPending();
  releaseNotes();
  MidiUSB.flush();
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    if n == 80:  # Mobius tempo minus 60
        event.handled = True
        general.processRECEvent(midi.REC_Tempo, (event.data2 + 60) * 1000,
                                midi.REC_Control | midi.REC_UpdateControl)
    elif n in (20, 21):
```
```python
    if n in (20, 21):
```

[Edit][ReplaceWith][`mobius/SimFeedback.msl`]
```text

  // tempo for FL, sent once per run, offset by 60 to fit in 0-127
  if trackNumber == 1 and syncTempo >= 60 and syncTempo <= 187 {
    MidiOut("control" 15 19 (syncTempo - 60))
  }
```
```text
```

[End]
8 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 8, DeleteFrom: 0 -> 3 files written, 0 deleted

You're right: you gave me the list, and what I shipped allows 3, 5 and 7. I'll make the board enforce your lengths and take out the tempo sending I just added, testing the length logic first.