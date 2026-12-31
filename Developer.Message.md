# Mobius 3: hang when an MSL script resumes from `wait loop` (VST in FL Studio)

Hi, I'm building a hardware looper controller on Mobius 3 and hit an intermittent hang.

**Build:** (fill in your Mobius build number)
**Host:** FL Studio on Windows 11, sample rate 44100

**Sequence**
1. A script ends the first recording (`Record`, `wait last`).
2. It calls `TransportMaster(trackNumber)`, then `wait loop`.
3. When the wait finishes, Mobius sometimes hangs. It worked 5 times, then hung on the 6th.

**Last lines of the trace**
```
Transport: Starting unitPlayHead 0 unitLength 20736
LogicalTrack::mslWait loop
EventManager: Add event Script( ) 0
TrackManager: MslWait scheduled at frame 0
E: Script 0
Supervisor: Mobius is late on a refresh request   (repeats forever)
```

A periodic script (`#meta periodic 1`, every 0.1 s) is also running. I have not seen the hang with it off.

In one trace I also got these errors, although `pos` is declared in that periodic script:
```
ERROR: MslSession: Reference to unresolved symbol pos
ERROR: MslSession: Missing operand
```

I can send the full traces, scripts and session file. Thank you!