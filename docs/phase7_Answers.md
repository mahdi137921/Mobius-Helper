# Phase 7: design choices

Answer like: `M1=B, M2=A, add 2.1 2.4, remove 3.2`. Each M is one whole design.
Options change the LED board, control board and FL together.
Plugin and FL feature notes are from memory and unverified; we test before building.

## M1. The big idea (pick first)
| Option | What it is | Pros | Cons |
|---|---|---|---|
| A. RC-505 clone | Stick = the 505 track buttons, big knobs = Input FX / Track FX, memories | Familiar, easy to learn from 505 videos | Ignores what your sticks can do |
| B. Performance looper | A, plus Play mode / Scene mode / Config mode | Best for shows, no laptop | Modes must be learned |
| C. Studio looper | Deep editing on the box | Powerful | Slow and risky on stage |

Recommended: B.

## M2. Track section (8 sticks, rings)
| Option | Up | Down | Left / Right | Push | Pros | Cons |
|---|---|---|---|---|---|---|
| A. Current | Rec/Dub | Mute, hold clear | Undo / Redo | FX send | You know it | No true stop or one-shot |
| B. 505 style | Rec > Play > Dub | Stop, hold clear | Undo, Redo / Reverse | FX on/off | Closest to 505 | Mute-in-time is lost |
| C. Show style | Rec > Play > Dub | Mute, hold clear | Left undo, Right FX send | Select track | Sliders/FX can follow the selected track | Redo moves to hold Left |

Extras: add or skip each.
- 2.1 Rec order Rec>Play>Dub or Rec>Dub>Play. Pro: matches your style. Con: one more setting.
- 2.2 Auto record on mic sound (hold Up, red swipe). Pro: clean first beat. Con: breaths can trigger it.
- 2.3 Quantized start/stop to the bar. Pro: tight loops. Con: feels delayed.
- 2.4 One-shot track (drops, risers). Pro: great for shows. Con: needs a per-track setting.
- 2.5 Reverse. 2.6 Half / double speed. Pro: instant variation. Con: easy to hit by mistake.
- 2.7 Momentary solo on hold. Pro: breakdowns. Con: uses a hold gesture.
- 2.8 Hold Left = clear last overdub layers until the first loop. Con: cannot be taken back after redo is lost.
- 2.9 Fade out instead of hard stop. Pro: smooth endings. Con: slower.
- 2.10 Remove Redo. Pro: frees Right. Con: no way back.

## M3. Effects (big sticks, big knobs, small knobs, Patcher)
| Option | Design | Pros | Cons |
|---|---|---|---|
| A. Plain slots (phase 6) | Plugins in insert slots, up to 10 each | Works now, no Patcher | One parameter per knob turn |
| B. One Patcher per FX insert (6) | All effects inside, Control Surface exposes "Type, P1, P2, Level" | Like 505: same knobs mean the same for every effect | Long setup; script access to the surface needs a test |
| C. One Patcher per effect in slots | Each slot is a preset chain | Easy to edit one effect | Up to 30+ Patchers, more CPU to manage |

Recommended: B, built for one insert first. A script cannot load plugins, so all must be preloaded.

Big knob: 3.1 jumps to knob position (now) / 3.2 pickup (no jumps, but a dead zone)
/ 3.3 relative from where it was (smooth, knob position stops meaning anything).

Big stick: 3.4 Left/Right = FX 1/2/3, Up/Down = effect (now) / 3.5 Up/Down = preset,
Push = on/off (faster on stage, less editing) / 3.6 Hold Push = momentary effect
while held (great for drops).

Effect types. Pick any.
| Effect | FL option | Other option | Note |
|---|---|---|---|
| Delay | Fruity Delay 3 | Valhalla Delay (paid) | Sync to tempo |
| Reverb | Fruity Reeverb 2, LuxeVerb | Valhalla Supermassive (free) | Keep wet only |
| Compressor / punch | Fruity Limiter, Maximus | TDR Kotelnikov (free) | Series, not a send |
| Slicer / stutter | Gross Beat | ShaperBox, Effectrix (paid) | Core 505 sound |
| Vocoder | Vocodex | TAL-Vocoder (free) | Needs a synth carrier |
| Hum to bass | Pitcher MIDI out to a synth (test latency) | Vochlea Dubler 2 (paid) | Latency is the risk |
| Octave down (kick/bass) | Pitcher | Soundtoys Little AlterBoy (paid) | Easier than hum to bass |
| Filter sweep | Love Philter, Fruity Filter | | Very useful for beatbox |
| Distortion | Distructor | CamelCrusher (free, old) | |
| Flanger / phaser / chorus | Stock | | |
| Autotune / harmony | Pitcher | MAutoPitch (free) | |
| Tape stop, beat repeat | Gross Beat | | Momentary |
| Riser / freeze | | Freeze reverb | For build-ups |

