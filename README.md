# 🎛️ DIY Looper Station

An RC-505-style looper: **8 tracks**, mic and track effects, **42 RGB LEDs**.
Mobius does the looping inside FL Studio.

```
[BIG KNOB L]                                              [BIG KNOB R]
 (MIC STICK) [knob][knob][knob]          [knob][knob][knob] (BUS STICK)
   slider   slider   slider   slider   slider   slider   slider   slider
   ring     ring     ring     ring     ring     ring     ring     ring
   stick 1  stick 2  stick 3  stick 4  stick 5  stick 6  stick 7  stick 8
```

## 1. 🔧 Setup

You need Windows 11 (24H2 or later), FL Studio, Mobius 3 **build 47**, Python,
`arduino-cli` with the AVR core, **FastLED**, **MIDIUSB**, the box and its
serial adapter.

> ⚠️ The box is glued shut. Upload only with `upload.ps1`, after a successful
> compile. Never add a second 5 V source. Never unplug during an upload.

FL Studio closed, PowerShell in the project folder:
```powershell
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```
If the upload says the board did not enter its bootloader, add `-Replug`.

### In FL Studio
1. **F10** (MIDI settings). Input **Arduino Leonardo**: controller type
   **Looper Controller**. Output **Arduino Leonardo**: **Send master sync** on.
   Give input and output the **same Port number** (for example 20), or the box
   cannot hear the script. External clock sync: none.
2. A **MIDI Out** channel named exactly `Mobius Trigger` (port 10, into Mobius).
3. Mobius **Configuration > Plugin Ports**: 1 input, 8 outputs.
4. Mixer (**F9**):

| Insert | Name | Sends to |
|---|---|---|
| 1-8 | Track 1-8 | 10 and 11 |
| 9 | Mobius | Tracks |
| 10 | Track In | 15 |
| 11 | Track FX In | 12 |
| 12-14 | Track FX 1-3 | next one, 14 to 15 |
| 15 | Track Out (Bus Level) | Master |
| 16 | Mic | 17 |
| 17 | Mic In | 18 |
| 18-20 | Mic FX 1-3 | next one, 20 to 21 |
| 21 | Mic Out | Master and Mobius |

5. Effects: see `docs/Patcher.Config.md`.

## 2. 🎵 Normal mode

Everywhere: **Left = back / off / stop, Right = forward / on / start.**

### Track sticks
| Gesture | Normal track | One-shot track |
|---|---|---|
| Up (half travel) | Record → stop → overdub on/off | Record → stop → play once. Playing: restart |
| Down | Mute / unmute. Empty: arm a muted record | Stop |
| Left / Right | Undo / redo | Same |
| Hold Left / Right | Halve / double | Same |
| Push | Effects on / off | Same |
| Hold Push | Track config | Same |
| Hold Down | Clear this track | Same |
| Keep holding Down | Clear all | Same |

### Big sticks
| Gesture | Mic stick (left) | Bus stick (right) |
|---|---|---|
| Left / Right | Slot 1-3 | Slot 1-3, then Track Bus |
| Up / Down | Bypass, Delay, Reverb | Same (Track Bus: setting) |
| Push | Config on/off | Same |
| Hold Left / Right | Default / value from last config | Same |
| Hold Up / Down | - | Start all / stop all |

- Big knob: the selected parameter (or bus setting).
- Small knobs: **Wet** of their slot's effect.
- **Push both big sticks for 5 s:** all track, mic and bus values go back to
  default. Loops and SuperConfig are kept.

## 3. ⚙️ Config

### Track config (hold Push on a track stick)
Up / Down picks the parameter, Left / Right changes that track, Hold Up / Down
jumps groups, Hold Left = default, Hold Right = value from entry. Push any
track stick to leave.

| Group | Parameter | Values (default first) | Colour | Note |
|---|---|---|---|---|
| Play | One-shot | Off, On (track 7: On) | White | Empty track only |
| Play | Reverse | Off, On | Purple | Needs a loop |
| Record | Auto record | Off, 1-4 | Red | |
| Record | Start | Beat, Bar | Orange | First loop ignores it |
| Record | Length | Auto, 1/8 ... 32 | Value colour | Not with auto record |
| Time | Grid | Loop, Off, Subcycle, Cycle | Value colour | Overdub only |
| Time | Sync | Grid, Free (track 8: Free) | Green | Empty track only |

### Effect config (push a big stick)
Up / Down picks the parameter, Left / Right or the big knob changes it, Push
leaves. Hold Left = default, Hold Right = value from entry (on Preset: every
value from entry).

### Track Bus (bus stick, 4th slot)
Up / Down picks the setting. Push enters config, where Left / Right changes it.
The right big knob always works.

| Setting | Values | Colour | Note |
|---|---|---|---|
| Play/Stop all | Left mute all, Right unmute all | Lime | No config needed |
| After record | Play, Overdub | Yellow | |
| Free Start | Off, On | Orange | |
| Ghost record | Off, On | Blue | |
| Metronome | Off, On | Red | |
| Level | insert 15, up to 0 dB | Green | |
| FX quantize | Off, On | Purple | |
| Grid of all tracks | Off, Subcycle, Cycle, Loop | White | |
| Tempo source | First loop, Set | Cyan | No Grid loops |
| Tempo | 30-285 (knob 53-180) | Pink | No Grid loops; selects Set |
| Tap tempo | Right taps (2 or more) | Magenta | No config needed |

Playing and muted-by-you: Play/Stop all never changes a track that is already
in the wanted state, but Right unmutes **every** muted normal track.

## 4. 🛠️ SuperConfig

Hold mic stick Left and bus stick Right together (3 s). Mic stick Up / Down
picks, Left / Right changes, Hold Up / Down jumps groups, Hold Left = default,
Hold Right = value from entry. Left big knob sets the value. Push either big
stick to save and leave.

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

## 5. 💡 Lights

| Ring | Meaning |
|---|---|
| Slow breathing red | First recording |
| Red / green / yellow / blue filling | Record / play / overdub / muted |
| Red dot moving | Waiting for sound or beat |
| Dim blue | Empty, muted record armed |
| LEDs 1+4 breathing dim red / blue | Empty one-shot / one-shot ready |

Small LEDs: effect per slot (white bypass, purple delay, blue reverb), the
selected one bright. In config and on the Track Bus they show the value.

## 6. 🩺 Problems
| Problem | Check |
|---|---|
| Swinging light | `%LOCALAPPDATA%\LooperBridge.log` |
| Config menus do nothing | Same port number on FL input and output; View > Script output |
| LEDs don't follow Mobius | The `Mobius Trigger` channel |
| Upload fails | `upload.ps1 brain -Replug` |
| Mobius errors / freeze | `tracelog.txt` in `%LOCALAPPDATA%\Circular Labs\Mobius`; restart FL |