# Phase 7: decisions

**7am:** "Grid of all tracks" moved from right-stick hold Left/Right to a Track
Bus setting, because those holds now reset. Current behaviour: `README.md`.

Base design: `phase7_summary_v2.md`. Where this file differs, this file wins.
Status: `PROJECT.md`.

## Answers
| Q | Decision |
|---|---|
| 1 | Length rounds up, done in Mobius. Other rounding modes later. Length is per track. |
| 2 | Up on a muted loop overdubs while muted. Down on an empty track arms a muted record. |
| 3 | SuperConfig: hold mic stick Left and track stick Right together. |
| 4 | A track can loop on its own (Sync = Free, default track 8). It never leads. |
| 5 | Plugin ports: 1 input, 8 outputs. |
| 6 | Tempo knob 1 BPM per step, 53-180. Tap and stick may go outside. |
| 7 | Repeat speed removed. |
| 8 | LED limit 1800 mA. |
| 9 | Above 10 steps the colours repeat. |
| 11 | Mobius leads; its script sends the tempo and FL sets it. |
| 12 | 1 bar = 4 beats. |
| 13 | Super hold Down on any track stick clears all. |
| 14 | Reverse stays. Overdubbing in reverse is allowed. |

## Track sticks
| Action | Result |
|---|---|
| Up (at 50%) | Empty: record. Recording: stop. Loop: overdub on/off. One-shot: play once |
| Down | Mute on/off. Empty: arm muted record. One-shot: stop |
| Hold Down / super hold | Clear this track / clear all |
| Left / Right | Undo / redo |
| Hold Left / Right | Halve / double |
| Push | FX on/off |
| Hold Push | Config mode (all tracks) |

## Big sticks
| Action | Result |
|---|---|
| Left / Right | Slot (track side: 3 effects and the track bus) |
| Up / Down | Effect or parameter |
| Push | Config on/off |
| Track stick hold Up / Down | Start all / stop all |
| Track stick hold Left / Right | Grid of all tracks |

## Config mode (7ak)
| Group | Parameter | Values (default first) | Colour | Limit |
|---|---|---|---|---|
| Play | One-shot | Off, On (track 7: On) | White | Empty track only |
| Play | Reverse | Off, On | Purple | Needs a loop |
| Record | Auto record | Off, 1-4 | Red | |
| Record | Start | Beat, Bar | Orange | First loop ignores it |
| Record | Length | Auto, 1/8 ... 32 | Value colour | Not with auto record |
| Time | Grid | Loop, Off, Subcycle, Cycle | Value colour | Overdub only |
| Time | Sync | Grid, Free (track 8: Free) | Green | Empty track only |

## SuperConfig (7ak)
| Top LED | Setting | Range | Default |
|---|---|---|---|
| 1 | Hold time | 0.3 to 10 s | 1 s |
| 2 | Super hold time | 0.5 to 10 s | 2 s |
| 3 | SuperConfig hold time | 1 to 10 s | 3 s |
| 4 | Idle after | 0 (never) to 60 min, 15 s steps | 60 s |
| 5 | Stick press | 30 to 100 | 75 |
| 6 | Stick release | 1 to 29 | 25 |
| 7 | Knob deadzone | 0 to 100 | 10 |
| 8 | Brightness | 10 to 100 | 100 |
| 9 | Idle brightness | 0 to 100 | 10 |
| 10 | Intro animation | Off, On | On |
| 11 | Knob pickup | Off, On | off |
| 12 | Ring ease | Off, low, mid, high | off |
| 13 | Ring Tempo flash | Off, On | off |
| 14 | Stick Tempo flash | Off, On | On |


**A single push:** 
  on any of the Big sticks (Input/TrackBus) leaves SuperConfig mode.
  on 1-8 track sticks leaves the Config mode of that track.
  on the Mic stick leaves the Mic Config mode.
  on the TrackBus stick leaves the TrackBus Config mode.

We have a `Last_Edited_Config`, and a `Default` for each parameter.
Additionally, we have a `Last_Edited_Live` for each parameter (Only in Mic and TrackBus)
**Entering config mode:** writes all current values to the last_edited_Live_Value.
**Leaving config mode (Only in TrackBus and Mic Config):** writes all Current values to the last_edited_Config_Value 
**Holding Right (config mode):** writes the last_edited_Live_Value to the current selected parameter.
**Holding Right (normal mode) (Only in TrackBus and Mic Config):** writes the last_edited_Config_Value to the current selected parameter.

and saves the last_edited_in_config value of all parameters (going back to config writes the same value onto last edited) of that segment (Tracks,Mic,TrackBoss (Not for others)). No idle dim while playing/.
Bus Level is FL insert 15 (Track Out).

## Track bus (7ak)
After record (play / overdub first, followers only), Free Start, Ghost record,
Metronome, Level, FX quantize (loop start).

## Halve, undo, redo
- Halve keeps the **first** piece and repeats it. The length never changes.
- Halve, undo and redo wait on a grid one level coarser than the halved piece.
- Doubles don't count towards the halve level.
- `Move` restores the position: +768 samples after halve, +256 after undo/redo
  (256 buffer).
- Halve holds made while waiting add up. Smallest piece about 1000 samples.
- Redo works only straight after undo.

## Effect colours (for the effects phase)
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

## Rings
- Four LEDs always. Halving fills twice as fast.
- A waiting action blinks: overdub yellow, stop/play green, undo purple, redo
  cyan, halve/double white, FX orange.
- Recording with no tempo: slow breathing red (never a beat-like flash).
- Recording with a tempo: one LED per beat, round again.

## Crash work (parked until before the box is opened)
Mobius stops responding ("late on a refresh request"). Stay on build 47.

| Tried | Result |
|---|---|
| Sticks without waiting scripts | No freeze in a short test |
| `SimFeedback` off | No freeze, but unusable |
| Timed waits, no variables, FL trigger, reinstall | Still froze |
| Build 45 | Unusable |
| `-NoSettingScripts` | Still froze |
| `-PlainRecord` | No tempo control |
| `-NoWaitForLoopFeature` | No result yet |

7ak sends setting scripts only when a value changes and once when Mobius starts,
not before every record. Note whether the freeze gets rarer or worse.
Report for the developer: `Developer.Message.md`.