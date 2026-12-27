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




M1:B
M2:B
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
M3:B
Big knob: 3.2
Big Stick: None (im thinking about somthing diffrent)
also there is going to be a change in all of our routing (Pushing the dry signal to the out is dumb so Mic should Go to the Fx1 then fx1 to fx2 then fx2 to fx3 then fx3 to the out (Same goes for the tracks tracks should go to `Track FX In` or `Tracks In` Based on if they should be FXed or then `Track FX In` should go to `Track FX 1` then `Track FX 1` to `Track FX 2` then `Track FX 2` to `Track FX 3` then `Track FX 3` to `Track Out` also the normal (non Fxed tracks from `Tracks Int` should go to `Track Out`)) (im not sure whats the best strategy for routing between (pre routing the all tracks both to the `Track FX In` or `Tracks In` and changing the ammount of gain from -100db (off) to 0db (on) or just switching in realtime))) (thats for routing (now we can set if we want to have dry or not on each effect))
Also for patcher... (so both 3 fx for input and tracks (all the 6))
should each have a patcher that on Input i will have a list and for output i will have another (they will be mostly similar but for example wed dont want any hum to base on tracks and probably no beat repeat repeat on input (thats a decision by me for later))
anyways so... each one will have a patcher
Also the mic should have a patcher too
On mic we would have 4 slots (mic itself then 1-3 fx) and on track we have 3 slots (1-3 fxs)
On mic patcher we would have a list of fx that we we config in a way to give us access to 
0.presets (same as the delay (also note that we might have tempo on presets so it shold apply that too))
1.loudness (level)
2.Pan 
3.any other effect that we might need for mic configuration (like gate, compressor, etc)
4.the last would be tempo (Not selectable in normal mode) (only in config mode pressing left would reset the tempo to 120bpm and tapping the right would send out tap to FL tap-to-tempo-thing (aka setting the tempo after the third tap (averaging 1-3 taps (if the 4th or 5th happens we will ignore the 1st and will avarage 2-3-4 or 3-4-5))))
on each mic fx pathcer we would have a list of FX configured to give us access to their parameters that are listed below
0- Bypass
    no parameters but when its selected it will just forward the signal to the next (aka no prossessing on the signal)
    (when all 3 are at bypass the signal will go to the output as a dry mic signal) 
1- Delay (the list below is not optimized nor well thought out but its a starting point)
    0. Preset (Not selectable in normal mode) (Only in config mode pushing right/left will select one of our presets (we will make the presets by hand (Not the effect default presets tho (Well i might copy some of them if i like and also might tweak them and put them as our preset tho)) (note that if we select a preset it should apply all the paramtets but changing those parameters should note save it in the preset (presets are only configed in FL studio manually not from the Led/Controll board ever) Also lets say we select right fro the first time (we should select the first preset that we have (and setting what preset we used on this `fx 1-3 slot` to `1`) and then we go and change some parameters of each effect or even close the config mode) when we come back to the presets by doing up/down in config mode a left stick should select the last preset and a right should select preset `2` (if for some reason we only have 1 preset on an effect we should select it again no matter left/right))) also note that selecting presets should overwrite the paramters) (also in this mode rotating the knob should do nothing (but lets say we do rotate the knob to 20%) if on delay on size we have it on 50% if we go to it we should not set it to 20% (just bc the knob is in that position) but if we rotate the knob more than the deadzone then we should set it)
    1. type
    2. time
    3. feedback
    4. level
    5. wet output
    6. dry output
2- Reverb (the list below is not optimized nor well thought out but its a starting point)
    0. Preset (same as delay (tbh the functionliy of presets should be the same for all effects))
    1. type
    2. size
    3. decay
    4. level
    5. wet output
    6. dry output
3- we wont have any other for now (we just want to make sure the functionality works then we will add more)

