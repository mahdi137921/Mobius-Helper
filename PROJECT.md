# DIY RC-505-style looper controller: project handoff

State as of 24 December 2026. Read this whole file before changing anything.

## 1. Goal

A home-built hardware controller for live looping, similar to a BOSS RC-505:

- Controls the Mobius 3 looper (VST in FL Studio) for 8 tracks.
- Controls mic effects and track effects in FL Studio.
- Shows track and effect state on 42 RGB LEDs in real time.

## 2. How to work with me

- Explain menu steps in depth, from the beginning. Say where each menu is.
- Don't guess menu names, APIs or parameter names. Check the docs, or say it is unverified.
- Do what I asked. I want 8 separate FL mixer tracks, not a shared-output workaround.
- Test one thing at a time, with a clear check for each step.
- Say whether code has been tested.

## 3. Decisions and why

| Decision | Reason |
|---|---|
| Stay on Mobius 3 | It can report state over MIDI with a periodic script |
| No OSC | Mobius 3 docs say OSC is not yet supported |
| No decompiling, no own looper | Far more work than needed |
| Web page stands in for input board | Its USB port is broken, and it is faster to prototype |
| LED board driven over serial by the page | Easy to iterate. Later it could take MIDI from Mobius directly |

## 4. Hardware

### Controls
- 2 big knobs (one each side)
- 6 small knobs (3 each side)
- 8 vertical sliders (one per track)
- 10 4-way joysticks with push (8 under the tracks, 2 under the big knobs)
- 42 RGB LEDs on one strip

### Layout
```
[BIG KNOB L]                                              [BIG KNOB R]
 [42]                                                      [33]
 [stick] [knob][knob][knob]          [knob][knob][knob] [stick]
  [41]    [40]  [39]  [38]            [37]  [36]  [35]    [34]
   slider x8
   LED ring x8   (track 1 = LEDs 1-4 ... track 8 = LEDs 29-32)
   stick x8
```
Within a ring the order is lower left, top left, top right, lower right.

### Electronics
- **Pro Micro #1 (inputs):** micro USB port is ripped off. Original firmware dumped
  (`flash.hex`, `eeprom.hex` is blank). For now it is flashed over ISP and talks
  through a USB-to-serial adapter. USB is abandoned on this board: a custom serial
  bootloader on UART1 handles uploads (see `controller_probe.md`).
- **Pro Micro #2 (LEDs):** FastLED, data on pin 6, strip powered from its own 5 V
  jack. The Arduino gives data and ground only.
- Both connect to an internal USB hub, wired to the PC with a non-standard cable.
  Do not let the hub get 5 V from a second source without checking for back-feed.

### Dumping Pro Micro #1 (done with a custom ISP sketch; avrdude below failed)
ISP pins: MOSI 16, MISO 14, SCK 15, plus RST, VCC, GND. Match the board voltage.
Read only, before any write:
```
avrdude -c usbasp -p m32u4 -U flash:r:flash.hex:i -U eeprom:r:eeprom.hex:i -U lfuse:r:lfuse.txt:h -U hfuse:r:hfuse.txt:h -U efuse:r:efuse.txt:h
```
Change `-c` for a different programmer. The dump is machine code, so look for the
original `.ino` on the PC first.

### Input board pins (from disassembling the original firmware)
- Mux select S0-S3: pins 2, 3, 4, 5 (shared).
- A0 mux ch 0-15: track stick axes. A2 mux ch 0-3: big stick axes.
- Pin 6 mux ch 0-9: stick pushes (original code treats 0 as pressed).
- A1 mux: initialised but never read; probably the 16 knobs and sliders.
- Which channel is which control is mapped in the web app (stored in the browser).

## 5. Software architecture

```
web page --SimToMobius (notes)--> Mobius
web page --SimToFL (CC)---------> FL Studio (links + SimController script)
web page <--MobiusToSim (CC)----- Mobius (SimFeedback.msl)
web page <--FLClock (MIDI clock)- FL Studio
web page --USB serial-----------> LED Pro Micro
```

## 6. Files

