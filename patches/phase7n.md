# Phase 7n: P7Record without brackets in the wait calculation (not tested)

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
    var ms = (len - beat / 2 - loopFrame) * 1000 / 44100
    if ms > 0 { wait msec ms }
```
```text
    var half = beat / 2
    var remain = len - half
    remain = remain - loopFrame
    var ms = remain * 1000
    ms = ms / 44100
    if ms > 0 { wait msec ms }
```

[Delete][`mobius/probe.ps1`]

[End]
2 steps ok | New: 0, Delete: 1, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 1, DeleteFrom: 0 -> 1 files written, 1 deleted

That found it: the blank entry right after `A2` is the failed test, which by load order is `A3`. It's the only test that failed, and it matches the line in `P7Record` that starts with a bracket, `(len - beat / 2 - loopFrame) * 1000`. `phase7n.md` does the same calculation one step at a time, with no brackets.

The buttons are expected to stay broken until `P7Record` loads.

Save `phase7n.md` into `patches\`, close FL, and run these **in this order**. The first line removes the test scripts, and the patch then deletes the test tool itself.

```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\probe.ps1 -Remove
python .apply.py patches\phase7n.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

Open FL, open the Mobius window, close FL, and check:

```powershell
(Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -CaseSensitive -Pattern "^\s*Error:").Count
```

- **`0`:** open FL, start with all tracks empty, press stick 1 Up, make some sound, and press Up again. The ring should go red, then green. Then try the UI Record button on an empty track.
- **`1` or more:** send me the output of the longer `Select-String` command from last time.

This fix isn't tested in Mobius yet. Loading is only the first step, so tell me what you see when you record, even if it half works.