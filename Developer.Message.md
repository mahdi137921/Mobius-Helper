# Mobius 3 build 47: intermittent hang with MSL scripts (VST3 in FL Studio)

Hi, I'm building a hardware looper controller on Mobius 3 and hit an intermittent hang.

**Host:** FL Studio on Windows 11, sample rate 44100, block size 256

**Setup:** 8 tracks. A periodic script loops `in all` and sends 3 MIDI CCs per track.
Other scripts run from MIDI notes and use `wait last`, `wait loop`, `wait cycle`, `wait msec`.

**Symptom:** Mobius stops responding and the log repeats
`Supervisor: Mobius is late on a refresh request`.

**Errors seen in traces**
```
MslPools: Lingering child result in pooled stack
MslSession: Reference to unresolved symbol pos     (pos is declared)
MslSession: Reference to unresolved symbol lead    (lead is declared)
MslSession: Missing operand
MidiOut: Invalid status 15
Freeing event still on a list
MslSession: Missing arguments
MslPools: Lingering bindings in pooled stack
MslPools: Lingering inList in pooled stack
```

It still happens after removing all variables from the periodic script, and after
replacing `wait loop` with `wait msec`. I have not seen it with the periodic script off.

I can send the traces, scripts and session file. Thank you!