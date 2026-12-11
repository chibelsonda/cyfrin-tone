# Using Cyfrin Tone

## Connect and play

Open the standalone app and choose **Options → Audio/MIDI Settings**. Select your audio interface, guitar input channel and outputs. Start at 48 kHz and 128 samples. Use an instrument-level input. The standalone wrapper initially guards against microphone feedback with input muting. Enable software monitoring in its audio settings when your guitar and monitoring setup are ready.

Choose **Vesper Lead**, **Vesper Clean** or **Ember Crunch** from the preset library or the toolbar. Use the library search to filter by name or category. Watch the meters in the footer and adjust input and output gain there. If you hear dry and processed guitar together, disable hardware direct monitoring on that interface channel. In a DAW, use its audio device and monitoring settings.

Click the fullscreen icon at the far right of the studio toolbar or press **F11** in the standalone app. On Linux, you can also click the square button between minimize and close. To restore the previous window size and position, click the fullscreen icon again or press **F11** or **Esc**.

## Shape the tone

Browse **Gear** by category. Choose **Pedals** and open **All pedal types** to filter by Dynamics, Distortion, EQ, Delay, Reverb, or Modulation. Select a card marked **+ Add to chain** to append that device and open its hardware controls. Select an installed card or a signal-chain tile to open its controls. **Ember** changes the amount, color and level of distortion. Click its metal footswitch or **Enabled** to bypass it. **Vesper 50** provides gain, bass, mid, treble, presence, sag and master. The **Cabinet** panel beneath the device displays the active impulse response and offers low cut, high cut and cabinet bypass.

Drag or scroll a knob. Double-click a knob to reset it. Choose **Parameters** for labeled controls with keyboard adjustment and numeric entry. **Bypass** routes around the whole rig while retaining the same processing latency. **Protection** applies a soft ceiling at the processed output.

Use **Export preset** and **Import preset** at the top of the preset library to save or open a `.cyfrin` preset. A DAW also saves the rig in its session.

## Edit the signal chain

Click **Add effect** and choose a category to append a module. Right-click a tile, or focus it and press **Shift+F10**, to insert before or after it, replace it, remove it, move it one step or toggle bypass. The insert and replace menus use the same categories. Drag a tile onto another tile to move it to that position.

Choose **Duplicate** on a pedal, amp or cabinet to place a second instance immediately after the original. The copy starts with the original's settings, bypass state and any imported asset. It has its own controls and DAW automation parameters. Scroll horizontally to see longer chains.

Selecting a module opens its hardware controls. Other new insertions and replacements start enabled. Removed modules retain their settings, and bypassed modules stay in the chain. **Undo** and **Redo** cover the most recent 32 routing edits. Presets and DAW sessions save module membership, order and settings. Older sessions retain their original automation mappings.

### Use Tidelight stereo chorus

Choose **Tidelight** in **Gear → Pedals** or in **Add effect**. **Rate** sets the modulation speed in hertz, **Depth** sets how far the delays sweep, **Width** spreads the left and right modulation phases, and **Mix** blends the chorus with the dry signal. At 0% Width, the channels modulate together. At 100% Mix, you hear only the modulated signal. Click the pedal's footswitch to bypass it.

### Use Slipstream stereo flanger

Choose **Slipstream** in **Gear → Pedals**. **Rate** sets the sweep speed, **Depth** sets its range, and **Width** spreads the left and right modulation phases. **Feedback** sets how much of the delayed signal returns through the effect. Negative values invert the return. Set **Mix** near 50% to hear the strongest sweep from the interaction of the dry and delayed signals.

### Use Sundrift four-stage phaser

Scroll to **Sundrift** in **Gear → Pedals** and select it. Use **Rate** and **Depth** to set the sweep speed and range, **Feedback** to change how pronounced the sweep sounds, and **Width** to spread it across the stereo field. The two moving notches are strongest near 50% **Mix**. At 100% Mix with Feedback at zero, the effect shifts phase while preserving level.

### Use Lumenfall stereo tremolo

Scroll to **Lumenfall** in **Gear → Pedals**. **Rate** sets the speed of the volume pulsing, and **Depth** sets how far the volume dips. **Shape** moves from a sine wave at 0% through a triangle at 50% to a softened square wave at 100%. **Width** moves from pulsing both channels together at 0% to alternating between them at 100%.

### Use Splitbeam harmonic tremolo

Scroll to **Splitbeam** in **Gear → Pedals**. It brings the bass and treble bands forward in turn. **Crossover** sets where the two bands meet, and **Rate** and **Depth** set the speed and strength of the pulse. **Width** lets the left and right channels alternate which band is louder. At 0% Depth the effect passes the original signal at unity gain.