| File | Purpose | Status |
|---|---|---|
| `led_receiver.ino` | LED board serial receiver | Flashed, working |
| `looper-controller-midi.html` | Main app: controls, mapping, MIDI, LEDs | New version, untested |
| `programmer/programmer.ino`, `flash_isp.ps1` | ISP flashing: install bootloader, restore | Untested |
| `bootloader/`, `flash_serial.ps1` | Upload input board through the adapter | Working |
| `arduino/`, `install_board.ps1` | Upload from Arduino IDE through the adapter | Untested |
| `controller_probe/controller_probe.ino`, `controller_probe.md` | Raw input streaming | Untested |
| `SimFeedback.msl` | Mobius state feedback | LEDs follow Mobius |
| `system.xml` | Mobius config with 48 bindings | Full test not reported |
| `device_SimController.py` | FL effect selection script | Never tested |
| `mobius-bindings.csv` | Binding checklist, not importable | Reference |
| `looper-controller-usb.html`, `looper-controller-simulator.html` | Earlier versions | Superseded |

Suggested repo layout:
```
/PROJECT.md
/app/looper-controller-midi.html
/firmware/led_receiver/led_receiver.ino
/mobius/SimFeedback.msl
/mobius/system.xml
/fl/device_SimController.py
/dump/            (flash.hex etc. once read)
```

## 7. Protocols

### Serial, page to LED board
115200 baud. Frame: `0xAA 0x55` then 42 x (R, G, B), about every 33 ms.
The sketch uses WS2812B, GRB order, `MAX_MA 1000` (set to suit the supply).

### SimToMobius: notes, MIDI channel 1
`note = (track - 1) * 8 + action`

| Action | 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| Function | Record | Overdub | Mute | Reset | Undo | Redo |
| Gesture | Up (empty or recording) | Up (otherwise) | Down | Hold Down | Left | Right |

### SimToFL: CC, MIDI channel 2
| CC | Control |
|---|---|
| 20, 21 | Big knobs: mic, track |
| 22-24 | Mic FX send knobs |
| 25-27 | Track FX send knobs |
| 28-35 | Track faders 1-8 |
| 50-57 | Track 1-8 send to Track FX In (0 or 127) |
| 60-65 | Mic stick: Up, Down, Left, Right, Push, Push hold |
| 70-75 | Track stick: same order |

### MobiusToSim: CC, MIDI channel 16
- CC 1-8: track mode. 0 Reset, 1 Record, 2 Overdub, 3 Mute, 4 anything else (play).
- CC 11-18: loop position 0-127.

### Serial bootloader (input board)
57600 baud. `S` sync, `P` + address (2 bytes) + 128 data + checksum, `X` run.
Each reply is `K` or `E`. A running sketch reboots into it when it receives `BOOT!`,
so every sketch must keep `checkBoot()`.

## 8. Setup

### loopMIDI
Four ports, exact names: `SimToMobius`, `SimToFL`, `MobiusToSim`, `FLClock`.
Keep loopMIDI running. Restart FL and the browser after creating ports.

### FL MIDI settings (F10)
- Input: enable only `SimToFL`, port 1, controller type SimController (once installed).
- Output: `FLClock` enabled with Send master sync.
- "Send all notes off" off for all these ports.
- FL may show `SimToFL` as an enabled output too. Leave sync off and port unset.

### Mobius MIDI devices (plugin columns only)
- Input `SimToMobius`: Plugin Enable.
- Output `MobiusToSim`: Plugin Enable and Plugin Export.
- Everything else off.

### Mobius files and settings
- User folder: File > User Library, default `%LOCALAPPDATA%\Circular Labs\Mobius`.
- `SimFeedback.msl` goes in the scripts folder there.
- Sessions > Edit Session > Globals > Scripts: SimFeedback as the High periodic script.
- Edit Session > Default Parameters: Sync Source = Host, Sync Unit = Bar.
- Replace `system.xml` only with FL closed, after a backup.

### FL mixer
| Insert | Name | Sends to |
|---|---|---|
| 1 | Mobius | Tracks 1-8 |
| 2-9 | Track 1-8 | Track Out, Track FX In |
| 10 | Track FX In | Track FX 1-3 |
| 11-13 | Track FX 1-3 | Track Out |
| 14 | Track Out | Master |
| 15 | Mic | Mic FX 1-3, Mic Out |
| 16-18 | Mic FX 1-3 | Mic Out |
| 19 | Mic Out | Master, Mobius |
| 20 | Metronome | Master |

