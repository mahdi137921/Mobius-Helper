# Effects with Patcher

Patcher menu names are from Image-Line's Patcher manual. Which FL parameters you
pick is your choice. Whether the script can read surface control names is **not
verified**: step 5 checks it. Do one insert fully before copying.

## How the script recognises an effect
By the control names on the Patcher **Surface** tab (capitals matter):
- A control named `Feedback` means **Delay**.
- A control named `Decay` means **Reverb**.

| Effect | Controls to make |
|---|---|
| Delay | Preset, Type, Time, Feedback, Level, Dry, Wet, Save |
| Reverb | Preset, Type, Size, Time, Decay, Level, Dry, Wet, Save |

All are **Knob** controls except `Save`, a **CheckBox**. A missing control is
simply skipped (for example `Type`).

## 1. Make the Delay Patcher (insert 18 = Mic FX 1)
1. Press **F9** for the mixer. Click insert 18.
2. In the effect panel of that insert, click the first empty slot and choose
   **Patcher**.
3. On Patcher's **Map** tab, right-click empty space > **Add plugin** (or press
   **F8**) and add **Fruity Delay 3**.
4. Drag from the yellow dot of **From FL Studio** to the delay's input, and from
   the delay's output to **To FL Studio**. If a cable still goes straight from
   From FL Studio to To FL Studio, left-click its input end, drag it into empty
   space and release.

## 2. Make the controls
1. Open the **Surface** tab.
2. Click **+** and pick **Knob**, seven times. Then **+** > **CheckBox** once.
3. Click the **Edit** icon. Right-click each control and rename it to a name in
   the table above. Click Edit again to finish.
4. Optional, looks only: in the Preset knob's properties set maximum 7.

## 3. Link the controls
For Time, Feedback, Level, Dry, Wet and Type:
1. Open the **Map** tab.
2. On the right side of the Surface icon, find the red dot with that control's
   name (hover to read names in the Hint Bar).
3. Drag it onto the **middle** of the delay's icon and release.
4. In the list that opens, pick the delay parameter that does that job. If the
   list lacks it: open the delay, right-click its knob > **Activate**, try again.

Do **not** link `Preset` or `Save`. The script uses them itself.

## 4. Save and copy
1. In Patcher's wrapper menu (the arrow at the top left of the window) choose
   **Save preset as**, name it `FX Delay`.
2. Make the Reverb one the same way (for example **Fruity Reeverb 2**), in the
   second slot of the same insert. Save it as `FX Reverb`.
3. Put `FX Delay` in slot 1 and `FX Reverb` in slot 2 of inserts 12, 13, 14, 19
   and 20. Tip from the manual: drag the **Save preset as** menu item onto
   another effect slot to duplicate the Patcher.

## 5. Check
1. View > **Script output**.
2. On the box, push the mic stick (enter config).
3. You should see one line per Patcher, like
   `insert 18 slot 1 Patcher Delay {'Preset': ..., 'Time': ...}`.
4. If it says `None` or `{}`, the names are not visible to the script. Send me
   that output.

## 6. Make presets (in FL)
1. Set the **Preset** knob to the number you want (8 positions).
2. Dial the sound with the other controls.
3. Tick **Save**. It unticks itself and the box flashes green.

Picking a preset that was never saved changes nothing. Presets are shared by all
Delays (or all Reverbs) and are kept in `looper_state.json` next to the script.

## 7. Type steps
At the top of `fl/device_LooperController.py`, `STEPS = {"Preset": 8, "Type": 3}`.
Change 3 to the number of types your Type knob has, then run
`bridge\install_bridge.ps1` and restart FL.