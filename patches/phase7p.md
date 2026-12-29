# Phase 7p: do not start a calculation with a number (not tested)

[Edit][ReplaceWith][`mobius/scripts/P7Record.msl`]
```text
  var beat = 2646000 / transportTempo
```
```text
  var minute = 2646000
  var beat = minute / transportTempo
```

[End]
1 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 1, DeleteFrom: 0 -> 1 files written, 0 deleted


The test found it. `C22` is the last copy that loaded, and the next one adds line 24:

```
var beat = 2646000 / transportTempo
```

My best explanation is that Mobius mishandles a calculation that starts with a plain number. `phase7p.md` stores the number under a name first. The log errors you found (`Unresolved symbol`, `empty symbol`, `not handled`) all follow from the script not loading.

Save `phase7p.md` into `patches\`, then with FL closed:

```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\probe2.ps1 -Remove
python .apply.py patches\phase7p.md .
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
```

Open FL, open the Mobius window, close FL, and check:

```powershell
(Select-String "$env:LOCALAPPDATA\Circular Labs\Mobius\tracelog.txt" -CaseSensitive -Pattern "^\s*Error:").Count
```

**If it shows `0`**, test recording with all tracks empty:

1. Press stick 1 Up, make some sound, then press Up again after a few seconds. The ring should go red, then green.
2. Note FL's tempo. It should change to match your loop. Check that it looks sensible, because the same quirk could affect the tempo calculation.
3. On an empty track, try the UI Record button.

**If it shows `1` or more**, a line after 24 has a problem too. Those lines haven't been tested together yet. Run `.\mobius\probe2.ps1` again the same way as last time and send me the list and the error.