Effect inserts must output wet only (dry = 0 inside the plugin). An empty effect
insert passes the dry signal, so keep its send at zero. Filters and pitch
correction belong in series, not on a parallel send.

The 8 separate tracks are set up and I reported that step done.

## 9. Wanted behaviour (full specification)

### Gestures (all sticks)
- Press: stick passes 90% and returns under 10%. Fires on return. No repeat until
  it has returned to the middle.
- Hold: stays past 90% for 1 s. Fires then, and the release fires nothing.
- Push press fires on release. Push hold works the same way.
- Thresholds and hold time must be changeable without re-uploading firmware.
- Known trade-off: because Up has press and hold, Record fires on release, which
  can feel late. Quantize hides this, or auto record could move to Push hold.

### Track sticks
| Gesture | Press | Hold |
|---|---|---|
| Up | Record / stop, overdub / stop | Toggle auto record on mic signal |
| Down | Mute / unmute | Clear track |
| Left | Undo | undecided |
| Right | Redo | undecided |
| Push | Toggle send to Track FX | undecided |

### Big sticks
| Gesture | Normal mode | Config mode |
|---|---|---|
| Up / Down | Select effect | Select parameter |
| Left / Right | Select FX channel 1-3 | Effect on / off |
| Push | Enter config | Leave config |
| Push hold | Toggle channel (script suggestion) | Same |

Left side is mic effects, right side is track effects. The big knob changes the
selected parameter. Dry/wet control for mic and tracks is also wanted.

### LEDs
- Rings show state colour as a progress bar over the loop, with a beat blink.
  Four LEDs give 8 steps (half, then full brightness).
- Red recording, yellow overdub, pure green playing, blue muted, off when empty.
- Undo: sky blue flash. Redo: purple flash. Clear: two red flashes, then off.
- Auto record armed: red swipe. Effect on: white flash. Effect off: orange flash
  (changed from black).
- LEDs 33-42 show knob and effect state.

## 10. Status

### Working
- LED board and serial output.
- LEDs follow Mobius track state.
- 8 tracks on separate FL inserts (reported done).

### Not confirmed
- All 48 bindings: overdub, mute, reset, undo, redo.
- Overdub showing yellow (the script's `mode == "Overdub"` check is unverified).
- Tempo sync to FL. It failed at first and no success was reported after that.
- Page BPM from FLClock. It read about 250-260 at 130, and a tick filter was added.
- Fader and knob links.

### Not built
- Auto record in MIDI mode. Mobius AutoRecord records a set length and does not
  wait for sound.
- Effect state feedback from FL to the page and LEDs.
- Dry/wet control.
- Standalone USB MIDI firmware for Pro Micro #1 (after FL/Patcher work), USB repair.

## 11. Effects: current thinking

`device_SimController.py` treats each FX insert as a bank of plugins in separate
slots, with one slot enabled at a time. It uses mixer inserts 16-18 (mic) and
11-13 (track), which match the table above. It has soft takeover on the big knob
and shows the selection in FL's hint bar.
It assumes `mixer.setPluginMuteState(track, slot, 1)` enables a slot (unverified).
Install path: `Documents\Image-Line\FL Studio\Settings\Hardware\SimController\`.

Alternative under consideration: one Patcher per FX insert with a Control Surface,
giving a few well-ranged knobs per bank. Next step is to test one bank on Mic FX 1
and check whether the script sees the surface knob names as parameters. The
current script cannot select effects inside Patcher and would need changes.

## 12. Next steps
1. Test the 48 bindings and overdub colour.
2. Test tempo sync.
3. Test one Patcher bank, then adapt the FL script.
4. Add effect state feedback to the LEDs.
5. Install the bootloader, upload the probe, map controls, finish FL/Patcher, then
   write standalone firmware (it will need a serial-to-MIDI route, since USB is unused).

## 13. References
- Mobius docs: https://mobius-looper.github.io/doc-main/
- MSL docs: https://mobius-looper.github.io/doc-script/
- MIDI feedback thread: https://mobiuslooper.com/forum/public/d/430-bidirectional-mobius-midi-messages
- FL MIDI scripting: https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/midi_scripting.htm