## M4. Mic channel
| Option | Design | Pros | Cons |
|---|---|---|---|
| A. Mic as 4th bank | Mic FX banks: 0 = Mic (level, pan, gate, comp), 1-3 = effects | Your idea, no new controls | The 3 small LEDs need a 4th look (all off or white) |
| B. Mic config | Hold mic stick Push: 3 small knobs become level, pan, gate | Direct | Sends are frozen while in config |
| C. Fixed | Mic big knob = level, config = pan | Fastest access | Big knob no longer edits effects |

Also: 4.1 mic mute on a hold (stops room noise). 4.2 noise gate preset switch (quiet/loud venue).
4.3 input monitor off. 4.4 clip warning on the LEDs (needs FL to send levels).

## M5. Tempo
| Option | Design | Pros | Cons |
|---|---|---|---|
| A. Tap mode | Hold a combo, tap a stick Up, exit | No accidental taps | A mode to leave |
| B. Tap anytime | Hold track big stick Push, tap Down | Quick | Easier to mistrigger |
| C. First loop sets tempo | Like the 505 | Most natural for beatbox | Needs Mobius to drive FL tempo, must test |

Add: 5.1 metronome on/off, 5.2 metronome level on a knob, 5.3 tempo +/- 1,
5.4 count-in, 5.5 lock tempo after first loop, 5.6 beat flash on one LED only.

## M6. Sliders, knobs, scenes
- 6.1 Sliders = track volume (now). 6.2 Sliders get a second layer (pan or FX send). Pro: more control. Con: values jump unless pickup.
- 6.3 Scenes: save which tracks play, recall on a bar. Pro: verse/chorus. Con: needs a mode.
- 6.4 All start / all stop. 6.5 All clear (long hold, two sticks). 6.6 Mute all but drums.
- 6.7 Song memories (tempo + FX presets). Pro: set list. Con: much more FL work.
- 6.8 Master filter on a knob. 6.9 Master volume. 6.10 Panic: stop all sound, delay tails too.
- 6.11 Record the whole show in FL. 6.12 Save loops to files. 6.13 FL play/stop.
- 6.14 Lock mode: ignore knobs or clears during a show.

## M7. LED colours (red rec, yellow dub, green play stay)
| State | A. Calm 505 | B. Vivid | C. Stage (dim idle) |
|---|---|---|---|
| Muted/stopped with a loop | dim white | blue (now) | dim green |
| Empty | off | faint purple | off |
| FX banks 1/2/3 | cyan/cyan/cyan by position | cyan/magenta/lime | white by position |
| Config mode | magenta (now) | magenta breathing | amber blink |
| Selected track | white corner | white pulse | bright ring |

A pro: clean. Con: less to see. B pro: readable. Con: busy. C pro: good in the dark. Con: weak in daylight.

Also: 7.1 ring shows smooth loop position instead of 8 steps. 7.2 ring shows volume while a slider moves.
7.3 big knob area shows the value while turning (only 1-4 LEDs, so rough).
7.4 effect on/off shown steadily (needs FL to report back). 7.5 bar-end warning before a queued change.
7.6 brightness setting. 7.7 choose intro animation: rainbow (now) / heartbeat / none.




M1:
B
M2:
B
2.1: Rec>Play>Dub
2.2: yes (no problem)
2.3: On quantization we need to tweak the mobius to feel how i like it (more like the rc-505) but also yeah
2.4: yes (we should talk about his one more)
2.5: its nice (but i dont want it to fuck up the timing so it should not reverse from where it is (it should reverse the whole thing (aka if it was at 30% and we hit reverse it should not reverse and go back to 29-28-27 it should reverse the whole loop and continue to 100% (aka only the audio is reversed now how we loop it (in this case reversing wont make the loop off timing))))) (also we need to talk about this one more)
2.6: half/double is good but not speed (it should cut the track in half or double it and put it in front (like if we prefectly looped it twice)) (also more talk on this)
2.7: not bad (but im not sure how to implement it that it wont be confusing)
2.8: nah...
2.9: nah...
2.10 nah...
2.11: holding down for full 1 second is doing the hold (lets have a super hold that triggers on 3s (and for down on first we put it to do global reset (aka clear all tracks)) (also we can use this feature to tap into diffrent modes?))
2.13: we should make the leds be more usefull (they should give more info (specially when we are intrating with the device (also much more talk about this)))
M3: