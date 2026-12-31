# Mobius 3: intermittent hang/crash with MSL scripts (VST in FL Studio)

Hi, I'm building a hardware looper controller on Mobius 3 and hit an intermittent crash.

**Build:** (fill in your Mobius build number)
**Host:** FL Studio on Windows 11, sample rate 44100
**Symptom:** Mobius stops responding. Bridged, `ilbridge.exe` fails reading address 0x88. Unbridged, all of FL Studio crashes.

**Setup**
- 8 tracks. A periodic script (`#meta periodic 1`, set as periodicScriptHigh) loops `in all` and sends 3 MIDI CCs per track.
- Scripts run from MIDI notes; some use `wait last`, `wait loop`, `wait cycle` and `wait msec`.
- One track is used as a one-shot with `RestartOnce`, with Mute and RestartOnce quantize off.

**What I have seen**
- With the periodic script off: no crash in my tests.
- With it on: sometimes crashes, sometimes runs 30 minutes without one.
- With no waiting scripts and the periodic script on: no crash in a short test.

**Log lines near the hang**
```
ERROR: Loop: Ignoring transfer of active event during switch!
EventManager: Add event Mute(MuteOn) 27904
EventManager: Add event JumpPlay( ) 27392
Loop: Switching to loop 1
Remove event JumpPlay( ) 15616
ERROR: Freeing event still on a list!
...
ERROR: MslSession: Missing operand
```

"Freeing event still on a list" appears where `RestartOnce` is pressed again while the one-shot is still playing. I don't know whether that or "Missing operand" causes the crash.

I can send the full trace log, my scripts and my session file. Thank you!