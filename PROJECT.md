# DIY RC-505-style looper controller

State as of 26 December 2026. Read this whole file before changing anything.

## 1. Goal
A home-built hardware controller for live looping, like a BOSS RC-505:
Mobius 3 (VST in FL Studio) with 8 tracks, mic and track effects in FL Studio,
and 42 RGB LEDs showing state.

## 2. How to work with me
- Explain menu steps in depth, from the beginning. Say where each menu is.
- Don't guess menu names, APIs or parameter names. Check the docs, or say it is unverified.
- Do what I asked. I want 8 separate FL mixer tracks, not a shared-output workaround.
- Test one thing at a time, with a clear check for each step.
- Say whether code has been tested.

## 3. Architecture
```
controls -> Pro Micro #1 --serial adapter--> PC bridge --USB serial--> Pro Micro #2
                                           Pro Micro #2 --USB MIDI--> FL Studio + Mobius
                                           Pro Micro #2 <--USB MIDI-- Mobius state, FL clock
                                           Pro Micro #2 --pin 6-----> 42 LEDs
```
One MIDI device shared by two apps. This needs the multi-client MIDI of Windows 11
(Windows MIDI Services, 24H2 or later). loopMIDI and the web app are no longer used.

## 4. Files
| Path | Purpose |
|---|---|
| `firmware/looper_brain/` | Pro Micro #2: USB MIDI, gestures, LEDs. `config.h` = calibration |
| `firmware/input_board/` | Pro Micro #1: scans controls |
| `bridge/looper_bridge.ps1` | Temporary: passes #1 data to #2 while FL runs |
| `bridge/install_bridge.ps1` | Autostarts the bridge at login, copies the FL script |
| `docs/phase7_questions.md` | Open design choices |
| `arduino/`, `install_board.ps1`, `flash_serial.ps1` | Upload to #1 through the serial adapter |
| `bootloader/` | Serial bootloader on #1 |
| `programmer/`, `flash_isp.ps1` | ISP recovery, with #2 as programmer |
| `dump/` | Original firmware of #1 |
| `mobius/SimFeedback.msl` | Mobius state feedback |
| `fl/device_LooperController.py` | Keeps FL from playing the looper notes |

Not in this repo yet: `system.xml` (48 bindings), `device_SimController.py`
(effect selection, never tested), `mobius-bindings.csv`. Add them to `mobius/` and `fl/`.

## 5. Status
### Confirmed working
- LED strip and LED board.
- LEDs followed Mobius state (with the old web app).
- Upload to #1 with `flash_serial.ps1`; all controls read and calibrated.
- 8 tracks on separate FL inserts (reported done).
- Phase 5: bridge, firmwares and controls, except big sticks and big knobs in FL.

### Untested
- Phase 6: big sticks/knobs in FL, LED animations, bridge autostart.
- Upload from Arduino IDE (`upload.protocol=serial` fix not confirmed).
- All 48 bindings, overdub yellow, tempo sync, fader and knob links.

### Not built
- Auto record on mic signal (Up hold does nothing).
- Effect state feedback from FL to LEDs.
- Dry/wet control.
- Left, Right and Push hold on track sticks (undecided).

## 6. What can be done next
| Idea | Where | Notes |
|---|---|---|
| Auto record | FL or Mobius side | The controller cannot hear the mic |
| Effect state on LEDs | FL script sends CC to the device, brain reads it | |
| Effect banks in Patcher | FL | One Patcher per FX insert with a Control Surface |
| Soft takeover | FL script | Stops jumps when a knob differs from the plugin |
| Undo all / clear all | Push hold | Needs new Mobius bindings |
| Dry/wet | Config mode + big knob | |
| Rename the MIDI device | Windows MIDI Settings app | |
| USB repair on #1 | Hardware | Not needed now |

## 7. Hardware
- 2 big knobs, 6 small knobs, 8 sliders, 10 4-way joysticks with push, 42 LEDs.
```
[BIG KNOB L]                                              [BIG KNOB R]
 [42]                                                      [33]
 [stick] [knob][knob][knob]          [knob][knob][knob] [stick]
  [41]    [40]  [39]  [38]            [37]  [36]  [35]    [34]
   slider x8
   LED ring x8   (track 1 = LEDs 1-4 ... track 8 = LEDs 29-32)
   stick x8
```
Ring order: lower left, top left, top right, lower right.
- #1: ATmega32U4, USB port ripped off. Mux select pins 2-5. A0: track stick axes.
  A2: big stick axes. A1: knobs and sliders. Pin 6: stick pushes (0 = pressed).
- #2: LED data on pin 6, strip powered from its own 5 V jack.
- #1 is powered only by the serial adapter's 5 V. Never add a second 5 V source.
- The box is glued shut: no access to wires, reset or ISP pins. So keep `checkBoot()`
  on #1. A crashing sketch on #2 may need the box opened. ISP recovery needs it too.

## 8. MIDI (one device)
| Direction | Channel | Message |
|---|---|---|
| To Mobius | 1 | Note (track-1)*8 + action: 0 Record, 1 Overdub, 2 Mute, 3 Reset, 4 Undo, 5 Redo |
| To FL | 2 | CC 20-21 big knobs, 22-24 mic sends, 25-27 track sends, 28-35 faders |
| To FL | 2 | CC 50-57 track to Track FX; 60-65 mic stick; 70-75 track stick (value = 8 + config*4 + bank) |
| From Mobius | 16 | CC 1-8 mode (0 empty, 1 rec, 2 dub, 3 mute, 4 play), 11-18 position |
| To device | 16 | CC 102 hold (x20 ms), 103 press %, 104 release % (saved on the board) |
| From FL | - | MIDI clock |

Stick CC order: Up, Down, Left, Right, Push, Push hold.

## 9. Serial protocols
- #1 to #2 (through the bridge): `A5 5A`, 36 x uint16, uint16 push bits, sum byte.
  #1 sends at 57600. #2 also takes `i` (replies `LOOPER`) and `r` (raw values).
- Bootloader: `S` sync, `P` + address + 128 data + checksum, `X` run; replies `K`/`E`.
  A running sketch reboots into it on `BOOT!`, so #1 sketches must keep `checkBoot()`.

## 10. Wanted behaviour
- Press: past 90%, fires on return under 10%. Hold: past 90% for 1 s, release fires nothing.
- Track sticks: Up record/overdub (hold: auto record), Down mute (hold: clear),
  Left undo, Right redo, Push send to Track FX.
- Big sticks: Up/Down select effect (config: parameter), Left/Right FX channel 1-3
  (config: effect on/off), Push enters and leaves config, Push hold toggles channel.
  Left = mic, right = track. Big knob changes the selected parameter.
- LEDs: loop progress in 8 steps with beat blink. Red record, yellow overdub, green
  play, blue muted, off empty. Undo sky blue, redo purple, clear two red flashes,
  effect on white, effect off orange. Armed: red swipe (not built).

## 11. FL mixer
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

Effect inserts output wet only. Keep the send of an empty effect insert at zero.
Filters and pitch correction go in series.

## 12. References
- Mobius: https://mobius-looper.github.io/doc-main/
- MSL: https://mobius-looper.github.io/doc-script/
- FL MIDI scripting: https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/midi_scripting.htm
- Windows multi-client MIDI: https://blogs.windows.com/windowsexperience/2026/02/17/making-music-with-midi-just-got-a-real-boost-in-windows-11/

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