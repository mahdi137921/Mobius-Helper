# Phase 7ad: the FL script triggers SimFeedback (not tested)

Path: FL script -> FL "MIDI Out" channel -> Mobius plugin -> `SimFeedback`.
No sketch upload. No board is touched.

[Edit][ReplaceWith][`mobius/SimFeedback.msl`]
```text
#meta periodic 1

// every 0.1 s, report each track on MIDI channel 16 (15 counting from 0)
```
```text

// run every 0.1 s by a note from the FL script (channel 5, note 60)
// reports each track on MIDI channel 16 (15 counting from 0)
```

[Edit][ReplaceWith][`mobius/apply_settings.ps1`]
```powershell
$feedback = if ($NoFeedback) { "" } else { "SimFeedback" }
Set-Value $default "periodicScriptHigh" $feedback
```
```powershell
Set-Value $default "periodicScriptHigh" ""   # the FL script triggers SimFeedback
```

[Edit][AddAt][`mobius/apply_settings.ps1`][Before]
```powershell
# left over from 7z
```
```powershell
Set-Binding 60 "SimFeedback" 0 5   # sent by the FL script
if ($NoFeedback) {
  foreach ($b in @($base.SelectNodes("Binding[@channel='5'][@value='60']"))) { [void]$base.RemoveChild($b) }
}
```

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
import general
import midi
```
```python
import time

import channels
import general
import midi
```

[Edit][AddAt][`fl/device_LooperController.py`][Before]
```python
def OnMidiMsg(event):
```
```python
TRIGGER_NAME = "Mobius Trigger"  # a MIDI Out channel in the Channel rack
TRIGGER_NOTE = 60
last_report = 0.0


def OnIdle():
    # ask Mobius for the LED data every 0.1 s
    global last_report
    now = time.time()
    if now - last_report < 0.1:
        return
    last_report = now
    for i in range(channels.channelCount(True)):
        if channels.getChannelName(i, True) == TRIGGER_NAME:
            channels.midiNoteOn(i, TRIGGER_NOTE, 0)    # end the last note
            channels.midiNoteOn(i, TRIGGER_NOTE, 100)
            return


```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
Notes filter, tempo, FL restart, track FX, big sticks and knobs |
```
```markdown
Notes filter, tempo, FL restart, track FX, big sticks and knobs, SimFeedback trigger |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
Reports state, position, cycle count every 0.1 s. Keep it tiny |
```
```markdown
Reports state, position, cycle count when the FL script asks (0.1 s). Keep it tiny |
```

[Edit][AddAt][`PROJECT.md`][After]
```markdown
| From FL | - | MIDI clock |
```
```markdown
| FL to Mobius | 5 | Note 60 every 0.1 s runs SimFeedback. MIDI Out channel "Mobius Trigger", port 10, same as the Mobius wrapper input port |
```

[Edit][AddAt][`PROJECT.md`][After]
```markdown
- FL sees only Bypass as a Mobius plugin parameter.
```
```markdown
- 7ad: SimFeedback is run by the FL script, not `#meta periodic`. Being tested.
```

[Edit][AddAt][`docs/phase7.md`][After]
```markdown
- Decided: stay on build 47. No features removed without asking.
```
```markdown
- 7ad: trying the FL script as the SimFeedback trigger.
```

[Edit][AddAt][`Developer.Message.md`][After]
```markdown
Freeing event still on a list
```
```markdown
MslSession: Missing arguments
MslPools: Lingering bindings in pooled stack
MslPools: Lingering inList in pooled stack
```

[Move][`patches/phase7ac.md`][`Patches_Backup/phase7ac.md`]

[End]
12 steps ok | New: 0, Delete: 0, Rename: 0, Move: 1, Duplicate: 0, AddAt: 6, ReplaceWith: 5, DeleteFrom: 0 -> 7 files written, 1 deleted

---

# 1. Apply (FL closed)

```powershell
git add -A
git commit -m "before 7ad"
python .apply.py patches\phase7ad.md . --dry
python .apply.py patches\phase7ad.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

# 2. Set up FL (once)

The menu places are from memory, so they may differ a little in your FL version.

1. Open your project. Press **F6** for the Channel rack.
2. Click **+** at the bottom and choose **MIDI Out**.
3. Right-click the new channel, choose rename, and type exactly `Mobius Trigger`.
4. In the MIDI Out window, set **Port** to `10` and **Channel** to `5`. If 10 is already used in **F10** (MIDI settings), pick a free number.
5. Open Mobius (mixer insert 9). Click the **gear** icon at the top of its window. Set the MIDI **Input port** to the same number.
6. Save the project.

# 3. Test

1. **LEDs.** Record track 1. The ring should show red, then green and move. This shows the new path works.
2. **Freeze.** Record tracks 1, 2 and 3, clear all, repeat 5 times.
3. **Normal use** for 30 minutes, with overdub, mute, halve and undo.

| Result | Meaning and next step |
|---|---|
| LEDs stay dark | Check **View > Script output** for errors, the channel name and both port numbers. If all are right, Mobius is not accepting notes this way. Tell me |
| LEDs work, no freeze | Keep it |
| Freezes again | The trigger was not the cause. Send the lines before `late on a refresh` |

# 4. Undo this patch

Only if you haven't committed since applying:

```powershell
git restore .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

This runs the same Mobius script in a different way, so it may still freeze.
