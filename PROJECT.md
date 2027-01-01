# DIY RC-505-style looper controller

State as of 1 January 2027. Mobius **build 47**, phase **7am** (not tested yet).
Read this whole file and `docs/phase7.md` before changing anything.

## 1. Goal
A home-built hardware looper controller like a BOSS RC-505: Mobius 3 (VST in FL
Studio) with 8 tracks, mic and track effects in FL, 42 RGB LEDs.
**Mobius leads the tempo, FL follows.**

## 2. How to work with me
- Explain menu steps from the beginning. Say where each menu is.
- Don't guess menu names, APIs or parameter names. Check the docs, or say it is unverified.
- Do what I asked. I want 8 separate FL mixer tracks.
- Test one thing at a time, with a clear check for each step.
- Say whether code has been tested.
- Don't spend tokens on things that aren't needed. No memory, no tasks, don't run
  commands just to read files.
- Loop length rules belong in Mobius scripts, not on the board.
- Upload with `upload.ps1` (arduino-cli), not the Arduino IDE.
- **Never risk a board.** The box is glued shut.
- Old patches are moved (`[Move]`) to `Patches_Backup/`, not deleted.
- `MobiusAppDataFolderMirror/` is a copy of the live Mobius folder. Don't patch it.
- Don't remove features to work around the freeze without asking.
- Never edit `symbols.xml`, `static.xml` or `help.xml`.
- `README.md` is the user guide. Update it with every change in behaviour.

## 3. Architecture
```
controls -> Pro Micro #1 --serial adapter--> PC bridge --USB serial--> Pro Micro #2
Pro Micro #2 --USB MIDI--> FL Studio + Mobius
Pro Micro #2 <--USB MIDI-- Mobius state and tempo, FL clock (LED beat pulse)
Pro Micro #2 --pin 6-----> 42 LEDs
```
One MIDI device shared by two apps (Windows MIDI Services, Windows 11 24H2 or later).

## 4. Files
| Path | Purpose |
|---|---|
| `firmware/looper_brain/` | #2: MIDI, gestures, config, SuperConfig, track bus, LEDs |
| `firmware/input_board/` | #1: scans controls |
| `bridge/` | Temporary: passes #1 data to #2 while FL runs; installer |
| `fl/device_LooperController.py` | Note filter, tempo, FX, ghost, bus level, metronome, SimFeedback trigger |
| `mobius/SimFeedback.msl` | State and position reports. Keep it tiny |
| `mobius/scripts/` | Record, halve, double, undo, redo, reverse, mute |
| `mobius/apply_settings.ps1` | Writes settings, bindings, one-line scripts into Mobius |
| `patches/` | Latest patch for `.apply.py`; older in `Patches_Backup/` (not in git) |
| `docs/` | `phase7.md` (decisions), `phase7_summary_v2.md` (design) |
| `Developer.Message.md`, `crash_tracelog.txt` | Kept until the crash is fixed |
| `upload.ps1`, `flash_serial.ps1`, `bootloader/` | Upload |
| `programmer/`, `flash_isp.ps1`, `dump/` | ISP recovery and original firmware of #1 |

Live Mobius folder: `%LOCALAPPDATA%\Circular Labs\Mobius`.

## 5. Status
### Confirmed
- LEDs, controls, upload to #1, 8 tracks on separate FL inserts, box audio into Mobius.
- FL follows the Mobius tempo. Recording with `P7Record`.
- 7ag-7aj: ring fill, pending blink, stop then overdub, halve / undo timing.

### In 7ak, not tested
- Config mode (7 parameters), SuperConfig, track bus, start/stop all, breathing ring.

### Not built
- Set tempo, tap, tempo source (waiting for the `Y` key probe).
- Action grid in bars (grid is Off / Subcycle / Cycle / Loop).
- Length rounding modes.
- Effect presets, parameter colours, force snap, move mode, bus compressor.

### Known problems
- Mobius 47 freezes at times. Not fixed, parked (`docs/phase7.md`, "Crash work").
- Build 45 is not usable. Stay on 47.
- `Move` corrections assume a 256 sample buffer in FL.

## 6. Hardware
2 big knobs, 6 small knobs, 8 sliders, 10 4-way sticks with push, 42 LEDs.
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
- #1: ATmega32U4, no USB port. Mux select pins 2-5. A0 track sticks, A2 big
  sticks, A1 knobs and sliders, pin 6 pushes.
- #2: LED data on pin 6, strip on its own 5 V 2 A supply (limit 1800 mA).
- #1 is powered only by the serial adapter. Never add a second 5 V source.
- Keep `checkBoot()` on #1. A crashing sketch on #2 may need the box opened.

