# DIY RC-505-style looper controller

State as of 1 January 2027. Mobius **build 47**, phase **7an** (not compiled,
not tested). 7am was never uploaded. Read this and `docs/phase7.md` first.

## 1. Goal
A home-built looper like a BOSS RC-505: Mobius 3 (VST in FL Studio), 8 tracks,
mic and track effects in FL, 42 RGB LEDs. The first loop (or a tempo set by
hand) leads; FL follows.

## 2. How to work with me
- Explain menu steps from the beginning. Don't guess menu names or APIs.
- Do what I asked. Test one thing at a time, with a clear check.
- Say whether code has been tested.
- Don't spend tokens on things that aren't needed. No memory, no tasks, don't
  run commands just to read files.
- Loop length rules belong in Mobius scripts.
- Upload with `upload.ps1`. **Never risk a board.** The box is glued shut.
- Old patches are moved to `Patches_Backup/`.
- `MobiusAppDataFolderMirror/` is a copy of the live folder. Don't patch it.
- Don't remove features to work around the freeze without asking.
- Never edit `symbols.xml`, `static.xml` or `help.xml`.
- Update `README.md` with every change in behaviour.

## 3. Architecture
```
controls -> Pro Micro #1 --serial adapter--> PC bridge --USB serial--> Pro Micro #2
Pro Micro #2 <--USB MIDI--> FL script (menus, settings, effects, tempo)
Pro Micro #2 --USB MIDI--> Mobius (actions, and notes the FL script asks for)
Pro Micro #2 <--USB MIDI-- Mobius state and tempo, FL clock
Pro Micro #2 --pin 6-----> 42 LEDs
```
- The box does: gestures, time-critical track actions, LED animation. It stores
  only SuperConfig values.
- The FL script does: all menus and values (including SuperConfig editing),
  effects, presets, tempo. It saves `looper_state.json` next to itself.

## 4. Files
| Path | Purpose |
|---|---|
| `firmware/looper_brain/` | #2 |
| `firmware/input_board/` | #1: scans controls |
| `bridge/` | Temporary: passes #1 data to #2 while FL runs; installer |
| `fl/device_LooperController.py` | Menus and settings |
| `mobius/` | Scripts, SimFeedback, `apply_settings.ps1` |
| `docs/` | `phase7.md` (decisions), `Patcher.Config.md` |
| `upload.ps1`, `flash_serial.ps1`, `bootloader/` | Upload |
| `programmer/`, `flash_isp.ps1`, `dump/` | ISP recovery of #1 |
| `Developer.Message.md`, `crash_tracelog.txt` | Kept until the crash is fixed |

## 5. Status
- **Confirmed (up to 7al):** LEDs, controls, upload to #1, 8 tracks, audio, FL
  follows Mobius tempo, recording, ring fill, stop then overdub, halve / undo.
- **Untested (7ak-7an):** config modes, SuperConfig, track bus, FL-side menus,
  effects and presets, tempo set / tap, reset all, new upload method.
- **Not built:** move mode, bus compressor, metronome level, length rounding
  modes, action grid in bars, stick-LED "just changed" blink, visualizer.
- **Known:** Mobius 47 freezes at times (parked). `Move` assumes a 256 buffer.
- **#2 RAM:** 2002 bytes caused upload trouble (likely: old bootloaders keep
  their restart key at 0x0800, inside a sketch bigger than 1792 bytes). Keep
  globals under about 1700, and keep the `BOOT!` handler.

## 6. Hardware
2 big knobs, 6 small knobs, 8 sliders, 10 4-way sticks with push, 42 LEDs.
Ring n = LEDs 4n-3 to 4n (lower left, top left, top right, lower right). Top
row: 42 big knob L, 41 mic stick, 40-38 knobs, 37-35 knobs, 34 bus stick,
33 big knob R.
- #1: ATmega32U4, no USB port. Mux select 2-5, A0 track sticks, A2 big sticks,
  A1 knobs and sliders, pin 6 pushes. Powered only by the serial adapter.