### Use Parallax stereo vibrato

Scroll to **Parallax** in **Gear → Pedals**. **Rate** sets how fast the pitch rises and falls. **Depth** sets the delay sweep, and **Width** lets the left and right pitch sweeps move together at 0% or in opposite directions at 100%. At 0% Depth the pedal applies a fixed 4 ms delay. Click the footswitch to bypass it.

### Use Turntide rotary speaker

Choose **Turntide** under **Gear → Pedals → Modulation**. **Rate** sets the horn speed, and the bass drum rotates at a lower speed. Both take time to accelerate when Rate increases. **Depth** controls pitch and volume movement, **Width** sets the stereo spread, and **Mix** blends the rotary output with the original signal.

### Use Aureole optical vibe

Choose **Aureole** under **Gear → Pedals → Modulation**. **Rate** sets the speed of the pulse, **Depth** sets how far the phase sweep moves, and **Width** spreads the pulse across the left and right channels. Turn **Mode** toward **Chorus** for a pulsing blend of dry and phase-shifted guitar, or toward **Vibrato** to hear the moving phase signal on its own.

### Use Meridian stereo auto-pan

Choose **Meridian** under **Gear → Pedals → Modulation**. **Rate** sets how often the signal sweeps between sides, and **Depth** sets how far it moves. **Shape** moves from a sine wave at 0% through a triangle at 50% to a softened square at 100%. At full Depth, a centered guitar signal sweeps all the way across the stereo field. At zero Depth, both channels pass through at unity gain.

### Use Driftwood bucket-brigade delay

Choose **Driftwood** under **Gear → Pedals → Delay**. Use **Time** for 35–720 ms manual delay. Longer delays have darker repeats. **Feedback** sets how many repeats you hear, **Mod** adds stereo pitch movement, and **Mix** balances the repeats with the original signal.

Turn on **Sync** to set the delay to quarter notes, eighth notes, dotted eighths, or eighth-note triplets. In the standalone app, click **Tap** on consecutive quarter notes to set the tempo. In a DAW, Sync follows the host tempo. The same timing controls are available on Afterimage.

### Use Windlass tape echo

Choose **Windlass** under **Gear → Pedals → Delay**. Set **Time** from 50 to 900 ms or turn on **Sync** to use a beat division. **Wow** controls the slow pitch drift and **Flutter** controls the faster movement. Raise **Drive** to compress louder repeats, set **Feedback** for repeat length, and use **Mix** to blend the effect with the guitar.

### Use Crosswind ping-pong delay

Choose **Crosswind** under **Gear → Pedals → Delay**. Set **Start** to Left or Right to place the first repeat. Each later repeat moves to the opposite side. **Time** sets the interval from 35 to 1000 ms, and **Sync** locks it to the selected beat division. The pedal sums the stereo input for the echoes and preserves both dry channels. **Feedback** sets the number of repeats, and **Mix** sets their level relative to the dry signal.

### Run two branches in parallel

Select an effect and click **Split**. The selected effect starts in branch A and branch B carries dry signal from the split. Drag a tile into the other branch, including onto its **Dry** tile, or use the tile's **Move to** menu. Effects before the split and after the join process the common signal.

Use **Blend** to mix the branches. **0% B** plays branch A, **50% B** blends them equally, and **100% B** plays branch B. The plug-in exposes this control to DAW automation as **Parallel branch B**. Click **Join** to turn both branches into a single chain in A-then-B order. Routing edits support **Undo** and **Redo**. Presets and DAW sessions save the branches and blend.

### Put a complete rig on each branch

Split at **Vesper 50**, then use **Duplicate** on the amp and cabinet tiles. Use **Move to** on each tile to put an amp followed by a cabinet in each branch. Select a tile in the chain or **Gear** to edit that instance. The cabinet panel displays the selected cabinet's name and filters.

Open **IR** on a cabinet to load a WAV impulse response or switch back to the factory IR. Open **Capture** on an amp to load a supported mono LSTM `.nam` capture at the current audio sample rate or switch back to the circuit model. When a capture is active, use **Capture input** and **Capture output** to adjust its levels. Full rig presets and DAW projects remember each slot's asset path. Keep the source files available when reopening a project.

## Reuse an effect's settings

Right-click an effect tile or focus it and press **Shift+F10**, then open **Settings**. Use **Copy settings** and **Paste settings** to transfer controls between effects of the same type, including across rigs. Use **Save effect preset** and **Load effect preset** to keep those settings in a `.cyfrinfx` file.

The target effect keeps its place in the chain, its bypass state and any loaded amp capture or cabinet IR. Full rig presets use the separate `.cyfrin` format.
