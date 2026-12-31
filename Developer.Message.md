# Mobius 3 build 47: intermittent hang with MSL scripts (VST3 in FL Studio)

Hi, I'm building a hardware looper controller on Mobius 3 and hit an intermittent hang.

**Host:** FL Studio on Windows 11, sample rate 44100, block size 256

**Setup:** 8 tracks. A status script (`SimFeedback`) runs every 0.1 s, loops `in all`
and sends 3 MIDI CCs per track. Other scripts run from MIDI notes and use
`wait last`, `wait loop`, `wait cycle` and `wait msec`.

**Symptom:** Mobius stops responding and the log repeats
`Supervisor: Mobius is late on a refresh request`.

**Errors seen in traces**
```
MslPools: Lingering child result in pooled stack
MslPools: Lingering bindings in pooled stack
MslPools: Lingering inList in pooled stack
MslSession: Reference to unresolved symbol pos     (pos is declared)
MslSession: Reference to unresolved symbol lead    (lead is declared)
MslSession: Missing operand
MslSession: Missing arguments
MidiOut: Invalid status 15
Freeing event still on a list
```

**What I tried**
- It hangs with `SimFeedback` run by `#meta periodic`, and also when the same
  script is run by a MIDI note every 0.1 s.
- It hangs after removing all variables from `SimFeedback`.
- It hangs after replacing `wait loop` with `wait msec` in the recording script.
- I have not seen it with `SimFeedback` off (short tests only).

**One hang happened right after a script started `wait loop`**
```
LogicalTrack::mslWait loop
EventManager: Add event Script( ) 0
TrackManager: MslWait scheduled at frame 0
```

**Another happened while recording, with no `wait loop` involved**
```
MslSession: Missing arguments
MslSession: Missing operand
...
(recording tracks 1, 2 and 3)
MslPools: Lingering bindings in pooled stack
MslPools: Lingering inList in pooled stack
Supervisor: Mobius is late on a refresh request
```

I can send the full traces, scripts and session file. Thank you!