## 7. MIDI (one device)
| Direction | Channel | Message |
|---|---|---|
| To Mobius | 1 | Note (track-1)*8 + action: 0 Record, 1 Overdub, 2 Mute, 3 Reset, 4 Undo, 5 Redo, 6 Halve, 7 Double. 64 transport stop |
| To Mobius | 3 | Note (track-1)*16 + n: 0-10 length, 11 start on unit, 12 free start, 13 bar start |
| To Mobius | 4 | Note (track-1)*4 + grid: off, subcycle, cycle, loop |
| To Mobius | 6 | Note (track-1)*2 + after record stop: play, overdub |
| To Mobius | 7 | Note (track-1)*8 + halve level |
| To Mobius | 8 | Notes 0-7 RestartOnce, 8-15 Reverse, 16-23 restart a playing one-shot |
| To Mobius | 9 | Note (track-1)*8 + n: 0-2 type (Grid, Free, One-shot), 3-7 auto record 0-4 |
| To FL | 2 | CC 20-21 big knobs, 22-27 sends, 28-35 faders, 50-57 FX, 60-65 / 70-75 big sticks, 80/81 tempo, 82 restart, 83 ghost, 84 bus level, 85 metronome, 86 knob pickup |
| From Mobius | 16 | CC 1-8 state, 11-18 position, 19/20 tempo, 21 downbeat, 71-78 script done |
| From FL | - | MIDI clock |
| FL to Mobius | 5 | Note 60 every 0.1 s runs SimFeedback (channel "Mobius Trigger", port 10) |

Track state: 0 empty, 1 record, 2 overdub, 3 mute, 4 play, 5 waiting.
Big stick CC order: Up, Down, Left, Right, Push, Push hold, Hold Left, Hold Right.
FL (F10): Arduino Leonardo input = controller type Looper Controller, output has
Send master sync on, External clock sync = none.

Script storage in unused track parameters: `slipTime` length, `speedStepRange`
type, `windowEdgeAmount` halve pieces, `windowSlideAmount` after stop.

## 8. Serial protocols
- #1 to #2: `A5 5A`, 36 x uint16, uint16 push bits, sum byte, 57600.
  #2 also takes `i` (replies `LOOPER`) and `r` (raw values).
- #2 to PC: stick events and a health line once a second.
- Bootloader: `S`, `P` + address + 128 data + checksum, `X`; replies `K`/`E`.
  A running sketch reboots into it on `BOOT!`.

## 9. FL mixer
| Insert | Name | Sends to |
|---|---|---|
| 1-8 | Track 1-8 | 10 and 11 (script sets the levels) |
| 9 | Mobius | Tracks |
| 10 | Track In | 15 |
| 11 | Track FX In (track bus) | 12 |
| 12-14 | Track FX 1-3 | next one, 14 to 15 |
| 15 | Track Out | Master |
| 16 | Mic | 17 |
| 17 | Mic In | 18 |
| 18-20 | Mic FX 1-3 | next one, 20 to 21 |
| 21 | Mic Out | Master, Mobius |

## 10. Applying changes (FL closed)
| Changed | Run |
|---|---|
| `firmware/looper_brain/` | `powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain` |
| `firmware/input_board/` | `powershell -ExecutionPolicy Bypass -File .\upload.ps1 input` |
| `bridge/` or `fl/` | `powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1` |
| `mobius/` | `powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1` |

## 11. Debugging
- Bridge log: `%LOCALAPPDATA%\LooperBridge.log`.
- Live board output: close FL, then `.\bridge\looper_bridge.ps1 -Test`.
- FL script errors: View > Script output.
- Mobius errors: `tracelog.txt` in the live Mobius folder.
- Scripts cannot read `syncTempo` (use `transportTempo`). Don't forward MIDI
  clock back to FL.
- MSL: don't start a calculation with a number or a bracket.
- MSL: after `wait cycle`, `loopFrame` can read as the loop's end.
- Keep `SimFeedback` free of variables and maths.
- `Divide`, `InstantMultiply` and `Move` run one audio block after the call.
  `Undo` and `Redo` run at once.
- A synced loop has one cycle per beat.

## 12. References
- Mobius: https://mobius-looper.github.io/doc-main/
- MSL: https://mobius-looper.github.io/doc-script/
- FL API: https://il-group.github.io/FL-Studio-API-Stubs/

## 13. Final phase: open the box (later)
0. Fix the Mobius freeze first.
1. Commit, and check everything works with the bridge.
2. Unplug the hub, open the box.
3. Wire #1 TXO to #2 RXI (pin 0), and GND to GND. Do not join VCC.
4. Keep the serial adapter connected: it powers #1 and uploads to it.
5. In `looper_brain.ino`, read frames from `Serial1` (57600). Keep `r` on USB.
6. Delete `bridge/`.
7. Make reset and ISP pins reachable; close with screws.
8. Test all controls and LEDs before closing.