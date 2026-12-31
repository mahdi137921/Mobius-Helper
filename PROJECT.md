# DIY RC-505-style looper controller

State as of 31 December 2026. Mobius **build 47**, code at the 7y state plus 7ac. Read this whole file before changing anything.

## 1. Goal
A home-built hardware controller for live looping, like a BOSS RC-505:
Mobius 3 (VST in FL Studio) with 8 tracks, mic and track effects in FL Studio,
and 42 RGB LEDs showing state. **Mobius leads the tempo, FL follows.**

## 2. How to work with me
- Explain menu steps from the beginning. Say where each menu is.
- Don't guess menu names, APIs or parameter names. Check the docs, or say it is unverified.
- Do what I asked. I want 8 separate FL mixer tracks, not a shared-output workaround.
- Test one thing at a time, with a clear check for each step.
- Say whether code has been tested.
- Don't spend tokens on things that aren't needed.
- Loop length rules belong in Mobius scripts, not on the board.
- Upload with `upload.ps1` (arduino-cli), not the Arduino IDE.
- **Never risk a board.** The box is glued shut and no reset button can be reached.
- Old patches are moved (`[Move]`) to `Patches_Backup/`, not deleted. Patches only.
- `MobiusAppDataFolderMirror/` is an exact copy of the live Mobius folder, without
  `.git`, `.gitignore` and `Backups`. `apply_settings.ps1` refreshes it. The latest
  `tracelog.txt` is in it.
- Don't remove features to work around the freeze without asking.
- Never edit `symbols.xml`, `static.xml` or `help.xml`. They belong to the Mobius installer.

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
| `firmware/looper_brain/` | Pro Micro #2: USB MIDI, gestures, LEDs. `config.h` = calibration |
| `firmware/input_board/` | Pro Micro #1: scans controls |
| `bridge/` | Temporary: passes #1 data to #2 while FL runs; installer |
| `fl/device_LooperController.py` | Notes filter, tempo, FL restart, track FX, big sticks and knobs, SimFeedback trigger |
| `mobius/SimFeedback.msl` | Reports state, position, cycle count when the FL script asks (0.1 s). Keep it tiny |
| `mobius/scripts/` | Record (lengths, tempo), halve, double, undo, redo, reverse |
| `patches/` | Latest patch for `.apply.py`; older ones in `Patches_Backup/` (not in git) |
| `Developer.Message.md` | Crash report to send to the Mobius developer |
| `crash_tracelog.txt` | Mobius log from a crash, kept until the crash is fixed |
| `mobius/apply_settings.ps1` | Writes settings, bindings, buttons and scripts into Mobius |
| `MobiusAppDataFolderMirror/` | Copy of the live Mobius folder: configuration and logs |
| `docs/` | `phase7.md` (decisions), `phase7_summary_v2.md` (full design) |
| `upload.ps1` | Builds and uploads both boards |
| `flash_serial.ps1`, `bootloader/` | Serial upload to #1 |
| `programmer/`, `flash_isp.ps1`, `dump/` | ISP recovery and original firmware of #1 |

Live Mobius folder: `%LOCALAPPDATA%\Circular Labs\Mobius`.

## 5. Status
### Confirmed working
- LED strip and LED board; upload to #1; all controls read and calibrated.
- 8 tracks on separate FL inserts.
- Input from the box reaches FL and Mobius.
- FL follows the Mobius transport tempo (whole BPM).
- The lag after recording is gone. Recording with `P7Record` works.


### Confirmed in 7t
- Halved LEDs, redo after undo, one-shot on track 7, overdub quantize on track 8.
- With `SimFeedback` off there were no crashes.

### Confirmed in 7ag and 7ah
- Ring fill, pending blink, stop then overdub, halve speeds up the ring.

### Added in 7u and 7w, not fully tested
- Free Start on: a follower starts on a leader subcycle.
- Overdub quantize for tracks 1-6 and 8: hold track big stick Left/Right. Default loop.
- `SimFeedback` back to its small form at full speed; tempo maths moved to `P7Record`.
- Preset length per track, Free Start, config mode with those two parameters.

### Known problems
- Mobius 47 freezes at times ("late on a refresh request"). Not fixed. Traces
  suggest the MSL engine corrupts its own data; cause not proven.
- Build 45 was tried and dropped: no recordUnit/recordStart/TransportMaster,
  script errors, heavy CPU with SimFeedback. Stay on 47.
- 31 Dec: record did nothing because the live `symbols.xml` had no `recordUnit`.
  Fix: reinstall build 47. `apply_settings.ps1` now checks for this.
- FL sees only Bypass as a Mobius plugin parameter.
- Crash history, test switches and next tests: `docs/phase7.md`, "Crash work".
- 7ad: SimFeedback is run by the FL script. It still freezes, so `#meta periodic`
  was not the cause.
- Test switch: `apply_settings.ps1 -NoWaitForLoopFeature` unbinds `P7Halve`,
  `P7Undo` and `P7Redo` (the scripts with `wait loop`).
- FL gets its tempo from the first loop only.

### Next
1. Test 7aj, then config mode. The crash is parked until section 13.
2. Second half of phase 7: full config mode, then SuperConfig and track bus.

### Not confirmed
- Big sticks/knobs driving FL effects, muted record, double timing.

## 6. Hardware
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
- #2: LED data on pin 6, strip powered from its own 5 V, 2 A jack (limit 1800 mA).
- #1 is powered only by the serial adapter's 5 V. Never add a second 5 V source.
- The box is glued shut. Keep `checkBoot()` on #1. A crashing sketch on #2 may need
  the box opened.

