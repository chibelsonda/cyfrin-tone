# Using Cyfrin Tone

## Connect and play

Open the standalone app and choose **Options → Audio/MIDI Settings**. Select your audio interface, guitar input channel and outputs. Start at 48 kHz and 128 samples. Use an instrument-level input. The standalone wrapper initially guards against microphone feedback with input muting. Enable software monitoring in its audio settings when your guitar and monitoring setup are ready.

Choose **Vesper Lead**, **Vesper Clean** or **Ember Crunch** from the preset library or the toolbar. Use the library search to filter by name or category. Watch the meters in the footer and adjust input and output gain there. If you hear dry and processed guitar together, disable hardware direct monitoring on that interface channel. In a DAW, use its audio device and monitoring settings.

Click the fullscreen icon at the far right of the studio toolbar or press **F11** in the standalone app. On Linux, you can also click the square button between minimize and close. To restore the previous window size and position, click the fullscreen icon again or press **F11** or **Esc**.

## Shape the tone

Select a device in **Gear** or in the signal chain to show its hardware controls. The **Amps** and **Pedals** tabs filter Gear. **Ember** changes the amount, color and level of distortion. Click its metal footswitch or **Enabled** to bypass it. **Vesper 50** provides gain, bass, mid, treble, presence, sag and master. The **Cabinet** panel beneath the device displays the active impulse response and offers low cut, high cut and cabinet bypass.

Drag or scroll a knob. Double-click a knob to reset it. Choose **Parameters** for labeled controls with keyboard adjustment and numeric entry. **Bypass** routes around the whole rig while retaining the same processing latency. **Protection** applies a soft ceiling at the processed output.

Use **Export preset** and **Import preset** at the top of the preset library to save or open a `.cyfrin` preset. A DAW also saves the rig in its session.

## Edit the signal chain

Click **Add effect** to append a module. Right-click a tile, or focus it and press **Shift+F10**, to insert before or after it, replace it, remove it, move it one step or toggle bypass. Drag a tile onto another tile to move it to that position.

Choose **Duplicate** on a pedal, amp or cabinet to place a second instance immediately after the original. The copy starts with the original's settings, bypass state and any imported asset. It has its own controls and DAW automation parameters. Scroll horizontally to see longer chains.

Selecting a module opens its hardware controls. Other new insertions and replacements start enabled. Removed modules retain their settings, and bypassed modules stay in the chain. **Undo** and **Redo** cover the most recent 32 routing edits. Presets and DAW sessions save module membership, order and settings. Older sessions retain their original automation mappings.

### Run two branches in parallel

Select an effect and click **Split**. The selected effect starts in branch A and branch B carries dry signal from the split. Drag a tile into the other branch, including onto its **Dry** tile, or use the tile's **Move to** menu. Effects before the split and after the join process the common signal.

Use **Blend** to mix the branches. **0% B** plays branch A, **50% B** blends them equally, and **100% B** plays branch B. The plug-in exposes this control to DAW automation as **Parallel branch B**. Click **Join** to turn both branches into a single chain in A-then-B order. Routing edits support **Undo** and **Redo**. Presets and DAW sessions save the branches and blend.

### Put a complete rig on each branch

Split at **Vesper 50**, then use **Duplicate** on the amp and cabinet tiles. Use **Move to** on each tile to put an amp followed by a cabinet in each branch. Select a tile in the chain or **Gear** to edit that instance. The cabinet panel displays the selected cabinet's name and filters.

Open **IR** on a cabinet to load a WAV impulse response or switch back to the factory IR. Open **Capture** on an amp to load a supported mono LSTM `.nam` capture at the current audio sample rate or switch back to the circuit model. When a capture is active, use **Capture input** and **Capture output** to adjust its levels. Full rig presets and DAW projects remember each slot's asset path. Keep the source files available when reopening a project.

## Reuse an effect's settings

Right-click an effect tile or focus it and press **Shift+F10**, then open **Settings**. Use **Copy settings** and **Paste settings** to transfer controls between effects of the same type, including across rigs. Use **Save effect preset** and **Load effect preset** to keep those settings in a `.cyfrinfx` file.

The target effect keeps its place in the chain, its bypass state and any loaded amp capture or cabinet IR. Full rig presets use the separate `.cyfrin` format.
