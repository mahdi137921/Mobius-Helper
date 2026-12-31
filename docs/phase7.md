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
- Halve, undo and redo wait on a grid **one level coarser than the halved piece**
  (7aj): not halved or halved once: loop end. Twice: each half. Three times: each
  quarter. Timed by our scripts, so no `wait loop`.
- Doubles don't count towards the halve level (7aj).
- `Move` puts the position back after the edit, plus the audio blocks the edit
  took: 768 samples after halve, 256 after undo/redo. These assume a 256 buffer
  in FL. Another buffer size needs other numbers.
- Halve holds made while one is waiting add up (1/4, 1/8 ...) and undo as one step.
- Smallest piece: about 1000 samples (23 ms), and at most six holds at once.
- Undo and redo ignore a second press until the first has happened.
- Mobius `Realign` is not used: the length never changes, so nothing needs moving.

## One-shot, overdub quantize, redo (7t)

- Track 7 is one-shot for now (config mode comes later). Free length, never leads.
  Up: record, stop (goes quiet), then play once from the start. Down: stop.
- Track 8 overdub waits for its own loop start. This is Mobius's own track
  `Quantize = loop` with `Overdub.quantize = session`. 7w made it selectable.
- Halved loops on the ring: see "Ring and Up behaviour".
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

## Ring and Up behaviour (7ag)

- A ring always uses all four LEDs. Halving makes it fill twice as fast,
  doubling twice as slow (7ah).
- While an action waits, the lit part blinks between the state colour and the
  action colour: overdub yellow, stop/play green, undo purple, redo cyan,
  halve and double white. There is no extra flash on the press.
- Up again while a record stop is rounding up swaps the target: overdub, play,
  overdub ...
- Ring ease is not built yet (SuperConfig).

## Rules for the rest of phase 7

- Everything that waits for a grid point uses the same ring blink as undo/halve.
- Action grid with **Bar**: Mobius's Quantize has no bar, so time it in our
  scripts, like the piece wait.
- Fallback if our timing is ever dropped: Mobius only offers loop, cycle (one
  beat = 1/4 bar on synced loops) and subcycle (quarter beat = 1/16 bar). 1/2 bar
  and 1/8 bar waits would be lost; use 1 beat.

## Ring while recording (7aj)

- No finished loop on tracks 1-6 (no tempo): the whole ring flashes red.
- With a tempo: one LED per beat, four beats, then round again, however long
  the recording gets. A tempo set on the track bus (later) must count here too.

## Notes for the track bus

- **After record** setting: Record > Play > Overdub (today) or
  Record > Overdub > Play. It picks where the stop goes; pressing Up again
  before it happens swaps to the other one.
- **FX on/off quantize** setting: FX on/off can wait for a grid point.

## Crash work (7v to 7af, 31 Dec 2026)

**Not fixed, parked until just before the box is opened.** Mobius stops
responding ("late on a refresh request"). Decided: stay on build 47, and no
features are removed without asking.

| Tried | Result |
|---|---|
| Sticks without waiting scripts (7v) | No freeze in a short test, features off |
| `SimFeedback` off | No freeze in short tests. Unusable: the board sees every track as empty |
| Timed wait after the first loop (7x) | Still froze |
| `SimFeedback` without variables (7y) | Still froze |
| LED data through FL plugin parameters | Mobius shows only `Bypass` |
| Board asks for reports (7z) | No clear result. Rolled back |
| Mobius build 45 (7ab) | Script errors, heavy CPU. Dropped |
| FL script triggers `SimFeedback` (7ad) | Works, still froze |
| Reinstall build 47 (7ac) | Fixed "record does nothing", not the freeze |
| Track 8 from the UI `P7Record` button | Froze. Track 8 records without waits |
| `-NoWaitForLoopFeature` (7ae) | No result reported yet |
| `-NoSettingScripts` (7af) | Still froze |
| `-PlainRecord` (7af) | Unusable: no control of the tempo |

**Errors in traces:** `Lingering child result / bindings / inList in pooled stack`,
`Unresolved symbol pos / lead`, `Missing operand`, `Missing arguments`,
`MidiOut: Invalid status 15`, `Freeing event still on a list`. This looks like a
fault in Mobius's script engine. Not proven.

**Open theory:** it began with the preset lengths. Since then, Up on an empty
track runs up to three setting scripts 10 ms before `P7Record`.

**Test switches** (`apply_settings.ps1`; run without switches for normal):

| Switch | Effect |
|---|---|
| `-NoSettingScripts` | Length Auto, Free Start and overdub quantize fixed at defaults |
| `-PlainRecord` | Also uses Mobius's own `Record`. No `P7Record` at all |
| `-NoWaitForLoopFeature` | Unbinds halve, undo, redo |
| `-NoFeedback` | No `SimFeedback`; the board stops working properly |

**Idea, not built:** one Mobius event script instead of `SimFeedback`. First log
which changes fire an event. The board would have to work out ring positions.

**Report for the developer:** `Developer.Message.md`, with traces.