on Normal mode (Default):
    the stick (left/right): will select 1-4/1-3 (mic/track)
    the stick (up/down) (on Fx ones (mic 1-3, track 1-3)): will set the patcher to use the previous/next fx (Only (not using more that 1 fx at a time)) and also selects its recently selected parameter (to be used by its knob) (if none was selected before we go on the first parameter by default)
    the stick (up/down) (on mic/track): will just select the patcher effect (laudness, pan, any other effect that we might need for mic/track configuration)
    Each knob (Big mic ,mic small 1, mic small 2, mic small 3, track small 1, track small 2, track small 3, Big Track) should control its own parameter (so no more big knob controlling the parameter for selected effect (and also no more small knobs controlling the volume of the fx 1-3 sends (they all should be sending 0db to next all the time)))    
on Config mode (when we push the stick down (Press) on each slot) (it really depends what slot 1-4 we were on before going to config mode):
    the stick (up/down) will set the patcher to use the previous/next fx (Only (not using more that 1 fx at a time)) also selects its recently selected parameter (to be used by its knob) (if none was selected before we go on the first parameter by default)
    the stick (left/right) will select diffrent parameters of the effect to be used by the knob (those like )
    each knob will be same as normal mode in here
on Move mode (When we hold the stick down (Hold) on each slot)
    the stick (left/right) will move the selected slot to the left/right (so for example if we hold the mic stick down for 1 second on slot 2 (fx 1) and then we move the stick left it will swap the fx 1 slot with the mic slot (slot 1) and if we do it again it should swap the mic slot with fx 1 (the new 2 slot that is in 1 slot) to the left (well ther is no left so it will swap it with the fx 3 slot) also note that i want it to work good so not sure if its better to fully swap what we know of an slot (last selected parameter, last selected effect, last selected preset, etc + The whole fx paramters of that slot and swapp it with the other slot or just change what we know if the slots and swap them in our memory of them and use the FL fucntinalyu Alt+right / Alt+left to swap them) but at the end it should do what i said)

also im not sure if is it good to also have 1-4 for track (so fx 1-3 then the track itself (just for consistancy (but im not sure what usable functionality/config we can put there (so lets do that and also hit me up with ideas for that too))))

M4: None i already explained above how it should work
4.1: nah
4.2: we might have it in presets of mic slot
4.3: nah
4.4: nah

M5: already told you how we do it
5.1: hmm... that would be a nice thing to put in track slot as a config mode only
5.2: maybe on the same config mode only but when on config we can also set the level of the metronome too (or we can let the knob control work only on normal mode and on/off would be only on config mode (just for the sake of consistency))
5.3: thats also a good idea but lets have it implemented also maybe its better to move the tempo tap and also the tempo +/- 1 to the track instead of mic
5.4: nah no count-in
5.5: it is by default 
5.6: yeah lets have the beat/bar (green/Blue) Flash only on Track Stick LED (The flash on all loops is really annoying (so removing the flash of beat on loops will make it much more smoother))

6.1: nah sliders are only for volume
6.3: nah seems not that usefull to me
6.4: lets make the hold up of tack stick to be all start all and hold down to be all stop all 
6.5 holding down for 3 second of the first track should clear all tracks (aka global clear) (note that holding down for 1 second (before the 3 second happens) should also clear the first track tho) (also ammount of super hold (the 3 second hold) should be configurable without having to reflash the firmware (also im thinking for configing the config varrialbels is there a way to do it like holding both the track1 abd track8 stick down for 5 seconds and we can tap into SuperConfig mode and in there you give me ability to change the ammount stuff in it with mic/track big sticsk and also their knobs (some how) (and will it save after i hold both track 1 and track 8 down for 5 second agian and when the usb is out and in again will it load the new config ? Is this possible?)))
6.6: nah not usefull to me
6.7: ill just save as a new project if i want to have a track specific preset (so no need for this)
6.8: nah
6.9: maybe on one of the tracks stick things like the tempo and other stuff
6.10: nah
6.11: i will do it in FL studio by hand if i wanted
6.12: nah
6.13: would be nice to have on the track stick
6.14: nah
6.15: GhostRecording: i want this to let us send mic out only to mobius