## 7. MIDI (one device)
| Direction | Channel | Message |
|---|---|---|
| To Mobius | 1 | Note (track-1)*8 + action: 0 Record, 1 Overdub, 2 Mute, 3 Reset, 4 Undo, 5 Redo, 6 Halve, 7 Double |
| To Mobius | 1 | Note 64 transport stop |
| To FL | 2 | CC 20-21 big knobs, 22-24 mic sends, 25-27 track sends, 28-35 faders |
| To FL | 2 | CC 50-57 track FX on/off; 60-65 mic stick; 70-75 track stick (value = 8 + config*4 + bank) |
| To FL | 2 | CC 80/81 tempo (high/low), 82 restart on downbeat |
| From Mobius | 16 | CC 1-8 state (0 empty, 1 rec, 2 dub, 3 mute, 4 play, 5 waiting), 11-18 position |
| From Mobius | 16 | CC 19/20 (bpm-60)*100 high/low, 21 first loop downbeat, 31-38 cycle count, 41-48 doubled (1) / double undone (0) |
| To Mobius | 3 | Note (track-1)*16 + setting: 0-10 preset length, 11/12 Free Start off/on |
| To Mobius | 4 | Note (track-1)*4 + overdub quantize: off, subcycle, cycle, loop |
| To Mobius | 6 | Note (track-1)*2 + after a record stop: play, overdub |
| To Mobius | 7 | Note (track-1)*8 + n: halve level (2^n pieces, doubles not counted) |
| From Mobius | 16 | CC 71-78 script done: 0, 1-6 halved, 100 halve undone, 101 redone |
| To device | 16 | CC 102 hold (x20 ms), 103 press %, 104 release % |
| From FL | - | MIDI clock |
| FL to Mobius | 5 | Note 60 every 0.1 s runs SimFeedback. MIDI Out channel "Mobius Trigger", port 10, same as the Mobius wrapper input port |

Big stick CC order: Up, Down, Left, Right, Push, Push hold.

FL (F10): Arduino Leonardo input = controller type Looper Controller, output has
Send master sync on, External clock sync = none.

## 8. Serial protocols
- #1 to #2: `A5 5A`, 36 x uint16, uint16 push bits, sum byte. #1 sends at 57600.
  #2 also takes `i` (replies `LOOPER`) and `r` (raw values).
- #2 to PC: stick events, and a health line once a second (`# up=...`).
- Bootloader: `S` sync, `P` + address + 128 data + checksum, `X` run; replies `K`/`E`.
  A running sketch reboots into it on `BOOT!`.

## 9. FL mixer
| Insert | Name | Sends to |
|---|---|---|
| 1-8 | Track 1-8 | 10 and 11 (script sets the levels) |
| 9 | Mobius | Tracks |
| 10 | Track In | 15 |
| 11 | Track FX In | 12 |
| 12-14 | Track FX 1-3 (series) | next one, 14 to 15 |
| 15 | Track Out | Master |
| 16 | Mic | 17 |
| 17 | Mic In | 18 |
| 18-20 | Mic FX 1-3 (series) | next one, 20 to 21 |
| 21 | Mic Out | Master, Mobius |

## 10. Applying changes (FL closed)
| Changed | Run |
|---|---|
| `firmware/looper_brain/` (#2, COM5) | `powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain` |
| `firmware/input_board/` (#1, COM9) | `powershell -ExecutionPolicy Bypass -File .\upload.ps1 input` |
| `bridge/` or `fl/` | `powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1` |
| `mobius/` | `powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1` |

## 11. Debugging
- Bridge log: `%LOCALAPPDATA%\LooperBridge.log` (connect and error messages).
- Live board output: close FL, then `.\bridge\looper_bridge.ps1 -Test`.
- FL script errors: View > Script output.
- Mobius errors: `tracelog.txt` in the live Mobius folder.
- Learned: scripts cannot read `syncTempo` (use `transportTempo`). Don't forward
  MIDI clock from the board back to FL.
- MSL: don't start a calculation with a number or a bracket (the script fails to load).
- MSL: after `wait cycle`, `loopFrame` can read as the loop's end, not 0.
- A large periodic script crashed Mobius. Keep `SimFeedback` free of static
  variables and maths; do one-off work in the scripts run by a press.
- `Divide` keeps the piece under the playhead. It and `InstantMultiply` take a
  number, and each makes its own undo layer.

- A synced loop has one cycle per beat. Don't use `cycleCount` to detect halving.

- `Divide`, `InstantMultiply` and `Move` each run one audio block after the call.
  `Undo` and `Redo` run at once. Correct positions for that.

## 12. References
- Mobius: https://mobius-looper.github.io/doc-main/
- MSL: https://mobius-looper.github.io/doc-script/
- FL mixer API: https://il-group.github.io/FL-Studio-API-Stubs/midi_controller_scripting/mixer/tracks/

## 13. Final phase: open the box (later)
0. Fix the Mobius freeze first (`docs/phase7.md`, "Crash work").
1. Commit, and check that everything works with the bridge first.
2. Unplug the hub, open the box.
3. Wire #1 TXO to #2 RXI (pin 0), and GND to GND. Do not join VCC.
4. Keep the serial adapter connected: it powers #1 and uploads to it.
5. In `looper_brain.ino`, read frames from `Serial1` (57600) instead of `Serial`.
   Keep the `r` command on USB.
6. Delete `bridge/`.
7. Bring reset and ISP pins of both boards somewhere reachable; close with screws.
8. Test all controls and LEDs before closing.