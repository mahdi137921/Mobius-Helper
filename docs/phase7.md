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

## Halve, undo, redo (7s)

- Halve keeps the **first** piece and repeats it to fill the loop. The loop length
  never changes, so undo comes back in time. This replaces "keep the half you are
  in" in `phase7_summary_v2.md`.
- Halve, undo and redo happen at the next **loop start**, not the next beat.
- Halve holds made while one is waiting add up (1/4, 1/8 ...) and undo as one step.
- Smallest piece: about 1000 samples (23 ms), and at most six holds at once.
- Undo and redo ignore a second press until the first has happened.
- Mobius `Realign` is not used: the length never changes, so nothing needs moving.

## One-shot, overdub quantize, redo (7t)

- Track 7 is one-shot for now (config mode comes later). Free length, never leads.
  Up: record, stop (goes quiet), then play once from the start. Down: stop.
- Track 8 overdub waits for its own loop start. This is Mobius's own track
  `Quantize = loop` with `Overdub.quantize = session`; no separate parameter yet.
- Halved LEDs: 2 LEDs = half, 1 = quarter, 1 blinking = 1/8 or smaller.
- Redo works only straight after undo. Overdub, record, halve, double and clear
  end it. The board tracks this, so actions from the Mobius window are not seen.

## Preset length, Free Start, config mode (7u)

- **Length** (per track): Auto, 1/8, 1/4, 1/2, 1, 2, 4, 8, 16, 32, 64 bars.
  Auto works as before. Otherwise recording stops by itself. Stored in the
  track's unused `slipTime` parameter.
- **Free Start** (all tracks): a follower may start off the beat, but only as far
  as the leader's subcycles (`recordStart = leaderSubcycle`, 7w). It moves to
  the track bus later.
- Config mode is for **all 8 tracks at once**. Choosing a parameter chooses it
  for every track; changing a value changes only the touched track.
- Second half of phase 7: the other config parameters from the summary.

## Overdub quantize (7w)

- Hold the track big stick Left/Right: Off, Subcycle, Cycle, Loop. Flash: white,
  purple, cyan, green. Default Loop. Off means overdub starts and stops at once.
- One setting for all tracks except the one-shot. Saved on the board.
- Mute ends an overdub at once.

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
| Hold Push | Config mode on/off (all tracks) |

## Not built yet
The rest of track config mode, SuperConfig, move mode, effect presets and
parameter colours, track bus, Ghost record, reverse on a stick, per-track auto
record, big stick hold actions, visualizer (phase 8).

## Crash work (7v to 7ab, 31 Dec 2026)

- State kept: 7y. 7z (reports on request) has no clear test result.
- 7aa and 7ab were for undoing 7z and trying build 45. Dropped.
- Decided: stay on build 47. No features removed without asking.
- 7ad: FL script triggers SimFeedback. Works, but still freezes.
- 7ae: `-NoWaitForLoopFeature` test switch.