- #2: LED data pin 6, strip on its own 5 V 2 A supply (limit 1800 mA).
- Keep `checkBoot()` on #1. A crashing sketch on #2 may need the box opened.

## 7. MIDI
| Direction | Channel | Message |
|---|---|---|
| To Mobius | 1 | Note (track-1)*8 + action (Record, Overdub, Mute, Reset, Undo, Redo, Halve, Double); 64 transport stop |
| To Mobius | 3 | (track-1)*16 + n: 0-10 length, 11-13 start |
| To Mobius | 4 | (track-1)*4 + grid |
| To Mobius | 6 | (track-1)*2 + after stop; 16 + (track-1)*2 + tempo source |
| To Mobius | 7 | (track-1)*8 + halve level |
| To Mobius | 8 | 0-7 RestartOnce, 8-15 Reverse, 16-23 restart one-shot |
| To Mobius | 9 | (track-1)*8 + 0-2 type, 3-7 auto record |
| To Mobius | 10 | 0-15 tempo high, 16-31 tempo low |
| Box to FL | 2 | CC 0-13 / 64-77 SuperConfig values, 20-35 knobs and sliders, 50-57 FX, 80/81 tempo, 82 restart, 90-97 track mode, 100-109 stick (dir + 8 if hold), 110 config flags, 111 hello, 112 reset all |
| FL to box | 15 | CC 0-13 / 64-77 SuperConfig, 16-23 track info, 24 bus flags, 25-27 config view, 35 all mute/unmute, 40-47 rings, 54-63 big-stick LEDs, 99 ping, 100-109 flash. Note n velocity c = send note n on channel c+1 to Mobius |
| Mobius to box | 16 | CC 1-8 state, 11-18 position, 19/20 tempo, 21 downbeat, 71-78 done |
| FL to Mobius | 5 | Note 60 every 0.1 s runs SimFeedback |

Script storage in unused track parameters: `slipTime` length, `speedStepRange`
type, `speedBendRange` tempo source, `pitchStepRange` tempo high part,
`windowEdgeAmount` halve pieces, `windowSlideAmount` after stop.

## 8. Serial
- #1 to #2: `A5 5A`, 36 x uint16, uint16 push bits, sum, 57600. #2 also takes
  `i` (replies `LOOPER`), `r` (raw values), `BOOT!` (enter bootloader).
- #1 bootloader: `S`, `P` + address + 128 data + checksum, `X`; replies `K`/`E`.

## 9. Applying changes (FL closed)
| Changed | Run |
|---|---|
| `firmware/looper_brain/` | `upload.ps1 brain` |
| `firmware/input_board/` | `upload.ps1 input` |
| `bridge/` or `fl/` | `bridge\install_bridge.ps1` |
| `mobius/` | `mobius\apply_settings.ps1` |

## 10. Debugging
- Bridge log `%LOCALAPPDATA%\LooperBridge.log`; live: `.\bridge\looper_bridge.ps1 -Test`.
- FL: View > Script output. Mobius: `tracelog.txt`.
- Scripts cannot read `syncTempo` (use `transportTempo`). Don't forward MIDI
  clock back to FL.
- MSL: don't start a calculation with a number or bracket. After `wait cycle`,
  `loopFrame` can read as the loop's end. Keep SimFeedback free of variables.
- `Divide`, `InstantMultiply`, `Move` run one audio block late.

## 11. References
- https://mobius-looper.github.io/doc-main/ and /doc-script/
- https://il-group.github.io/FL-Studio-API-Stubs/

## 12. Final phase: open the box (later)
Fix the freeze first. Commit. Wire #1 TXO to #2 RXI (pin 0) and GND to GND,
not VCC. Keep the serial adapter on #1. Read frames from `Serial1` on #2,
delete `bridge/`, make reset and ISP reachable, close with screws, test all.