# Phase 7r: tempo decimals from the loop length (not tested in Mobius)

[New][`mobius/SimFeedback.msl`]
```text
#name SimFeedback
#meta periodic 1

// every 0.1 s, report each track on MIDI channel 16 (15 counting from 0)
// CC 1-8 = state, CC 11-18 = loop position, CC 19/20 = tempo
// state: 0 empty, 1 record, 2 overdub, 3 mute, 4 play, 5 waiting
var f = 0
in all {
  var code = 4
  if mode == "Reset" { code = 0 }
  else if mode == "Record" { code = 1 }
  else if mode == "Overdub" { code = 2 }
  else if mode == "Mute" { code = 3 }
  else if mode == "Synchronize" or mode == "Threshold" { code = 5 }

  // an empty track that was muted in advance is still empty
  if loopFrames == 0 and mode == "Mute" { code = 0 }

  var pos = 0
  if loopFrames > 0 { pos = ScaleRange(loopFrame loopFrames 127) }

  MidiOut("control" 15 trackNumber code)
  MidiOut("control" 15 (trackNumber + 10) pos)

  // shortest finished loop on tracks 1-7 (track 8 has its own timing)
  if trackNumber < 8 and loopFrames > 0 and mode != "Record" {
    if f == 0 or loopFrames < f { f = loopFrames }
  }
}

// Scripts seem to get only a whole transportTempo, so work out the
// exact one from the loop: count its half beats, then divide.
// Sample rate 44100. tenths = tempo * 10.
var tenths = transportTempo * 10
if f > 0 {
  // long loops: halve down to 16 beats or less
  var size = f * transportTempo
  if size > 42336000 { f = f / 2 size = size / 2 }
  if size > 42336000 { f = f / 2 size = size / 2 }
  if size > 42336000 { f = f / 2 size = size / 2 }
  if size > 42336000 { f = f / 2 size = size / 2 }

  var q = size + 661500
  q = q / 1323000
  var n = 0
  if q >= 32 { q = q - 32 n = n + 32 }
  if q >= 16 { q = q - 16 n = n + 16 }
  if q >= 8 { q = q - 8 n = n + 8 }
  if q >= 4 { q = q - 4 n = n + 4 }
  if q >= 2 { q = q - 2 n = n + 2 }
  if q >= 1 { n = n + 1 }

  if n > 0 {
    var exact = n * 13230000
    exact = exact / f
    var above = exact - tenths
    var below = tenths - exact
    // only accept a result close to what Mobius reports
    if above <= 15 and below <= 15 { tenths = exact }
  }
}

if tenths >= 600 and tenths <= 1870 {
  var t = tenths * 10
  t = t - 6000
  var hi = 0
  if t >= 8192 { t = t - 8192 hi = hi + 64 }
  if t >= 4096 { t = t - 4096 hi = hi + 32 }
  if t >= 2048 { t = t - 2048 hi = hi + 16 }
  if t >= 1024 { t = t - 1024 hi = hi + 8 }
  if t >= 512 { t = t - 512 hi = hi + 4 }
  if t >= 256 { t = t - 256 hi = hi + 2 }
  if t >= 128 { t = t - 128 hi = hi + 1 }
  MidiOut("control" 15 19 hi)
  MidiOut("control" 15 20 t)
}
```

[End]
1 steps ok | New: 1, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 0, DeleteFrom: 0 -> 1 files written, 0 deleted


That settles it: Mobius shows 118.4, but FL receives 118.0, so the decimals are lost before FL. The likely cause is that the script reading Mobius's tempo only gets a whole number. So `phase7r.md` calculates the tempo from the loop's length in samples instead, and uses the whole number only as a guide. Mobius stays unrounded.

Save it into `patches\`, close FL, and run this. The first line keeps a copy of the working script.

```powershell
Copy-Item .\mobius\SimFeedback.msl .\mobius\SimFeedback.bak
python .apply.py patches\phase7r.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

Then check, one at a time:

1. **Rings:** open FL and record a first loop. The ring should still go red, then green, with no new lag.
2. **Tempo:** compare Mobius with FL. For 118.4 in Mobius, FL should show about 118.4.
3. **Errors:** close FL and run this. It should show `0`.

```powershell
(Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -CaseSensitive -Pattern "^\s*Error:").Count
```

If the rings stop working or the lag comes back, restore the old script:

```powershell
Copy-Item .\mobius\SimFeedback.bak .\mobius\SimFeedback.msl -Force
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

I checked the arithmetic in a simulation for 80-160 BPM, but not in Mobius. FL gets at least one decimal, which matches what Mobius shows. If FL still shows a whole number, send me the `tempo received` line from Script output.