Also new mixer that i already configged:
## 11. FL mixer
| Insert | Name | Sends to |
|---|---|---|
| 1-8 | Track 1-8 | Track Out, Track FX In |
| 9 | Mobius | Tracks 1-8 |
| 10 | Track In | Track Out |
| 11 | Track In (FX) | Track FX 1 |
| 12 | Track FX 1 | Track FX 2 |
| 13 | Track FX 2 | Track FX 3 |
| 14 | Track FX 3 | Track Out |
| 15 | Track Out | Master |
| 16 | Mic | Mic In |
| 17 | Mic In | Mic FX 1 |
| 18 | Mic FX 1 | Mic FX 2 |
| 19 | Mic FX 2 | Mic FX 3 |
| 20 | Mic FX 3 | Mic Out |
| 21 | Mic Out | Master, Mobius |
| 22 | Metronome | Master |

Before we go for M7 Let me tell you what i want for the track 1-8 sticks to do


M7: we have a lot in here to discuss
thses are what im thinking of for the track 1-8 sticks :
Normal Mode:
    Up:
        one shot mode (off):
            when empty: Record
            when recording: stop recording (aka play)
            when playing: Overdub
            when overdubbing: stop overdubbing (aka play)
        one shot mode (on):
            when empty: Record
            when recording: stop recording (aka play) (and imidielty stop playing (aka mute))
            when playing: starts from the begining (aka play from start)
            when overdubbing: there is no overdubbing in one shot mode (we should put the track into `oneshot mode off` then overdubbing and then stop overdubbing and then put back to `oneshot mode on` so we would play the overdub on each spamm)
    Down:
        one shot mode (off):
            when empty: nothing
            when recording: stop recording (aka play) (and imidielty stop playing (aka mute))
            when overdubbing: stop overdubbing (aka play) (and imidielty stop playing (aka mute))
            when playing: stop playing (aka mute)
        one shot mode (on):
            when empty: nothing
            when recording: stop recording (aka play) (and imidielty stop playing (aka mute))
            when playing: stop playing (aka mute)
            when overdubbing: as i said there is no overdubbing in one shot mode (so it will not happen (i mean there is a possiblity that user goes to overdub mode and the put the track into one shot mode (witch is dumb) but then we should stop overdubbing and stop playing (aka mute) (like normal)))
    Left:
        one shot mode (on/off):
            Undo
    Right:
        one shot mode (on/off):
            Redo
    Push:
        one shot mode (on/off):
            Toggles the FX send on/off (toggles if this track will send its singlal to the `Track FX In` or to `Track In` (By default its `Track In`) (also like i said we should decide on volume controll `0` -> `-100db` or a simple switch (and pros/cons of each (if there is non then i think switch is better))))
    Hold Up (for 1 second):
        one shot mode (off):
        Toggles the auto record on mic sound : (not sure if this is a feature of mobius or not (if it is lets use it if its not we should send the record ourself if we see a mic singal out of mic out))
        one shot mode (on):
            we wont have auto record on oneshot mode
    Hold Down (for 1 second):
        one shot mode (on/off):
            Clears the track
    Hold Left (for 1 second):
        one shot mode (on/off):
            Half beat (slices the track in two and only keeps the first half and will remove the rest (making the loop track half as long))
    Hold Right (for 1 second):
        one shot mode (on/off):
            Double beat (doubles the track and puts it in front of the original track (making the loop track 2 times longer))
    Hold push (for 1 second):
        Toggles the normal mode to config mode (note that its a mode that applies to all tracks)
    SuperHold Up (for 3 second): -
    SuperHold Down (for 3 second):
        one shot mode (on/off):
            Clears all tracks (aka global clear)
    SuperHold Left (for 3 second): - 
    SuperHold Right (for 3 second): -
    ConfigHold Up (this should happon only when both Track1 and Track8 are doing the ConfigHold Up action at the same time (lets put a little bit margin bc it might not be preffect timing but theu both should be holding up for 5 second to go to config mode)) (for 5 second): 
        one shot mode (on/off):
            Send us to a SuperConfig mode where we can change the value of the configs that are available to be setted in the board (we should add as much as it makes sense (like the timings stuff, the brightness of leds, deadzone stuff, and so more... (give me your ideas on this)))
    ConfigHold Down (for 5 second):
        one shot mode (on/off):
            Clears all tracks (aka global clear) + Set all tracks parameters to default
    
