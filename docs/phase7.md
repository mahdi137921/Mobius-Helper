# Phase 7: instructions

Base design: `phase7_summary_v2.md`. Where this file differs, this file wins.

## 1. Your answers, applied

| Q | Decision |
|---|---|
| 1 | Length rounds up, no trimming. Rounding mode is selectable on the track bus. "Choose length" is also a per-track parameter. |
| 2 | Up on a muted loop overdubs while muted. Down on an empty track arms a muted record. |
| 3 | SuperConfig: hold mic stick Left and track stick Right together for 3 s. |
| 4 | A track can loop on its own (Sync = Free). It never becomes leader and can be overdubbed before anything else exists. The first **Grid** track leads; if that is too hard, track 1 leads. One loop per track. |
| 5 | Plugin ports: 1 input, 8 outputs. |
| 6 | Tempo knob: 1 BPM per step, 53-180. Tap and stick may go outside that range. |
| 7 | Repeat speed removed. |
| 8 | LED limit 1800 mA. |
| 9 | Above 10 steps the colours repeat. |
| 10 | Colours in section 2. |
| 11 | Try tempo option C (FL follows Mobius clock), else B (script sets FL tempo). |
| 12 | 1 bar = 4 beats. |
| 13 | Super hold Down on any of the 8 track sticks clears all. |
| 14 | Reverse stays. Overdubbing in reverse is allowed. |

## 2. Effect colours

| Item | Delay (effect: purple) | Reverb (effect: blue) |
|---|---|---|
| Preset | White | White |
| Type | Purple | Purple |
| Size | - | Pink |
| Time | Red | Red |
| Feedback / Decay | Orange | Orange |
| Level | Yellow | Yellow |
| Dry | Green | Green |
| Wet | Blue | Blue |

## 3. What stage A does (this patch)

| Stick action (tracks) | Result |
|---|---|
| Up (at 50%) | Empty: record. Recording: play. Loop: overdub on/off |
| Down | Mute on/off. While dubbing: stop dub, then mute. Empty: arm muted record |
| Hold Down (1 s) | Clear this track |
| Keep holding (2 s) | Clear all |
| Left / Right | Undo / redo |
| Hold Left / Right | Halve / double (immediate, not quantized yet) |
| Push | FX on/off: moves the track between insert 10 and insert 11 |

Also: waiting state shows a red scan, press/release is 75/25, LED limit 1800 mA.

## 4. Not built yet (stage B, after the tests)

Track config mode, SuperConfig, move mode, effect presets and parameter colours, track
bus, Ghost record, one-shot, reverse on a stick, quantized halve/double, length rules,
free-track setting, tempo control, hold actions on the big sticks, visualizer (phase 8).

These depend on Mobius and FL behaviour that the documentation I found did not settle.

## 5. Setup (close FL first)

### 5.1 Plugin ports
1. Check where Mobius really keeps its files: `C:\Users\Crysys\AppData\Local\Circular Labs\Mobius`.
   If `MobiusAppDataFolder` in the project is only a copy, copy `devices.xml` and
   `scripts\SimFeedback.msl` from it to that folder.
2. Start FL. **Check:** Mobius has 1 stereo input and 8 stereo outputs.

### 5.2 Mobius settings and bindings
1. Open the Mobius window. Menu **File > Run MCL Script**, pick `mobius\phase7.mcl`.
   Run it once only.
2. **Check:** the binding editor lists Divide and InstantMultiply for tracks 1-8, the
   session shows Reset Mode = content only, and each track has 1 loop.
3. Save the session if Mobius shows it as changed. Restart FL and check again.

`loopCount 1` removes loops 2-4. Save any loop content you want to keep first.

### 5.3 FL mixer
Inserts: 1-8 tracks, 9 Mobius, 10 Track In, 11 Track FX In, 12-14 Track FX 1-3,
15 Track Out, 16 Mic, 17 Mic In, 18-20 Mic FX 1-3, 21 Mic Out.

Routes: 10 > 15 > Master. 11 > 12 > 13 > 14 > 15. 16 > 17 > 18 > 19 > 20 > 21 >
Master and Mobius.

For **each** of inserts 1-8:
1. Press **F9** (mixer) and click the track to select it.
2. At the bottom of insert 10, click the send switch so a route exists.
3. Do the same at the bottom of insert 11.
4. Turn off the route to Master and any other route.
5. Set the level knob of the insert 11 route fully down (FX off).

### 5.4 Upload and script
1. Upload `firmware\looper_brain\looper_brain.ino` (board: Arduino Leonardo).
2. In PowerShell, in the project folder:

        powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1

3. Start FL, press **F10**, check the Arduino Leonardo input is enabled with controller
   type **Looper Controller**.

## 6. Checks for stage A (one at a time)

1. Push track stick 1. **Check:** orange flash, hint bar says "Track 1 FX on", the
   route level of insert 11 goes up and insert 10 goes down.
2. Push again. **Check:** white flash, levels swap back.
3. Up, then Up. **Check:** red, then green.
4. Up again, then Down. **Check:** yellow, then blue, and overdub is really off.
5. Down on an empty track. **Check:** dim blue ring. Record. **Check:** it ends muted.
6. Hold Left, then hold Right. **Check:** the loop halves, then doubles.
7. Left, Right. **Check:** purple and cyan double blinks, undo and redo happen.
8. Hold Down 1 s. **Check:** only that track clears.
9. Hold Down 2 s. **Check:** all tracks clear and their parameters stay.
10. Arm a recording that has to wait. **Check:** red scan. If it shows green instead,
    the mode names differ; tell me what Mobius shows.
11. Big sticks. **Check:** they control inserts 18-20 (mic) and 12-14 (track).

## 7. Tests that decide stage B

Add the scripts in `mobius\tests` the same way you added SimFeedback, then bind each to
a computer key in the binding editor. Write down pass or fail.

| # | Test | Steps | Pass if |
|---|---|---|---|
| T1 | Quantized halve | Loop 4 bars, run P7Halve mid-cycle | Halves at the cycle end, keeps the half you are in |
| T2 | Quantized double | Same with P7Double | Doubles at the cycle end without recording |
| T3 | Reverse position | 8 bars, run P7Reverse at bar 3, run it again 2 bars later | You are at bar 5 |
| T4 | One-shot | Bind `RestartOnce` to a key. Mute a loop, press it | Plays once from the start, then silent |
| T5 | Free track | In the session editor set track 8 Record Unit to none. With all else empty, record and overdub 3 times | Any length, loops alone; track 1 can start at any time after |
| T6 | Muted overdub | Mute a loop, press Up, sing, Up, Down | Stays silent while dubbing; the new layer is there on unmute |
| T7 | Option C, FL follows Mobius | Turn on the transport's MIDI output and clocks in Mobius; look in FL (F10) for an external sync / clock input setting | FL's tempo follows. If there is no such setting, C fails |
| T8 | Option B, Mobius leads | Set a track's sync source to Master, record a free loop | The Mobius transport takes its tempo; other tracks sync to it |
| T9 | Mute the master | After T8, mute the master track | The transport keeps running |

I have not verified the script lines in `mobius\tests` or the menu names for T7 and T8.
If a script shows an error, send me the exact text.