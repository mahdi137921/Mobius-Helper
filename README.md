# 🎛️ DIY Looper Station

An RC-505-style looper: **8 tracks**, mic and track effects, **42 RGB LEDs**.
Mobius does the looping inside FL Studio. **Mobius leads the tempo, FL follows.**

```
[BIG KNOB L]                                              [BIG KNOB R]
 (MIC STICK) [knob][knob][knob]          [knob][knob][knob] (BUS STICK)
   slider   slider   slider   slider   slider   slider   slider   slider
   ring     ring     ring     ring     ring     ring     ring     ring
   stick 1  stick 2  stick 3  stick 4  stick 5  stick 6  stick 7  stick 8
```

---

## 1. 🔧 First-time setup

### You need
- Windows 11 (24H2 or later), so FL Studio and Mobius can share one MIDI device
- FL Studio, Mobius 3 **build 47**
- Python, `arduino-cli`, the Arduino AVR core, libraries **FastLED** and **MIDIUSB**
- The box connected by USB, plus its serial adapter

> ⚠️ The box is glued shut. Upload only with `upload.ps1`, and only after a
> successful compile. Never add a second 5 V source.

### Install (FL Studio closed, PowerShell in the project folder)
```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

### In FL Studio
1. Press **F10** (MIDI settings).
   - Input **Arduino Leonardo**: controller type **Looper Controller**.
   - Output **Arduino Leonardo**: **Send master sync** on.
   - **External clock sync**: none.
2. Keep a **MIDI Out** channel in the Channel rack named exactly
   `Mobius Trigger` (port 10, into Mobius). It refreshes the LEDs.
3. In Mobius, **Configuration > Plugin Ports**: 1 input, 8 outputs.
4. Press **F9** (mixer) and route:

| Insert | Name | Sends to |
|---|---|---|
| 1-8 | Track 1-8 | 10 and 11 |
| 9 | Mobius | Tracks |
| 10 | Track In | 15 |
| 11 | Track FX In | 12 |
| 12-14 | Track FX 1-3 | next one, 14 to 15 |
| 15 | Track Out (**Bus Level**) | Master |
| 16 | Mic | 17 |
| 17 | Mic In | 18 |
| 18-20 | Mic FX 1-3 | next one, 20 to 21 |
| 21 | Mic Out | Master and Mobius |

---

## 2. 🎵 Normal mode

### Track sticks (1-8)
| Gesture | Normal track | One-shot track |
|---|---|---|
| **Up** (fires at half travel) | Record → stop → overdub on/off | Record → stop → play once. While playing: restart |
| **Down** | Mute / unmute. Empty: arm a muted record | Stop |
| **Left / Right** | Undo / redo | Same |
| **Hold Left / Right** | Halve / double | Same |
| **Push** | Effects on / off | Same |
| **Hold Push** | Track config mode | Same |
| **Hold Down** | Clear this track | Same |
| **Keep holding Down** | Clear all | Same |

The first loop sets the tempo. Later lengths round **up** to 1/8, 1/4, 1/2,
1, 2, 4 ... bars. Press Up again while it rounds up to swap overdub/play.

### Big sticks
| Gesture | Mic stick (left) | Bus stick (right) |
|---|---|---|
| **Left / Right** | Mic FX 1-3 | Track FX 1-3, then Track Bus |
| **Up / Down** | Plugin in that insert | Plugin (on Track Bus: setting) |
| **Push** | Mic config | FX / Bus config |
| **Hold Left** | Selected parameter → default | Same |
| **Hold Right** | → value from when you last left config | Same |
| **Hold Up / Down** | - | Start all / stop all |

Big knobs change the selected effect parameter (right knob on Track Bus: the
bus setting). An effect's *default* is its value when FL loaded the script.

---

## 3. ⚙️ Config modes

### Track config (hold Push on a track stick)
Up / Down picks the parameter for all rings. Left / Right changes that track.
Hold Up / Down jumps between groups. **Hold Left** = default, **Hold Right** =
value from when you entered. **Push a track stick** to leave.

| Group | Parameter | Values (default first) | Colour | Note |
|---|---|---|---|---|
| Play | One-shot | Off, On (track 7: On) | White | Empty track only |
| Play | Reverse | Off, On | Purple | Needs a loop |
| Record | Auto record | Off, 1-4 | Red | |
| Record | Start | Beat, Bar | Orange | First loop ignores it |
| Record | Length | Auto, 1/8 ... 32 | Value colour | Not with auto record |
| Time | Grid | Loop, Off, Subcycle, Cycle | Value colour | Overdub only |
| Time | Sync | Grid, Free (track 8: Free) | Green | Empty track only |

### Mic and effect config (push a big stick)
| Gesture | Result |
|---|---|
| Up / Down | Pick a parameter |
| Big knob | Change it |
| Left / Right | Plugin on / off |
| Hold Left / Right | Default / value from when you entered |
| Push the same stick | Leave |

### Track Bus (right stick, 4th slot)
Push for config, then Left / Right changes the value. The **right big knob**
works with or without config.

| Setting | Values | Colour |
|---|---|---|
| After record | Play, Overdub | Yellow |
| Free Start | Off, On | Orange |
| Ghost record | Off, On | Blue |
| Metronome | Off, On | Red |
| Level (insert 15) | 0 to 0 dB | Green |
| FX quantize | Off, On | Purple |
| Grid of all tracks | Off, Subcycle, Cycle, Loop | White |

---

## 4. 🛠️ SuperConfig

Hold the **mic stick Left** and the **bus stick Right** together (3 s).
Mic stick Up / Down picks, Left / Right changes, Hold Up / Down jumps groups,
Hold Left = default, Hold Right = value from when you entered. The left big
knob sets the value. **Push either big stick** to save and leave.

The white top LED counts settings 1-10 from the left. Settings 11-14 use a
**pink** LED in positions 1-4. The rings show the value.

| # | Setting | Range | Default |
|---|---|---|---|
| 1 | Hold time | 0.3 to 10 s | 1 s |
| 2 | Super hold time | 0.5 to 10 s | 2 s |
| 3 | SuperConfig hold time | 1 to 10 s | 3 s |
| 4 | Idle after | 0 (never) to 60 min | 60 s |
| 5 | Stick press | 30 to 100 | 75 |
| 6 | Stick release | 1 to 29 | 25 |
| 7 | Knob deadzone | 0 to 100 | 10 |
| 8 | Brightness | 10 to 100 | 100 |
| 9 | Idle brightness | 0 to 100 | 10 |
| 10 | Intro animation | Off, On | On |
| 11 | Knob pickup | Off, On | Off |
| 12 | Ring ease | Off, Low, Mid, High | Off |
| 13 | Ring tempo flash | Off, On | Off |
| 14 | Stick tempo flash | Off, On | On |

All of these are saved on the box. It only goes idle when **every track is
empty** and you are not in a config mode.

---

## 5. 💡 What the lights mean

| Ring | Meaning |
|---|---|
| Slow breathing red | First recording |
| Red filling | Recording |
| Green filling | Playing |
| Yellow filling | Overdubbing |
| Blue filling | Muted |
| Red dot moving | Waiting for sound or beat |
| Dim blue | Empty, muted record armed |
| LEDs 1 and 4 breathing dim red | Empty one-shot |
| LEDs 1 and 4 breathing blue | One-shot ready |

| Blink | Waiting for |
|---|---|
| Yellow / Green | Overdub / stop or play |
| Purple / Cyan | Undo / redo |
| White | Halve or double |
| Orange | Effects switch |

A double red flash means cleared, or not possible now.

---

## 6. 🩺 If something is wrong
| Problem | Check |
|---|---|
| Swinging light, sticks do nothing | Bridge log `%LOCALAPPDATA%\LooperBridge.log` |
| LEDs don't follow Mobius | The `Mobius Trigger` channel |
| FL script errors | View > Script output |
| Mobius errors | `tracelog.txt` in `%LOCALAPPDATA%\Circular Labs\Mobius` |
| Mobius freezes | Known issue. Keep the log and restart FL |