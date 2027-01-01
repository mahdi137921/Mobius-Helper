# Phase 7: decisions

Current behaviour: `README.md`. Status: `PROJECT.md`.

## Rules
- Left = back / off / stop / start position. Right = forward / on / start.
- The box keeps only SuperConfig values. All other settings and all menu logic
  are in the FL script. The box animates by itself.
- Push any track stick leaves track config. Push the mic or bus stick leaves
  that stick's config.
- Push both big sticks 5 s: reset track, mic and bus values.
- Length rounds up, in Mobius. Per track. Other rounding modes later.
- Up on a muted loop overdubs while muted. Down on an empty track arms a muted
  record.
- Plugin ports: 1 input, 8 outputs. Tempo knob 1 BPM per step, 53-180; tap and
  stick may go outside. LED limit 1800 mA. Above 10 steps colours repeat.
  1 bar = 4 beats. Reverse stays, overdub in reverse allowed.

## Tempo
- Source First loop (default): Mobius leads, its script sends the tempo.
- Source Set: tempo chosen by stick, knob or tap. FL takes it at once; the first
  loop follows the Mobius transport.
- Locked while a Grid track has a loop.

## Halve, undo, redo
- Halve keeps the first piece and repeats it. Length never changes.
- Halve, undo, redo wait one level coarser than the halved piece. Doubles don't
  count. Redo only straight after undo. Smallest piece about 1000 samples.
- `Move`: +768 samples after halve, +256 after undo/redo.

## Effects
- Each FX insert holds one Patcher per effect (Delay, Reverb). The choice per
  slot is Bypass, Delay or Reverb. FX per track default off.
- Order: Preset, own parameters, Dry, Wet. Presets are made in FL only, shared
  per effect; each slot remembers its own preset number.
- Preset and Type snap to steps; numbers are smooth.

| Item | Delay (purple) | Reverb (blue) |
|---|---|---|
| Preset | White | White |
| Type | Purple | Purple |
| Size | - | Pink |
| Time | Red | Red |
| Feedback / Decay | Orange | Orange |
| Level | Yellow | Yellow |
| Dry | Green | Green |
| Wet | Blue | Blue |

## Later
- Move mode (hold Push: reorder slots by re-wiring the mixer).
- Bus compressor, metronome level.
- Stick LED blinks 0.5 s then shows the parameter colour after a change.

## Rings
Four LEDs always; halving fills twice as fast. Waiting blinks: overdub yellow,
stop/play green, undo purple, redo cyan, halve/double white, FX orange.

## Crash work (parked until before the box is opened)
Mobius stops responding. Stay on build 47 (45 is unusable). No freeze seen with
`SimFeedback` off, but that is unusable. Still froze with timed waits, no
variables, FL trigger, reinstall and `-NoSettingScripts`. Report:
`Developer.Message.md`.