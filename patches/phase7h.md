# Phase 7h: FL follows the Mobius tempo, whole BPM (not tested)

[Edit][ReplaceWith][`mobius/SimFeedback.msl`]
```text
  MidiOut("control" 15 (trackNumber + 10) pos)
```
```text
  MidiOut("control" 15 (trackNumber + 10) pos)

  // tempo for FL, offset by 60 to fit in 0-127
  if trackNumber == 1 and syncTempo >= 60 and syncTempo <= 187 {
    MidiOut("control" 15 19 (syncTempo - 60))
  }
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
uint16_t midiIn, midiOut;  // counted for the health log
```
```cpp
uint16_t midiIn, midiOut;  // counted for the health log
byte sentTempo;            // last tempo passed to FL, and when
uint32_t tempoAt;
```

[Edit][ReplaceWith][`firmware/looper_brain/looper_brain.ino`]
```cpp
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
```
```cpp
      else if (n >= 11 && n <= 18) pos[n - 11] = v;
      // repeated every 2 s, so a restarted FL gets it too
      else if (n == 19 && (v != sentTempo || now - tempoAt > 2000)) {
        sentTempo = v; tempoAt = now; sendCC(80, v);
      }
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
def OnMidiMsg(event):
```
```python
last_tempo = None


def set_tempo(bpm):
    global last_tempo
    if bpm == last_tempo:
        return
    last_tempo = bpm
    general.processRECEvent(midi.REC_Tempo, bpm * 1000,
                            midi.REC_Control | midi.REC_UpdateControl)


def OnMidiMsg(event):
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    n = event.data1
    if n in (20, 21):
```
```python
    n = event.data1
    if n == 80:  # Mobius tempo minus 60
        event.handled = True
        set_tempo(event.data2 + 60)
    elif n in (20, 21):
```

[End]
5 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 5, DeleteFrom: 0 -> 3 files written, 0 deleted


Glad input is back. I'll make a small patch so Mobius sends its tempo and FL follows it.

Mobius can lead, with FL following its tempo. `phase7h.md` does that over the path you already have: Mobius script → board → FL script. I haven't tested it.

I wouldn't count on a plugin link: a VST normally can't change FL's tempo, and I know of no Ableton Link support in Mobius. MIDI clock is the other route, but it's the one tied to the lag last time.

## Apply (FL closed)
```powershell
python .apply.py patches\phase7h.md . --dry
python .apply.py patches\phase7h.md .
Copy-Item .\mobius\SimFeedback.msl "$env:LOCALAPPDATA\Circular Labs\Mobius\scripts\" -Force
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```
Then upload `looper_brain.ino`.

## Check
1. Start FL and open Mobius. FL should jump to the Mobius tempo (probably 90).
2. Clear all, then record a first loop **with the stick** on track 1. Both tempos should change together.
3. Restart FL. It should pick up the tempo again within a few seconds.

If check 1 fails, open **View > Script output** in FL and send me any error, plus a few log lines.

## Limits
- **Whole BPM only:** if Mobius is at 139.5, FL's metronome and delays will slowly drift from the loop. I can add decimals once this works.
- **Tempo only:** FL's metronome and Gross Beat won't necessarily start on your loop's downbeat. That needs a separate "start FL on the loop start" step.
- **Stick recording only:** the UI Record button still won't set a new tempo. The Mobius record script will fix that, along with your loop lengths.