# Phase 7an (NOT tested, NOT compiled, NOT dry-run)
## this is note only, not a patch
[End]
19 steps ok | New: 7, Delete: 4, Rename: 0, Move: 1, Duplicate: 0, AddAt: 3, ReplaceWith: 4, DeleteFrom: 0 -> 10 files written, 5 deleted

---

# Summary

**Upload failure (likely cause, not proven).** To upload, the board leaves a "restart key" in RAM. Older bootloaders keep it at address 0x0800. Your running sketch is big enough (about 2000 bytes of RAM) to overwrite that address before the restart happens.
- The new firmware has its own `BOOT!` restart, which cannot be overwritten.
- `upload.ps1` has `-Replug` to get past the old firmware.

**Moved to the FL script:** all menus and values (track, mic, bus, SuperConfig editing), effects, presets and tempo. I used the FL script as the bridge, so there is no new program. The box keeps gestures, track actions, LED animation and SuperConfig values.

**Added**
- Play/Stop all on the Track Bus, without config.
- Push both big sticks for 5 s to reset values.
- Effect choice (Bypass, Delay, Reverb), effect values, presets, colours.
- Tempo source, tempo and tap.

**Changed**
- Left is now off and Right is on everywhere.
- Small knobs set the Wet of their slot.
- In effect config, Left/Right changes the value. Bypass replaces off.
- The intro animation lost the ring spin, to save space.
- **Your saved track settings start from default once**, because they now live in FL.

**Files:** deleted the stale `phase7_summary_v2.md` and old copies in `patches/`, and moved 7am to the backup. I left `arduino/` alone because I haven't seen its contents.

# How to config
Full steps are in `docs/Patcher.Config.md`. In short:
1. In F10, give the Arduino Leonardo input and output the **same port number**.
2. Each FX insert gets a Delay Patcher and a Reverb Patcher.
3. Name the surface controls exactly, then link them to the plugin.

# How to test
Do these in order and stop at the first failure.

## Apply (FL closed)
Save this file as `patches\phase7an.md`.
```powershell
git add -A; git commit -m "before 7an"
python .apply.py patches\phase7an.md . --dry
python .apply.py patches\phase7an.md .
powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -CompileOnly
```
**Check:** it compiles. Send me the "Global variables" line. It should be below 2002, ideally under 1792.

## Upload
1. Run `powershell -ExecutionPolicy Bypass -File .\upload.ps1 brain -Replug`.
2. Unplug the box's USB, press Enter, plug it in.
3. **Check:** it prints "Bootloader on COMx" and then "Uploaded."
4. If it says the board did not enter its bootloader, nothing was changed. Try twice more, then send me the output.
5. Run the same command **without** `-Replug`. **Check:** it uploads. This proves future uploads work.

Then:
```powershell
powershell -ExecutionPolicy Bypass -File .\mobius\apply_settings.ps1
powershell -ExecutionPolicy Bypass -File .\bridge\install_bridge.ps1
```

## On the box (open FL, set the port numbers first)
| # | Do | Expect |
|---|---|---|
| 1 | Hold Push on track 1, press Down | All rings show the next parameter's colour. If the menu looks dead, check port numbers and Script output |
| 2 | Change Length, restart FL, look again | The value is still there. If not, send the "could not save state" line |
| 3 | Clear all. Record track 1, then track 2 | Track 1 is leader **and** master. FL follows |
| 4 | Track 7 empty, then record and play it | LEDs 1+4 dim red, then blue, then progress |
| 5 | Bus: Play/Stop all. Mute track 1, press Left, then Right | Left mutes the rest. Right unmutes all muted normal tracks |
| 6 | Bus Level, knob full | Insert 15 at 0 dB |
| 7 | Bus config: change a value, push out, turn the knob, hold Right | Back to the value you left with |
| 8 | Same on an effect parameter, then hold Left | Previous value, then default |
| 9 | Change some values, push both big sticks 5 s | Rings flash white, values at default, loops kept |
| 10 | Mute everything, wait 60 s. Then clear all and wait | No dimming, then dimming |
| 11 | SuperConfig: change Brightness and Ring ease, leave, replug | Values are kept |
| 12 | Effects: Patcher.Config.md steps 5 and 6 | Names are listed, presets save and load |
| 13 | Clear all. Bus: Tempo to 100. Record track 1, then track 2 | FL shows 100. Recording starts on a beat and the loops stay in time |
| 14 | Clear all. Tempo to 60, then 170 | Mobius shows the same number. If it stops at 80 or 160, tell me |
| 15 | Clear all. Tap 4 times | Tempo matches your taps |
| 16 | Tempo source back to First loop, record | The loop sets the tempo again |

Tests 13-15 are the least certain, because I haven't verified how Mobius treats a script that sets the transport.

# What to do next
1. Send me the results, the RAM line and Script output.
2. Fix whatever fails, tempo and Patcher names first.
3. Move mode and bus compressor.
4. The Mobius freeze, before opening the box.