Config Mode:
    on config mode we will have some parameters for each track that we can change (and when we go into config mode we will select the previously selected parameter of the track (if none was selected before we go on the first parameter by default))
    Hold push (for 1 second):
        Toggles the config mode back to normal mode
    Up: 
        selects the previous parameter of the track (if non will go to the last parameter)
    Down: 
        selects the next parameter of the track (if non will go to the first parameter)
    Left: 
        sets the selected parameter to its previous value (if non will go to the last value)
    Right: 
        sets the selected parameter to its next value (if non will go to the first value)
    Hold Left: 
        sets the selected parameter to its default value
    the parameters and their values are:
    1. one shot mode: 
        off (default)
        on
    2. quantization sutff (not sure we need more thinking in here (we need to check how mobius handles this both from the docs and from testing it by hand (cues maybe there are some featues that is not documented in the docs)))
    3. sync to beat (not sure again)
    4. more parameters (not sure again)


Now for the Leds:
Basicaly i want to leds shows much more info to us (they are heavily under used atm)
but
7.1: nah
7.2: nah (i didnt mean this type of info (i mean when we are in config mode or when swtiching the Fx or...))
7.3: nah (but for the parameters of the effect we might want to have diffrent modes as values (slectable values (witch we will use left/right to put them (Holding left/right can spamm untill we are still holding it down in config mode tho) and we can show the ammount of if value is changed (we can have a red to green gradiant for there is a snapping point it can shift to like if we have a parameter that goes from 0-100% and we have a snapping point at 50% then we can have the led show red to green gradiant from 0-50% and then green to red gradiant from 50%-100% (and we can have the snapping point be configurable too (like if we want it to snap at 25% or 75% or any other value) also we should talk more about this)))))
7.4: yeah FL needs to report back for this (we want actual data not guessing)
7.5: not sure what you mean exacly but doesnt seem that usefull (explain i might change my mind)
7.6: yeah i told you about it above
7.7: yeah we can put in superconfig

also let me tell you roughly what i want for the track 1-8 abd the other leds to do:

track 1-8 (Rings)

    Normal Mode:
        when empty: black (nothing) (except if muted then dim blue)
        when recording: red (rec) (and showing the position of the loop (but without the annoyting flashes (also dont want it to smooth bc i want the timing (so dont add any ease to it (for now (a tiny ease might be okay tho so we should try untill i see it))))))
        when playing: green (play) (and showing position)
        when overdubbing: yellow (dub) (and showing position)
        when added/removes to/from fx send: (all tracks should blink their color (orange if their effect is on and white if theie effec is off) (all  while showing position))
        when muted: blue (muted) (and showing position)
        ow... at the time of wring this i just realized that mobius doesnt have a stop... also not sure if it supports one shot (it might)
    Config mode: (you need to come up with ideas for showing both config of 1-8 tracks and the normal/config of the top leds (the stick/knob leds) to be more meaniingfull) (so you write them and ill edit before appling)

also im sending you the filse in the `C:\Users\Crysys\AppData\Local\Circular Labs\Mobius` in `MobiusAppDataFolder` so you can take a look at what is in there and also ill send you the doc git of the mobius too so what you recommend we change to get a better result (and what are other options and pros/cons of those options and pros/cons of what you recommend)

also right now i dont want any code edits...
only i want a summary of all we discussed (you old recomendations and my answers) and your new reconmendations
