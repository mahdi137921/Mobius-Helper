# Phase 7: decisions

Base design: `phase7_summary_v2.md`. Where this file differs, this file wins.
Status and open work: `PROJECT.md`.

## Answers

| Q | Decision |
|---|---|
| 1 | Length rounds up, no trimming, done in Mobius. Rounding mode selectable on the track bus. "Choose length" is also a per-track parameter. |
| 2 | Up on a muted loop overdubs while muted. Down on an empty track arms a muted record. |
| 3 | SuperConfig: hold mic stick Left and track stick Right together for 3 s. |
| 4 | A track can loop on its own (Sync = Free; now track 8). It never leads. One loop per track. |
| 5 | Plugin ports: 1 input, 8 outputs. |
| 6 | Tempo knob: 1 BPM per step, 53-180. Tap and stick may go outside that range. |
| 7 | Repeat speed removed. |
| 8 | LED limit 1800 mA. |
| 9 | Above 10 steps the colours repeat. |
| 11 | Mobius leads; its script sends the tempo and FL sets it. MIDI clock was dropped. |
| 12 | 1 bar = 4 beats. |
| 13 | Super hold Down on any of the 8 track sticks clears all. |
| 14 | Reverse stays. Overdubbing in reverse is allowed. |

## Effect colours (Q10)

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

## Track sticks today

| Action | Result |
|---|---|
| Up (at 50%) | Empty: record. Recording: play. Loop: overdub on/off |
| Down | Mute on/off. While dubbing: stop dub, then mute. Empty: arm muted record |
| Hold Down 1 s / 2 s | Clear this track / clear all |
| Left / Right | Undo / redo |
| Hold Left / Right | Halve / double |
| Push | FX on/off |

## Not built yet
Track config mode, SuperConfig, move mode, effect presets and parameter colours,
track bus, Ghost record, one-shot, reverse on a stick, choosing a length before
recording, per-track auto record, big stick hold actions, visualizer (phase 8).