# Phase 7: summary and recommendations

*27 December 2026. No code was changed, and nothing below was run or tested.*

**Marks:** ✅ decided · ⚠️ conflict or problem · ❓ needs your answer · 🧪 needs a test first

**Sources:** I read your attached files. Mobius function behaviour comes from the [2.x reference](http://www.circularlabs.com/doc/v2/reference.htm), so Mobius 3 may differ. FL functions come from the [FL scripting manual](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/midi_scripting.htm). The Mobius docs you attached cover scripting only, and several pages are empty. `Mobius Saved Preset.vstpreset` arrived empty.

---

## Read this first

| # | Finding | Why it matters |
|---|---|---|
| 1 | ⚠️ `SimFeedback.msl` reports "waiting to record" (Synchronize) as **playing** | A second Up press while waiting sends Overdub instead of Record. The LEDs also show green. |
| 2 | ⚠️ Your live session has `recordUnit=beat` | Your log shows 1-beat and 5-beat loops. A 5-beat loop drifts against 4/4. |
| 3 | ⚠️ The log is full of `Transport loop detected` and `Host drift -5309` | The drift is over your `maxSyncDrift` of 2048. My guess is FL looping a short pattern. 🧪 |
| 4 | ⚠️ Your new mixer moves the FX inserts | The FL script still uses 16–18 (mic) and 11–13 (track). They are now **18–20** and **12–14**. |
| 5 | ⚠️ In your mixer table, tracks send to `Track Out` | Your text says `Track In` or `Track FX In`. The table should say **10 and 11**, otherwise the dry signal doubles. |
| 6 | ⚠️ Config mode uses left/right for two jobs | It selects the parameter *and* changes presets or tempo. See section 4. |
| 7 | ✅ Mobius **does** have `Stop` | It also has `RestartOnce`, `Reverse`, `Divide` and `InstantMultiply`. |

---

## 1. Old proposals and your answers

| Topic | I proposed | You decided |
|---|---|---|
| M1 Big idea | B, performance looper | ✅ B |
| M2 Tracks | A, B or C | ✅ B (505 style), with your own gesture map |
| M3 Effects | B, one Patcher per FX insert | ✅ B, plus a Patcher on the mic |
| Big knob | Jump, pickup or relative | ✅ Pickup (3.2) |
| Big stick | Three options | ✅ None, your new slot design |
| M4 Mic | Three options | ✅ Your design: mic is slot 1 |
| M5 Tempo | Three options | ✅ Your design: tempo lives in a slot |
| M6 Extras | List | See below |
| M7 LEDs | Three palettes | ❓ Still open, your behaviour list is the base |

| Item | Answer |
|---|---|
| 2.1 Rec order | ✅ Rec → Play → Dub |
| 2.2 Auto record | ✅ Yes |
| 2.3 Quantize | ✅ Yes, tune to feel like an RC-505 |
| 2.4 One-shot | ✅ Yes, ❓ talk more |
| 2.5 Reverse | ✅ Audio reversed, timing kept. ❓ talk more |
| 2.6 Half / double | ✅ Cut or repeat the loop, not speed. ❓ talk more |
| 2.7 Momentary solo | ❓ Unsure how to avoid confusion |
| 2.8, 2.9, 2.10 | No |
| 2.11 Super hold (3 s) | ✅ Added by you |
| 2.13 Better LEDs | ✅ Added by you, ❓ talk more |
| 4.1, 4.3, 4.4 | No |
| 4.2 Gate presets | Maybe, as mic presets |
| 5.1–5.3 Metronome, level, ±1 | ✅ Track slot, on/off in config only |
| 5.4 Count-in | No |
| 5.5 Lock tempo | ⚠️ You wrote "it is by default". It is not: FL tempo can change, and recorded loops won't follow. |
| 5.6 Beat flash | ✅ Track big stick LED only (green beat, blue bar) |
| 6.1 Sliders | ✅ Volume only |
| 6.4 Start / stop all | ✅ Hold Up / Down on the track big stick |
| 6.5 Clear all | ✅ 3 s hold, time configurable |
| 6.9 Master volume, 6.13 FL play/stop | ✅ Maybe, on the track slot |
| 6.15 Ghost record | ✅ Mic goes to Mobius only |
| 6.3, 6.6, 6.7, 6.8, 6.10, 6.11, 6.12, 6.14 | No |
| 7.1, 7.2 | No |
| 7.3 Parameter values on LEDs | ✅ With snap-point gradient |
| 7.4 Real FL feedback | ✅ Yes |
| 7.5 Bar-end warning | ❓ Explained in section 7 |
| 7.6, 7.7 Brightness, intro | ✅ In SuperConfig |

---

## 2. Track sticks (1–8)

### 2.1 Your normal mode

| Gesture | One-shot off | One-shot on |
|---|---|---|
| **Up** | Empty → record → play → dub → play | Empty → record → stop. Then each press plays once from the start |
| **Down** | Stop (mute), also ends record or dub | Same |
| **Left / Right** | Undo / Redo | Same |
| **Push** | FX send on/off (default off) | Same |
| **Hold Up** | Auto record on/off | Nothing |
| **Hold Down** | Clear track | Same |
| **Hold Left / Right** | Halve / double the loop | Same |
| **Hold Push** | Config mode (all tracks) | Same |
| **3 s Down** | Clear all | Same |
| **5 s Up, tracks 1 + 8** | SuperConfig | Same |
| **5 s Down** | Clear all and reset parameters | Same |

### 2.2 Gaps and conflicts

- ❓ **Up on a muted track is not defined.** Today it sends Overdub. I recommend: **play**.
- ⚠️ **Clear all:** section 6.5 says only track 1, your M7 list says any track. I recommend **track 1 only**, which is safer on stage.
- ⚠️ **5 s Down:** does it need one track, or 1 + 8? I recommend **1 + 8**, matching SuperConfig.
- ⚠️ **Holds on 1 + 8:** holding both would also toggle auto record at 1 s. When both are pushed the same way within 300 ms, cancel their single actions.
- ❓ "Empty but muted = dim blue": Mobius has no muted empty loop. Is this a "start muted" setting you want?
- ❓ Reverse and solo have no gesture yet. I put them in config mode (2.4).

### 2.3 How to build each action

| Action | Recommendation |
|---|---|
| Stop while recording | `Mute` ends the recording and mutes. 🧪 |
| Stop while dubbing | Script: `OverdubOff`, then `MuteOn` |
| One-shot replay | `RestartOnce`. Add a beat wait if it feels loose. 🧪 |
| Double | `InstantMultiply` appends a copy. This is what you described. |
| Halve, keep first half | ⚠️ `Divide` keeps the half **you are in**. Use a script that waits for loop start, then divides. 🧪 |
| Reverse in time | Apply `Reverse` exactly at loop start. The whole loop then plays backwards and stays aligned. 🧪 |
| Auto record | `recordThreshold` 1–8 in Mobius. Try this before building anything. 🧪 |
| Clear all | `GlobalReset` |
| Start / stop all | `MuteOff` / `MuteOn` on all tracks, on the bar. Loops keep running silently, so they return in time. |

**Response time:** today a press fires when the stick returns. For loop timing, fire **Up immediately** while a track is recording, playing or dubbing. Keep fire-on-release only on an empty track, where hold has a meaning.

### 2.4 Config mode parameters

Your controls: Up/Down choose the parameter, Left/Right change it, Hold Left resets it, Hold Push exits.

| # | Parameter | Values (default first) | Note |
|---|---|---|---|
| 1 | One-shot | Off, On | Yours |
| 2 | Start quantize | Loop, Bar, Beat, Off | Your "quantization stuff" |
| 3 | Auto record sensitivity | Medium, Low, High | On/off stays on Hold Up |
| 4 | Reverse | Off, On | Applied at loop start |
| 5 | Solo | Off, On | Deliberate, so hard to confuse |
| 6 | Length lock to first loop | Off, On | "Sync to beat" idea: later loops become multiples. 🧪 |

---

## 3. Quantize and sync: what to change in Mobius

Your files disagree. The session says `quantize=beat`, while `parameters.xml` and `mobius.xml` say `loop`. Check the value in the Session Editor before testing.

| Setting | Now (session) | Recommended | Pro | Con |
|---|---|---|---|---|
| `recordUnit` | beat | **bar** | Loops always fit 4/4 | No 1-beat loops |
| `recordStart` | recordUnit | **keep** | Starts on the grid | Waits up to one bar |
| `quantize` | beat | **loop** | Changes land cleanly | Feels slower on long loops |
| `muteMode` | continue | **keep** | Unmute stays in time | Does not restart from the top |
| `maxRedo` | 2 | **keep for now** | Enough for one mistake | Short redo history |
| `externalSyncSource` | host | **keep** | FL is the tempo master | First loop cannot set tempo |

**Alternatives for `recordUnit`:** `beat` gives short stutter loops but allows odd lengths. `leaderLoop` makes every loop a multiple of the first, closest to RC-505 loop sync, but depends on which track leads.

**Feedback fix:** add codes for *waiting to record* and *waiting for sound* to `SimFeedback`, and blink them red.

---

## 4. Big sticks, slots and effects

### 4.1 Your design

- **Mic side:** slot 1 mic, slots 2–4 effects.
- **Track side:** slots 1–3 effects, slot 4 the track bus.
- **Normal mode:** Left/Right picks the slot, Up/Down picks the effect (or the mic/track setting).
- **Push:** config mode. **Hold push:** move mode.
- Effects for now: Bypass, Delay (type, time, feedback, level, wet, dry) and Reverb (type, size, decay, level, wet, dry), each with presets.
- Input and track effect lists may differ later.

### 4.2 Knobs ✅ (please confirm)

Eight knobs, eight slots, left to right in signal order. Each knob edits its slot's last selected parameter.

| Big left | Small 1–3 | Small 4–6 | Big right |
|---|---|---|---|
| Mic | Mic FX 1–3 | Track FX 1–3 | Track bus |

### 4.3 Fix the config controls ⚠️

Use **one rule everywhere**, the same as track config:

| Mode | Up / Down | Left / Right | Knob |
|---|---|---|---|
| Normal | Effect | Slot | Parameter value |
| Config | **Parameter** | **Value** (hold to repeat) | Parameter value |

- **Pro:** presets, tempo and ordinary parameters all behave the same.
- **Con:** you change the effect only in normal mode.

### 4.4 Presets

- Left/Right on the Preset parameter loads one and overwrites all parameters.
- Each slot remembers the last preset per effect. After tweaking, the first **Left** reloads it and **Right** goes to the next.
- With only one preset, both reload it.
- The box never saves presets.
- ❓ For storage I suggest a list of values in a file that you edit. You set the sound in FL, and the script prints the numbers to copy. 🧪

⚠️ **Knob rule:** you chose pickup, but your preset text says "apply once the knob moves past the deadzone". That is a jump. Which one? I recommend **pickup** everywhere, with the LED showing which way to turn.

### 4.5 Move mode

| Way to move | Pro | Con |
|---|---|---|
| Copy all values between Patchers | Inserts stay put | Slow, can lose state, needs identical Patchers |
| FL Alt+Left/Right | Built into FL | I found no script function for it |
| **Re-wire the sends** (`setRouteTo`) | Nothing is copied, each effect keeps its settings | The script must remember the order. 🧪 |

**I recommend re-wiring.** Swapping the first and last wraps around, as you asked. Keep the track bus fixed in slot 4. Make move mode stay on after you release the push, then push again to exit.

### 4.6 The track bus (slot 4)

Put it on `Track Out`, so it affects FXed and clean tracks. Ideas:

| Parameter | Controls | Note |
|---|---|---|
| Level | Knob, Left/Right | Master for loops (6.9) |
| Tempo | Left −1, Right +1 | Your move from mic to track |
| Tap tempo | Right taps, Left resets to 120 | Config only |
| Metronome | On/off in config, level by knob | Insert 22 |
| FL play / stop | Left / Right | 6.13 |
| Ghost record | Off, On | Or place it on the mic slot |
| Bus compressor or limiter | Level | Evens out many layers |

### 4.7 Tempo

- Average the **last three taps** (two gaps). A pause over 2 s starts again.
- Calculate in the script and set it with `mixer.setCurrentTempo`.
- ⚠️ **Block tempo changes while any loop exists**, including tempo stored in presets. Flash red instead.

### 4.8 Patcher

- Give surface controls clear names, such as `Delay.Time` or `Reverb.Size`. The script finds them by name, so adding an effect needs little or no code.
- Surface knobs must be activated as Patcher input parameters to be seen by a script.
- 🧪 **Test this first.** One insert, one Patcher, two effects: set values, read them back, switch effect.

---

## 5. Routing

```
Mic (16) → Mic In (17) → Mic FX 1 (18) → FX 2 (19) → FX 3 (20) → Mic Out (21) → Master + Mobius (9)
Mobius (9) → Tracks 1–8
Track → Track In (10) ─────────────────────────────────→ Track Out (15) → Master
Track → Track FX In (11) → FX 1 (12) → FX 2 (13) → FX 3 (14) ↗
```

Effects are now **in series** with wet/dry set per effect. This replaces the old "wet only" rule and the send knobs. Because loops record from `Mic Out`, mic effects are baked into the loop.

### Track FX switch

| Method | Pro | Con |
|---|---|---|
| Turn routes on/off | Simplest | Changes the mixer wiring live, may click 🧪 |
| **Keep both, set send level** | Wiring never changes, could be faded | Script must remember the normal level |

**I recommend send levels** (`setRouteToLevel`). You preferred a switch if there were no downside, and this behaves like one. In both methods, delay and reverb tails ring out.

### Ghost record

Turn off the `Mic Out → Master` route. You will not hear the mic live, so light a clear warning LED.

---

## 6. SuperConfig

✅ **Possible.** The LED board already saves settings in EEPROM, so they survive unplugging.

**Controls:** 5 s Up on tracks 1 + 8 enters. Mic stick Up/Down picks the setting, Left/Right changes it, the big knob sweeps it, Push restores the default. The same 5 s gesture saves and exits. The 8 rings show the value as one long bar.

| Group | Settings |
|---|---|
| Timing | Hold (1 s), super hold (3 s), config hold (5 s), two-stick margin (0.3 s), repeat speed, tap timeout |
| Sticks and knobs | Press %, release %, knob deadzone, pickup on/off |
| LEDs | Brightness, idle brightness, beat flash on/off, intro animation |
| Feel | Snap point (25, 50, 75 %), snap strength |

Keep the power limit (`MAX_MA`) out of this menu. A wrong value could overload the supply.

---

## 7. LEDs (draft for you to edit)

### 7.1 Tracks, normal mode

| State | Ring |
|---|---|
| Empty | Off |
| Waiting to record | Blinking red |
| Waiting for sound | Slow red breathing |
| Recording / playing / dubbing | Red / green / yellow, showing position, no beat flash |
| Muted | Blue, showing position |
| FX send toggled | All rings blink briefly, keeping position |
| Command queued | Ring blinks softly until it happens |

⚠️ You wrote **orange = effect on, white = off**. The current firmware is the reverse. Which do you want?

**What 7.5 means:** with loop quantize, a press can wait several seconds. Without a sign, you may press again. The blink says "got it, coming at the loop end". I recommend it.

**Smoother position:** Mobius reports 10 times a second, too coarse for short loops. The board can estimate between reports using FL's clock. This keeps timing accurate without easing.

### 7.2 Tracks, config mode

| LED | Shows |
|---|---|
| Lower left | Track state, dim, so you never lose it |
| Other three | **Colour** = parameter, **pattern** = value |

| Parameter | Colour | Values on three LEDs |
|---|---|---|
| One-shot | White | off = none, on = all |
| Quantize | Cyan | Off = 0, Beat = 1, Bar = 2, Loop = 3 |
| Auto record sensitivity | Red | Low = 1, Med = 2, High = 3 |
| Reverse | Purple | Chase backwards when on |
| Solo | Gold | All lit when on |
| Length lock | Teal | All lit when on |

### 7.3 Top LEDs

| Situation | Slot LEDs (knob LEDs) | Stick LED |
|---|---|---|
| Normal | Colour = effect: dim white bypass, blue delay, purple reverb. Selected slot is brighter | White; track side flashes green beat, blue bar |
| Config | Selected slot breathes | Magenta |
| Move | Selected slot and target alternate | Amber |
| Turning a knob | Gradient red → green toward the snap point, green → red past it | unchanged |
| List parameter (type, preset) | One colour per choice | unchanged |
| Waiting for pickup | Blink: orange = turn up, cyan = turn down | unchanged |

Effect states should come back from FL (`device.midiOutMsg`) so the LEDs show real values. 🧪

---

## 8. Suggested order for phase 7

| Step | Work | Check |
|---|---|---|
| 7.0 | 🧪 Tests: Patcher from a script, Mobius threshold, Reverse, Divide, RestartOnce | Each works alone |
| 7.1 | Feedback fix, FL transport and drift, bar quantize | Loops line up for 10 minutes |
| 7.2 | Track gestures | Every row in section 2 |
| 7.3 | New mixer routing and FX switch | No doubled signal |
| 7.4 | Slots, knobs, one Patcher, then all | Delay and reverb on one slot first |
| 7.5 | Presets, tempo, move mode | |
| 7.6 | Config modes, SuperConfig, LEDs | Settings survive unplugging |

Also update `PROJECT.md`: its mixer table and control map are now out of date.

---

## 9. Your answers needed

Reply like `Q1 yes, Q2 play`. My recommendation is in brackets.

1. Is the knob-per-slot mapping in 4.2 right? (yes)
2. Up on a muted track? (play)
3. Clear all from track 1 only? (yes)
4. Config mode: Up/Down parameter, Left/Right value? (yes)
5. Pickup everywhere, including after presets? (yes)
6. FX on = orange or white? (orange, as you wrote)
7. Reverse and solo in track config? (yes)
8. Record unit: bar or beat? (bar)
9. Block tempo changes while loops exist? (yes)
10. Track bus fixed in slot 4? (yes)
