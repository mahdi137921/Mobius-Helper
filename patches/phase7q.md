# Phase 7q: print the tempo FL receives (diagnostic, not tested)

[Edit][ReplaceWith][`fl/device_LooperController.py`]
```python
    last_tempo = millibpm
```
```python
    last_tempo = millibpm
    print("tempo received", millibpm / 1000)
```

[End]
1 steps ok | New: 0, Delete: 0, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 1, DeleteFrom: 0 -> 1 files written, 0 deleted

Good to hear recording works. FL does accept decimals, and since 7k the chain is meant to send two of them (Mobius script → board → FL script), so we shouldn't need to round either side. If FL shows a whole number, something is dropping them.

My guess is that Mobius gives the script a whole number, but I haven't confirmed it. This small patch makes FL print what it receives, so we can see.

Save it into `patches\`, then with FL closed:

```powershell
python .apply.py patches\phase7q.md .
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

Then:

1. Open FL, then open **View > Script output**.
2. With all tracks empty, record a first loop of a few seconds on stick 1.
3. Note three things: the tempo **Mobius** shows, the tempo **FL** shows, and the `tempo received` line in Script output.

For example, if Mobius shows 98.7:

| FL prints | Where the decimals are lost |
|---|---|
| `98.0` or `99.0` | Before FL, most likely in what Mobius gives the script |
| `98.7`, but FL shows a whole number | On the FL side |
| Nothing | The new tempo messages aren't arriving |

If Mobius only gives the script whole numbers, the next thing to try is **calculating the exact tempo from the loop's length**, which keeps the decimals on both sides. I'd try that before rounding Mobius. Changing its tempo after recording might leave the loop and the tempo out of step, though I haven't tested that.
