# Phase 7l: P7Record without the keyword argument (not tested in Mobius)

[New][`mobius/scripts/P7Record.msl`]
```text
#name P7Record
// Record for the sticks, the UI button and the R key.
// Allowed lengths: 1/8, 1/4, 1/2, 1, 2 ... 64 bars. Sample rate 44100.
var me = trackNumber
var others = 0
in all { if trackNumber != me and trackNumber < 8 and loopFrames > 0 { others = 1 } }

if me == 8 {
  recordUnit = "none"
  Record
}
else if others == 0 {
  // first loop: free length, sets the tempo, then restarts FL on its downbeat
  var stopping = mode == "Record"
  recordUnit = "none"
  Record
  if stopping {
    wait last
    TransportMaster(me)
    wait loop
    MidiOut("control" 15 21 127)
  }
}
else if mode != "Record" {
  recordUnit = "beat"
  Record
}
else {
  var beat = 2646000 / transportTempo
  var len = beat / 2
  if loopFrame > len { len = len * 2 }
  if loopFrame > len { len = len * 2 }
  if loopFrame > len { len = len * 2 }
  if loopFrame > len { len = len * 2 }
  if loopFrame > len { len = len * 2 }
  if loopFrame > len { len = len * 2 }
  if loopFrame > len { len = len * 2 }
  if loopFrame > len { len = len * 2 }
  if loopFrame > len { len = len * 2 }

  if len < beat {
    // 1/8 bar: record one beat, then halve it
    Record
    wait last
    Divide
  }
  else {
    // stop half a beat early; Mobius then ends exactly on the beat
    var ms = (len - beat / 2 - loopFrame) * 1000 / 44100
    if ms > 0 { wait msec ms }
    if mode == "Record" { Record }
  }
}
```

[End]
1 steps ok | New: 1, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 0, DeleteFrom: 0 -> 1 files written, 0 deleted


Good, the lag is solved. Your log shows Mobius has no usable `P7Record` symbol, so I'll check the script's syntax against the Mobius docs.

The docs pages I opened don't confirm the `Record(recordUnit=:none)` syntax 7k used, so I'll write a small patch that avoids it.

The lag was the bridge side, and your Mobius log shows no repeating script errors from `SimFeedback`.

For `P7Record`, the errors say the sticks and button point to a script that Mobius doesn't have. My best guess is that it failed to load because of `recordUnit=:none`. `phase7l.md` sets the value on its own line instead. **It isn't tested in Mobius.**

Save it into `patches\`, then with FL closed:

```powershell
python .apply.py patches\phase7l.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

No board upload is needed.

**Check 1: did it load?** Open FL, open the Mobius window, close FL, then run:

```powershell
(Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -Pattern "Unit install.*P7Re").Count
```

`3` should mean it loaded (Record, Redo and Reverse; the log cuts the names off). `2` means `P7Record` is still rejected.

**Check 2: does it record?** Open FL, start with all tracks empty, press stick 1 Up, make some sound, then press Up again after a few seconds. The ring should go red, then green, and FL's tempo should change.

If check 1 gives `2`, send me the output of this:

```powershell
Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -Pattern "P7Re|Msl|Parse" -Context 0,3
```

Once recording works, we check loop lengths next, then tempo decimals and the downbeat start, and then move on to SuperConfig.