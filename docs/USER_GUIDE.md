# Using Cyfrin Tone

## Connect and play

Open the standalone app and choose **Options → Audio/MIDI Settings**. Select your audio interface, guitar input channel and outputs. Start at 48 kHz and 128 samples. Use an instrument-level input. The standalone wrapper initially guards against microphone feedback with input muting. Enable software monitoring in its audio settings when your guitar and monitoring setup are ready.

On Linux with a UMC204HD, choose **ALSA**, then select **UMC204HD 192k, USB Audio; Front output / input** for both Input and Output. Under **Active input channels**, select **channel 1** or **channel 2** to match the guitar jack you use. Select output channels **1** and **2** for the main output pair. Clear **Mute audio input** when you are ready to monitor through the rig. Duplex playback was verified at 44.1 kHz and a 512-sample buffer.

Choose a factory preset from the preset library or the toolbar. Use the library search to filter by name or category. Watch the meters in the footer and adjust input and output gain there. If you hear dry and processed guitar together, disable hardware direct monitoring on that interface channel. In a DAW, use its audio device and monitoring settings.

Click the fullscreen icon at the far right of the studio toolbar or press **F11** in the standalone app. On Linux, you can also click the square button between minimize and close. To restore the previous window size and position, click the fullscreen icon again or press **F11** or **Esc**.

From **Recorder**, **Practice**, **Looper**, or **Live**, click **Back to Studio** at the upper left to return to the rig editor. Any recording, loop, or backing track already running continues while you edit the rig.

## Find gear

Type in **Search gear** in the right-hand Gear panel. Search by name, category, or description. For example, try **Stonewall**, **spring reverb**, or **4x12**. **All** searches pedals, factory amplifiers, and factory cabinets together. Choose **Amps**, **Pedals**, or **Cabs** to narrow the same query. The pedal type menu can further narrow the **Pedals** results.

Select a result to use it in your rig. Click **Clear** to browse the current tab again.

## Record a guitar take

Open **Recorder** in the standalone toolbar. Choose **Choose folder** to set the recording destination, or use the default **Cyfrin Tone/Recordings** folder under Music. The app falls back to Documents when the Music folder is unavailable.

Click **Record**, then **Pause** and **Resume** as needed. Click **Stop** to finish the take. Each take gets its own folder with two 24-bit WAV files at the device sample rate. **Dry DI.wav** captures the selected guitar input before the rig. **Processed.wav** captures the rig output. Both files share a start time and length. The processed audio includes the rig's DSP latency. The recorder leaves out paused intervals and stops after 30 minutes of captured audio.

**Count-in** defaults to **Off**. Choose **1 bar** or **2 bars** to hear four or eight beats before the take starts. The count uses the tempo and click level from **Practice**, including when the metronome is off. While counting, **Stop** cancels the take and preserves the previous recording. The lead-in stays out of both WAVs. With **Play backing with Record** checked, the backing track starts with the take on the next downbeat.

To record over music, click **Import track** in the **Backing track** panel and choose a mono or stereo MP3, WAV, AIFF, FLAC, or Ogg Vorbis file. Click the waveform to cue playback and use the backing level to balance it with your guitar. With **Play backing with Record** checked, **Record** plays from the cue and the take controls pause, resume, and stop both together. The backing playhead stays where the take stops. Uncheck the option to control backing playback separately.

Enable **Save practice mix** before recording to save **Practice Mix.wav** alongside the guitar stems. The stereo 24-bit file captures the processed guitar and any backing you hear at the Practice monitor levels. It shares the guitar stems’ start, length, and sample rate. Count-in clicks, metronome clicks, and paused intervals stay out of the mix. A mono monitor is saved identically in both channels.

**Waveform color** changes the take and backing waveforms for the current app session. The backing track and A/B markers are shared with Practice.

Open **Saved takes** to select a recording. The list shows complete takes in the chosen folder, newest first, with their durations. Recorder selects a new take after saving it. To reopen a recording after restarting Cyfrin Tone, choose the parent folder that contains your take folders. Use **Refresh** after moving take folders into or out of the chosen folder.

The **Dry DI** and **Processed** waveforms grow as you record. They hold their position during Pause and continue from the same point when you resume. After Stop, the saved take opens for playback. Select **Dry DI**, **Processed**, or **Practice mix** when available, then click **Play**. **Show take files** opens the selected take’s folder so you can drag the WAVs onto tracks in your DAW.

To export the selected take, click **Export…** and choose **Both stems**, **Dry DI**, or **Processed**. Choose **WAV** or **FLAC** at 16 or 24 bits, then pick a destination folder. Recorder creates a new subfolder for each export. The files keep the original sample rate, channel count, and frame alignment. Choose WAV if the FLAC encoder reports an unsupported sample rate. After export, use **Export… → Show last export** to open the new folder.

## Reamp a saved take

Set up the amp, cabinet, and effects in the rig, then open **Recorder** and select the take. Click **Reamp…** and choose a destination folder. Recorder snapshots the rig and tempo when you click **Reamp…**, then runs the saved Dry DI through that snapshot in the background. The render contains only the guitar through the rig.

Each render gets its own subfolder with a stereo 24-bit **Reamped.wav** at the take’s sample rate. It aligns to the Dry DI and includes four seconds after the end for delays and reverbs. Reamping supports takes recorded from 22.05 to 192 kHz. Use **Export… → Show last reamp** to open the render folder and bring the WAV into a DAW.

Choose **Reamped 1**, **Reamped 2**, or another version in the playback selector and click **Play**. The lower waveform shows the selected version, including its tail. Switch to **Dry DI** or **Processed** to compare it with the original stems. Recorder remembers links to new renders with each take, including renders saved in another folder.

Recorder finds older renders saved beside their take folder automatically. For older or moved renders elsewhere, choose **Locate reamp…** in the playback selector and select the reamped WAV for the current take. Keep the **Reamp links** folder with the take when copying the recording library. Use **Refresh** after moving or removing a linked file.

## Practice with a backing track

Open **Practice** in the standalone toolbar. Select **Import track** and choose a mono or stereo MP3, WAV, AIFF, FLAC, or Ogg Vorbis file. Click **Play** or **Pause** to control playback. **Stop** returns to the start. Click the waveform or drag the playhead to jump to a section.

Drag across the waveform to select and enable a loop. You can also seek to the start of the section and click **Set A**, then seek to the end and click **Set B**. A loop needs at least 50 ms. **Loop** toggles repeat and keeps the marks. **Clear** removes them. While looping, **Stop** returns to A and seeking stays within the marked section.

Use **Speed** in Practice or in Recorder's **Backing track** panel to choose 50%–150% playback. Use **Transpose** to shift the key by up to 12 semitones in either direction at the selected speed. Turn on **Keep pitch** to make that shift relative to the original key at any speed. With **Keep pitch** off, Transpose adds to the pitch change from Speed. The waveform, playhead, and A/B markers use the original file times. Choose the speed and pitch settings before starting a linked take.

Use **Backing track** and **Guitar** to balance what you hear. The guitar slider applies while the backing track plays. You can close the Practice panel and keep playing while you adjust your rig. If you record from the Recorder panel, the saved WAV pair contains the guitar. Backing track playback remains in the monitor mix.

## Save and reopen a Practice session

In **Practice**, click **Save session** after importing a backing track. The `.cyfrinpractice` file saves the backing track location, playhead, A/B markers and loop state, speed, **Keep pitch**, transposition, and the backing and guitar monitor levels. To reopen it, click **Open session**. Playback stays paused at the saved position until you press **Play**. Recorder’s backing panel uses the restored settings too.

Keep the backing audio with the session. If they are inside the same project folder, move that folder together to preserve the relative path to the audio.

If the backing audio has moved, open the session and click **Locate backing track**. Choose the audio at its new location. Practice restores the session’s saved settings and pauses at the saved cue. Click **Save session** to store the new link. If the selected file is unreadable or too short for the saved cue or loop, choose another file.

## Practice with the metronome

Click **Metronome** at the top of **Practice** to start a four-beat count with the first beat accented. Enter a tempo from 30 to 320 BPM, or click **Tap** on consecutive quarter notes. The metronome and tempo-synced delays share the standalone BPM. Use **Click level** to set the click volume or mute it at −60 dB while keeping the beat indicators visible.

The metronome runs with or without a backing track and continues when you switch to the rig or Recorder. The click stays in the monitor mix. Auditioning a saved take pauses the click.

## Use the performance looper

Open **Looper** in the standalone toolbar. Click **Record**, play through your rig, then click **Play** to finish the capture and repeat it. **Stop** keeps the loop for replay, including when you stop during recording. Click **Clear** to discard it and start another. Capture is limited to 30 seconds and starts playing automatically when it reaches its limit.

For a whole-bar loop, set the BPM in **Practice** and enable **Bar quantize** before pressing **Record**. Recording begins immediately and counts four beats per bar from that point. Press **Play** while recording to queue playback at the next bar end. **Stop** ends capture immediately. With quantization enabled, the recording limit is the last full bar within 30 seconds.

Enable **Tempo sync** to have a whole-bar loop follow changes to the **Practice** BPM without resetting its playhead. Pitch follows playback speed. Overdub at the captured tempo or turn off **Tempo sync** to layer guitar at the recorded speed. A tempo change during an overdub takes effect when the pass ends.

While the loop plays, click **Overdub** and play another part. Recording continues across loop repeats until you click **Overdub** again or press **Stop**. **Undo** removes that whole pass, and **Redo** restores it. Both work while stopped or playing and preserve the playhead. Undo during an active overdub also ends that pass. Starting another overdub replaces the previous pass in the undo history.

Use **Loop level** to balance the loop against your live guitar. At −60 dB the loop is muted and its playhead keeps moving. Double-click the slider to return to 0 dB. The level applies to playback and **Save practice mix**. The loop and overdubs retain their recorded levels.

Click **Export WAV** during playback or after stopping, then choose a filename. The stereo 24-bit WAV contains one loop cycle with its current overdubs, the recorded level and speed, and short seam fades. Finish an active overdub before exporting it.

The loop preserves the rig tone you recorded and plays alongside your live guitar. You can close the Looper panel and adjust the rig while it plays. The Dry DI and Processed stems capture the live guitar. Auditioning a saved take stops the loop and keeps it available for replay.

Loops are held in memory. Reconnecting the device at the same sample rate keeps the loop. Changing the sample rate or closing the app clears it.

### Control the Looper with a MIDI footswitch

Enable your controller under **Options → Audio/MIDI Settings → Active MIDI inputs**. In **Looper**, open **MIDI footswitch** and choose **Enable MIDI footswitches**. This setting lasts for the current app session, and the controls work with the Looper panel closed.

To use the default assignments, send a MIDI Control Change value of 127 on press and 0 on release, on any MIDI channel. The app responds to values 64–127.

| MIDI CC | Looper action |
| --- | --- |
| 80 | Record when empty, start playback from a recording or stopped loop, or start and finish an overdub during playback. Bar quantization and Tempo sync use the same rules as the on-screen buttons. |
| 81 | Stop and keep the loop. |
| 82 | Undo the last overdub. |
| 83 | Redo the last undone overdub. |

To assign your own switch, open **MIDI footswitch**, choose **Learn** for the action, then press the switch. The app learns a CC press or a Note On and remembers its MIDI channel. The learning press only assigns the switch. Press it again to run the action. Assigning a switch already in use moves it to the selected action. CC 102 stays assigned to rig bypass.

Use **Cancel MIDI Learn** to keep the current assignment or **Reset default assignments** to restore CC 80–83. The Linux standalone app saves assignments when you close it. Enable the footswitches again after relaunch.

### Learn MIDI switches for the rig

In the standalone app, enable your controller under **Audio/MIDI Settings → Active MIDI inputs**. Right-click **Bypass** in the toolbar or an installed effect in the signal chain. Choose **Learn MIDI switch**, then press a controller switch while the toolbar shows **Listening for MIDI**. You can also open these menus with **Shift+F10** on the focused control.

The next press toggles the selected switch. The app learns the CC or note and its MIDI channel. Assignments follow individual rack slots, so two copies of the same effect can use separate switches. Assigning a switch already in use moves it to the new target. CC 102 stays assigned to rig bypass.

Use **Remove MIDI assignment** in the same menu to unbind the switch. Linux saves these assignments when you quit, alongside the Looper assignments.

### Sweep Cinder Wah with a MIDI expression pedal

Enable the controller under **Audio/MIDI Settings → Active MIDI inputs** and set the pedal to send a 7-bit MIDI CC, such as CC 11. Right-click the **Cinder** tile in the signal chain, or focus it and press **Shift+F10**. Choose **MIDI expression → Learn MIDI expression**, then move the pedal while the toolbar shows **Listening for MIDI**.

The first CC value assigns its number and channel. Further movements sweep **Position** from 0% at heel-down to 100% at toe-down. Turn on Cinder to hear the sweep. You can still operate its bypass separately or use the on-screen control.

Two Cinder slots can use separate MIDI assignments. Reusing a CC on the same channel moves that assignment from its previous switch or expression target. Use **Remove expression assignment** to unbind the pedal. The standalone app saves the assignment when you quit.

### Select factory presets with MIDI

In the standalone app, enable your controller under **Audio/MIDI Settings → Active MIDI inputs**. Send a **Program Change** on any MIDI channel. Programs 0–23 recall the factory presets in catalog order, starting with **0** for Vesper Lead, **1** for Vesper Clean, and **2** for Ember Crunch. Hover over a preset in the library to see its number. Search results keep their original program numbers.

If your controller displays programs starting at 1, select 1 for Vesper Lead and 2 for Vesper Clean. Cyfrin Tone listens for Program Change in a single bank.

### Assign saved presets to MIDI programs

In the **Presets** panel, open **MIDI presets → Assign preset file**. Choose a program from 24–127, then select a saved `.cyfrin` file. For example, assign [Sweet Child Lead](../assets/presets/Sweet%20Child%20Lead.cyfrin) to program 24 and send 24 from the controller, or 25 if the controller starts its numbering at 1. Assigning a file leaves the current rig active. Send the program or choose **Recall assigned preset** to load it.

Choose the same program to replace its assignment, or use **Clear assignment** to remove it. The standalone app saves the file paths on exit and reads the current version of each file at recall. If an assigned file moves or becomes unreadable, the current rig keeps playing and the menu shows the failed program. Assign its new path to restore recall.

### Play from the Live workspace

Click **Live** in the standalone toolbar. Select a factory preset or a saved preset with a MIDI assignment from the large list. **Previous** and **Next** step through that same list. Program Change updates the active preset and shows its installed effects in chain order.

Click an effect footswitch to toggle it. Its indicator and status show whether it is on, off, or automatically bypassed. Right-click a footswitch or press **Shift+F10** on it to learn a MIDI switch or assign expression to Cinder or Headland. **Rig bypass** sends the dry signal through the monitor. **Mute output** silences the monitor while loops, playback and recording keep running. The toolbar shows **Muted** until you reopen Live and unmute.

Use **Tap tempo** to update the rig BPM. Open **Tuner** to tune from the dry input, including while the monitor is muted.

## Tune your guitar

In standalone **Practice** or **Live**, click **Tuner** and play one string at a time. The display shows the nearest chromatic note, its frequency, and how many cents flat or sharp it is. The center turns green within three cents of the note. The reference is A4 at 440 Hz.

The tuner reads the first active input before the rig. You can keep hearing your rig and any backing track while you tune, or mute the monitor from Live. The panel stops analyzing when you close it or leave the workspace.

## Shape the tone

Browse **Gear** by category. Choose **Pedals** and open **All pedal types** to filter by Dynamics, Distortion, EQ, Delay, Reverb, or Modulation. Select a card marked **+ Add to chain** to append that device and open its hardware controls. Select an installed card or a signal-chain tile to open its controls. **Ember** changes the amount, color and level of distortion. Click its metal footswitch or **Enabled** to bypass it. The circuit amps provide Gain, Bass, Mid, Treble, Presence, Sag, and Master controls. The **Cabinet** panel beneath the device displays the active impulse response and offers low cut, high cut and cabinet bypass.

Drag or scroll a knob. Double-click a knob to reset it. Choose **Parameters** for labeled controls with keyboard adjustment and numeric entry. **Bypass** routes around the whole rig while retaining the same processing latency. **Protection** applies a soft ceiling at the processed output.

Use **Export preset** and **Import preset** at the top of the preset library to save or open a `.cyfrin` preset. A DAW also saves the rig in its session.

### Sweet Child Lead

Open [Sweet Child Lead](../assets/presets/Sweet%20Child%20Lead.cyfrin) with **Import preset**. Redcrest British Distortion drives the cascaded Loxley 90 into a Foundry 4×12 with an angled Coil D1 mic. Silverline plate reverb runs at 24% mix with a 1.92-second decay and 26 ms of pre-delay. Cinder Wah starts bypassed.

Use the neck humbucker for the opening solo phrases. For the faster section, switch to the bridge humbucker, turn on **Cinder**, and sweep **Position** with its on-screen control or an [assigned expression pedal](#sweep-cinder-wah-with-a-midi-expression-pedal). [Slash’s Guitar World interview](https://www.guitarworld.com/features/slash-izzy-stradlin-guns-n-roses-appetite-destruction)

### Control volume with Headland

Find **Headland** under **Gear → Pedals → Dynamics**. Drag its treadle up or down to set **Position**. It starts at 100%, which passes the stereo signal at unity gain. 0% mutes the signal smoothly.

Place Headland before distortion or the amp to change how hard you drive it. Place it before a delay or reverb to fade the guitar while existing repeats and tails ring out. Move it after those effects to fade them along with the guitar.

In the standalone app, right-click **Headland** in the signal chain and choose **MIDI expression → Learn MIDI expression**. Move your expression pedal to assign its CC and channel. Each Headland slot can have its own assignment. Linux saves the assignments when you quit.

### Breakline downward expander

Find **Breakline** under **Gear → Pedals → Dynamics**. It reduces the level of quiet signals below **Threshold**. Start with **Threshold** −48 dB, **Ratio** 2:1, and **Range** 15 dB. Raise Threshold to act on louder signals or lower Range to preserve more of quiet note tails. **Attack** sets how quickly an incoming note restores full level. **Release** sets how gradually attenuation returns as the note decays. The gain-reduction meter shows how much level the pedal is cutting.

### Stonewall peak limiter

Find **Stonewall** under **Gear → Pedals → Dynamics**. **Drive** raises the level going into the limiter. **Ceiling** sets the maximum sample peak at the pedal's output. **Release** sets how quickly the pedal restores gain after a peak. Start with 0 dB Drive, −3 dBFS Ceiling, and 80 ms Release. The gain-reduction meter shows how much attenuation the limiter is applying to both channels.

Place Stonewall late in the chain to catch peaks produced by earlier effects. Its ceiling applies at that point in the chain. Later effects and the output gain can increase the level again.

### Phosphor optical compressor

Find Phosphor under **Gear → Pedals → Dynamics**. Start with **Threshold** −22 dB, **Attack** 10 ms, **Mix** 85%, and **Makeup** +3.5 dB. Lower Threshold for more compression. A slower Attack lets more of the initial pick through, and lowering Mix blends more of the dry signal back in. The **GR** meter shows how much the compressed path is attenuated before Mix and Makeup.

### Latch FET compressor

Find Latch under **Gear → Pedals → Dynamics**. Start with **Threshold** −20 dB, **Ratio** 4:1, **Attack** 0.35 ms, **Release** 95 ms, **Mix** 80%, and **Makeup** +3 dB. Shorten Attack to tame pick spikes or lengthen it to let more of the attack through. Release sets how soon the gain recovers between notes. Use the **GR** meter to set the amount of compression and Makeup to match bypassed volume.

### Longleaf guitar sustainer

Find Longleaf under **Gear → Pedals → Dynamics**. Start with **Sustain** 55%, **Bloom** 95 ms, **Floor** −66 dB, and **Level** 0 dB. Turn up Sustain to lift the tail of a note. Shorten Bloom to bring that lift in sooner. Raise Floor if quiet pickup noise is being boosted, or lower Floor to follow notes as they fade more quietly. The **Boost** meter shows the lift before Level.

### Lucent transparent overdrive

Find Lucent under **Gear → Pedals → Distortion**. For a light breakup, place it before a clean amp and start at **Drive** 9 dB, **Treble** 0 dB, **Blend** 80%, and **Level** 0 dB. Raise Drive to make notes break up at a lower picking level. Lower Blend to let more of the clean attack through. Adjust Treble for the guitar and Level to match the bypassed volume.

### Briar blues overdrive

Find Briar under **Gear → Pedals → Distortion** and move it before a clean amp, such as Juniper 35. Start with **Drive** 38%, **Body** 56%, **Tone** 46%, and **Level** −4 dB. Raise Body for fuller low strings that break up sooner. Raise Tone for more edge after clipping. Pick lightly for a cleaner sound and dig in for more saturation. Use Level to match the bypassed volume.

### Keystone mid-boost overdrive

Find Keystone under **Gear → Pedals → Distortion**. Place it before the amp and start with **Drive** 36%, **Focus** 800 Hz, **Mids** +8 dB, and **Level** −3 dB. Lower Focus for more low-mid body or raise it for a brighter attack. Mids sets how much of the selected band is added, and Drive sets how soon that band breaks up. At 0 dB Mids, Level acts as a full-band trim.

### Redcrest British distortion

Find Redcrest under **Gear → Pedals → Distortion**. Place it before a clean or lightly driven amp and start with **Drive** 55%, **Tight** 46%, **Tone** 49%, and **Level** −13 dB. Raise Tight to keep palm-muted notes more defined. Lower Tone to soften the edge after clipping. Use Level to match the bypassed volume.

### Rivet hard-clipping distortion

Find Rivet under **Gear → Pedals → Distortion**. Place it before the amp and start with **Drive** 47%, **Filter** 36%, **Asymmetry** 0%, and **Level** −12 dB. Raise Drive for more clipping and Filter for a darker sound. Raise **ASYM** to clip one half of the waveform earlier and bring out even harmonics. Use Level to match the bypassed volume.

### Gravemark modern high-gain distortion

Find Gravemark under **Gear → Pedals → Distortion**. Place it before a clean or lightly driven amp and start with **Drive** 62%, **Tight** 58%, **Contour** −4 dB, **Presence** +1 dB, and **Level** −14 dB. Raise Tight to keep low strings more defined during palm mutes. Raise Contour to bring back the mids around 820 Hz. Adjust Presence for the edge of the pick attack and Level to match the bypassed volume.

### Slagline metal distortion

Find Slagline under **Gear → Pedals → Distortion**. Start before a clean amp at **Drive** 60%, **Tight** 52%, **Mid Frequency** 760 Hz, **Scoop** 10 dB, **Edge** 55%, and **Level** −12 dB. Raise Tight to trim bass before distortion. Use **MID FREQ** to sweep the scoop and lower Scoop if chords lose definition. Raise Edge for more treble after clipping. Use Level to match the bypassed volume.

### Quill silicon fuzz

Find Quill under **Gear → Pedals → Distortion**. Start before a clean amp at **Fuzz** 57%, **Bias** 72%, **Tone** 46%, and **Level** −13 dB. Raise Bias to keep fading notes audible or lower it for a gated, sputtering decay. Raise Fuzz for denser clipping or Tone for more treble. Use Level to match the bypassed volume.

### Patina germanium-style fuzz

Find Patina under **Gear → Pedals → Distortion**. Start before a clean amp at **Fuzz** 58%, **Temperature** 24 °C, **Tone** 42%, and **Level** −12 dB. Roll back the guitar volume to clean up the fuzz. Raise **TEMP** for more asymmetric clipping and a stronger second harmonic. Use Tone to brighten the sound and Level to match bypassed volume.

### Halation octave fuzz

Find Halation under **Gear → Pedals → Distortion**. Start before the amp at **Fuzz** 57%, **Octave** 60%, **Tone** 49%, and **Level** −12 dB. At 0%, Octave gives you the base fuzz. As you turn it up, the upper octave becomes stronger and the original pitch recedes. Play single-note lines for a clear octave or chords for the rougher sum and difference tones. Adjust Tone for brightness and Level to match the bypassed volume.

### Filament tube saturation

Find Filament under **Gear → Pedals → Distortion**. Start before a clean amp at **Drive** 40%, **Bias** 52%, **Sag** 36%, **Tone** 50%, and **Level** −6 dB. Raise Drive for more breakup and lower Bias for stronger asymmetric clipping. Raise Sag for more compression on sustained notes. Adjust Tone for brightness and Level to match bypassed volume.

### Oxide tape saturation

Find Oxide under **Gear → Pedals → Distortion**. Start with **Drive** 40%, **Bump** +2.5 dB, **Wear** 25%, and **Level** −8 dB. Raise Drive to compress harder attacks. Bump adds weight around 95 Hz, while Wear rolls off high frequencies. Place Oxide before a clean amp for breakup or after the cabinet to round off the recorded tone.

### Daybreak clean-to-crunch drive

Find Daybreak under **Gear → Pedals → Distortion**. Start before a clean amp with **Drive** 36%, **Headroom** 38%, **Tone** 50%, and **Level** −7 dB. Increase Headroom to keep more of your attack clean at the same Drive setting, or lower it to get breakup from lighter picking. Turn Tone above center for more treble and use Level to match bypassed volume.

## Choose an amplifier

Open **Gear → Amps** to choose an amplifier. The catalog changes the selected amp slot and opens its controls. If the rig has no amp, choosing a model adds one. Select an amp tile first to change its model in a dual-amp rig. Each amp slot retains its own model and controls.

- **Vesper 50** is voiced for sustained lead tones. Raise **Depth** to add up to 9 dB of low-frequency weight. Its knobs sit in one row below the grille.
- **Harbor 40** is an American vintage clean model that breaks up gently. Lower **Headroom** for earlier power-stage breakup or raise it for more room on hard-picked notes. Its eight controls sit in two straight rows on the right.
- **Sterling 65** is an American black-panel clean model with a mid scoop. Turn **Bright** on for more string attack at low gain. The effect tapers off as Gain rises. Its controls sit in one row above the silver grille.
- **Fieldnote 25** is an American tweed model with a mid-forward voice and soft power-stage compression. Turn **Bias** away from the centre for more asymmetric breakup. Its controls run along the centre of the tweed cabinet.
- **Ironwake 100** is an American modern high-gain amp with two rows of controls. Turn **Tight** on to reduce bass before the gain stages for more defined palm mutes. Raise **Resonance** to reinforce the low end after those stages. **Ironwake Rhythm** starts with Tight on and Ember bypassed.
- **Crownline 30** is a British Class A-inspired amp with a single row of controls. Switch **Chime** on for more high-frequency drive into the preamp. Turn up **Cut** to soften the highs after the power stage. **Crownline Chime** pairs it with the Foundry cabinet and starts with Ember bypassed.
- **Rookwell 45** is a British vintage crunch amp. Turn **Ch. Mix** toward **Normal** for a fuller voicing or toward **Bright** for leaner lows and more high-frequency bite. Switch **Boost** on to drive the shared gain stage harder. **Rookwell Crunch** starts at 42% Bright with Boost and Ember bypassed.
- **Northwick 80** is a British classic rock amp. Switch **Lead** on for extra preamp gain and a tighter low end. Turn up **Damping** to increase low-frequency feedback in the power stage. The valve window follows the amp's Power switch. **Northwick Rock** starts with Lead and Ember bypassed.
- **Loxley 90** is a British hot-rodded lead amp. Turn up **Focus** to push upper mids into the gain stages. Switch **Cascade** on for more compression and sustain. The four valves light when Power is on. **Loxley Lead** starts with Cascade on, Focus at 48%, and Ember bypassed.
- **Juniper 35** is a boutique blues amp voiced for clean notes under a light touch and breakup under a stronger attack. Turn up **Bloom** for more compression and harmonic change after hard-picked notes. Switch **Fat** on to push more low mids into the preamp. **Juniper Blues** starts with Bloom at 58%, Fat on, and Ember bypassed.
- **Orison 55** is a boutique melodic lead amp. Turn up **Sustain** to lift quieter notes and compress harder attacks before the preamp. Switch **Silk** on to soften the highs between gain stages. **Orison Lead** starts with Sustain at 56%, Silk on, and Ember bypassed.
- **Strata 120** is a modern progressive metal amp. Lower **Low Drive** to keep palm-muted notes tighter, or raise it for more low-string saturation. Switch **Contour** on to cut low mids around 360 Hz. **Strata Rhythm** starts with Low Drive at 28%, Contour on, and Ember bypassed.
- **Marlow 80** is a solid-state-inspired jazz clean amp. Turn up **Warmth** to bring out the body of chords and soften the highs. Switch **Pad** on to lower the preamp input by 6 dB for hotter pickups. **Marlow Clean** starts with Warmth at 46%, Pad off, and Ember bypassed.
- **Alder DI** is an acoustic pickup preamp. Turn **Notch** on and sweep **Notch Frequency** from 75 to 800 Hz until the resonant note drops. **Alder Direct** starts with the notch off and both Ember and the guitar cabinet bypassed for full-range output.
- **Trestle 300** is a bass amp. Turn up **Drive Blend** to mix in overdrive on the upper frequencies while retaining the clean low end. Switch **Deep** on for extra weight around 47 Hz. **Trestle Direct** starts with Drive Blend at 34%, Deep on, and both Ember and the guitar cabinet bypassed.

Click the metal **Power** toggle on an amp to enable or bypass that amp slot. The indicator lights when the amp is enabled. **Power** uses the same setting as the on-screen bypass control, including for a loaded NAM capture.

Load **Harbor Clean**, **Sterling Clean**, or **Fieldnote Breakup** to start with the Foundry cabinet and Ember bypassed. **Master** sets the amp output level.

Choosing a model in Gear switches that slot to its circuit amp. Use **Capture** to load a NAM file into the slot. A loaded capture uses its own input and output trims. In a DAW, **Amp Model** selects the first circuit amp and **Amplifier 2 Amp Model** selects its copy.

When a NAM capture is tagged as including a cabinet, the amp shows **Cab included** and a downstream cabinet on that path shows **NAM bypass**. Each branch of a split is handled independently. A cabinet after the branches rejoin only bypasses when both paths contain a cabinet-inclusive capture. Captures without a recognized cabinet tag follow the cabinet’s ordinary enable setting. [NAM file metadata](https://neural-amp-modeler.readthedocs.io/en/latest/model-file.html)

To deliberately use a separate IR after a cabinet-inclusive capture, open the Cabinet panel’s **IR** menu and turn on **Keep cabinet active with NAM**. The setting saves independently for each cabinet slot. The cabinet’s regular enable switch still controls whether it processes audio.

### Browse the NAM library

Select the amp slot you want to use, then open **Capture → Browse NAM library**. Choose **Add captures…** to add one or more compatible `.nam` files. Cyfrin keeps local copies for the standalone app and plug-ins. Adding the same file again keeps its existing library entry and favorite.

Search by capture name, filename, author, or gear. Use the category menu to narrow the results by capture type. Select a capture and choose **Add favorite** to find it under **Favorites**. Favorites persist across sessions.

Choose **Load capture**, or double-click a row, to load the selected file into the amp named at the top of the library. The library shows the sample rate each model requires and displays your current audio rate when they differ. A capture with a different sample rate can stay in the library until your audio device or DAW uses the matching rate.

### Calibrate a NAM capture

Open **Calibration** beside the **Capture input** and **Capture output** trims. The panel shows the full-scale analog levels recorded in the capture’s metadata. Enter the dBu reference that corresponds to 0 dBFS for the signal feeding the capture or for the output scale you want. Enable **Calibrate input** or **Calibrate output** to apply that correction. The panel shows the correction in dB. [NAM calibration metadata](https://neural-amp-modeler.readthedocs.io/en/stable/tutorials/calibration.html)

The manual input and output trims still apply. Each calibration is off by default and saves independently for both amp slots. A capture can provide one or both reference levels. A missing level leaves that side on its manual trim.

## Choose a cabinet

Open **Gear → Cabs** or use **IR** in the Cabinet panel to choose a modeled cabinet.

| Cabinet | Character |
| --- | --- |
| Foundry 4×12 | Closed-back guitar cabinet with a full low end |
| Bedrock 8×10 | Sealed bass cabinet that extends into the lowest bass notes |
| Bramble 1×12 | Open-back guitar cabinet with a lighter low end |
| Anvil 2×12 | Twin-speaker closed-back guitar cabinet with firm low mids |
| Windrow 2×10 | Open-back guitar cabinet with two stacked speakers, lighter bass, and clear upper mids |
| Kindling 1×8 | Compact closed-back practice cabinet with focused mids and a softer top end |
| Lark 1×10 | Compact partially open-back guitar cabinet with a broad midrange for clean tones |
| Crossbeam 4×10 | Open-back guitar cabinet with four speakers, full low mids, and a smooth top end |

**Juniper Four Ten** pairs Juniper 35 with Crossbeam for blues and roots tones. **Harbor Single Ten** pairs Harbor 40 with Lark for compact clean tones. **Fieldnote Practice** pairs Fieldnote 25 with Kindling for small-cab breakup. **Sterling Twin Ten** pairs Sterling 65 with Windrow for bright clean tones. **Rookwell Closed Back** pairs Rookwell 45 with Anvil for crunch tones. **Fieldnote Open Back** pairs Fieldnote 25 with Bramble for clean and edge-of-breakup tones. **Trestle 8×10** pairs Trestle 300 with Bedrock. **Trestle Direct** bypasses the cabinet.

Select a cabinet tile in the signal chain before choosing its model or importing an IR. Each cabinet slot keeps its own model or WAV file, cut filters, and bypass state. The **IR** menu imports a custom WAV and switches back to a factory model. Rig presets and DAW projects recall factory choices and custom file paths. Keep custom source files available when reopening a rig.

Use **Level** above the cut filters to adjust the selected cabinet's output from −24 dB to +12 dB. Double-click the knob to return to 0 dB. In a split rig, select each cabinet tile to balance the branches independently. Factory models and imported WAVs both support Level. Your DAW lists the controls as **Cabinet Level** and **Cabinet 2 Level**.

Use **Pan** in the Cabinet header to place the selected cabinet in the stereo image. The range is **L 100** through **Center** to **R 100**. You can drag the knob, type a position, or double-click to center it. Mono output uses the centered signal. Your DAW lists the two controls as **Cabinet Pan** and **Cabinet 2 Pan**.

### Choose cabinet convolution

Open **IR → Convolution mode** in the Cabinet panel. The setting applies to both cabinet slots and saves with the rig.

| Mode | Cabinet response length | Reported rig latency |
| --- | ---: | ---: |
| Standard | Up to 8,192 samples | 280 samples |
| Low Latency | Up to 8,192 samples | 152 samples |
| Extended IR | Up to 32,768 samples | 280 samples |

Choose **Low Latency** for a shorter monitoring delay. Choose **Extended IR** to retain a longer imported response or more of a factory room microphone response at high sample rates. Longer responses use more CPU. Imported WAVs can contain up to 32,768 frames, both in the file and after resampling to the current audio rate. Standard and Low Latency use the first 8,192 resampled frames. The footer shows the active rig latency. Switching into or out of Low Latency resets cabinet and alignment buffers and can briefly interrupt playback. For recording, select the mode before the take.

### Choose a cabinet microphone

Select any factory cabinet in Gear. Open **Factory mic** in the Cabinet header and choose a microphone. Drag the mic capsule sideways and release to hear the nearest modeled position. You can also choose the exact position from the microphone menu. Choose **Factory mic** to restore the cabinet’s original response. Imported WAVs use the response in the file.

| Microphone | Drag between |
| --- | --- |
| Coil D1 | Angled and on-axis at 8.5 cm, or on-axis and cone edge at 25 cm. Use **Distance** to switch. |
| Weft R1 ribbon | Angled and on-axis at 18 cm. Its figure-eight response includes a reflection arriving behind the mic. |
| Folio C1 condenser | Angled and on-axis at 18 cm. The cardioid condenser has a brighter upper range. |
| Room 41 omni | Off-center and centered room positions, 1.10 m from the baffle. Both include modeled room reflections. |

To blend two microphones, choose the first mic and click **Add second mic**. **Mic Blend** sets the balance from 0% for the first mic to 100% for the second. Choose **Mic 1** or **Mic 2** to position one when the capsules overlap. Each cabinet slot recalls its own mic positions and blend. Choose **Off** in the second mic menu to return to one mic. Both cut filters shape the combined sound.

Click **Ø** next to the second mic selector to invert that mic's polarity. The button lights up when polarity is inverted. With both mics mixed in, the switch changes where their signals reinforce or cancel.

Use **Mic Delay** to shift the timing between the two mics by up to 5 ms. Positive values delay **Mic 2**, negative values delay **Mic 1**, and zero aligns their first arrivals. Type a value below the knob for finer adjustment. Double-click the knob to return to zero.

Each cabinet slot saves its mic choices, blend, polarity, and delay. You can automate **Mic Blend**, **Invert Second Mic**, and **Mic Delay** independently for both cabinet slots in a DAW. Loading a factory preset uses its factory voicing.

## Edit the signal chain

Click **Add effect** and choose a category to append a module. Right-click a tile, or focus it and press **Shift+F10**, to insert before or after it, replace it, remove it, move it one step or toggle bypass. The insert and replace menus use the same categories. Drag a tile onto another tile to move it to that position.

Choose **Duplicate** on a pedal, amp or cabinet to place a second instance immediately after the original. The copy starts with the original's settings, bypass state and any imported asset. It has its own controls and DAW automation parameters. Scroll horizontally to see longer chains.

Selecting a module opens its hardware controls. Other new insertions and replacements start enabled. Removed modules retain their settings, and bypassed modules stay in the chain. **Undo** and **Redo** cover the most recent 32 routing edits. Presets and DAW sessions save module membership, order and settings. Older sessions retain their original automation mappings.

Bypass a delay pedal or a reverb with spillover to let its tail decay while new notes pass dry. Stillroom, Silverline, Twangline, Glasshouse, Highvault, Nightbloom, Prismveil, Backwash, and Stonefield support reverb spillover. Remove the pedal from the chain to clear its tail. The effect setting and footswitch use the same bypass behavior.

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

Choose **Aureole** under **Gear → Pedals → Modulation**. **Rate** sets the speed of the pulse, **Depth** sets how far the phase sweep moves, and **Width** spreads the pulse across the left and right channels. Drag **Mode** up or right for **Vibrato**, which plays the phase-shifted signal on its own. Drag down or left for **Chorus**, which blends it with the dry guitar.

### Use Meridian stereo auto-pan

Choose **Meridian** under **Gear → Pedals → Modulation**. **Rate** sets how often the signal sweeps between sides, and **Depth** sets how far it moves. **Shape** moves from a sine wave at 0% through a triangle at 50% to a softened square at 100%. At full Depth, a centered guitar signal sweeps all the way across the stereo field. At zero Depth, both channels pass through at unity gain.

### Use Driftwood bucket-brigade delay

Choose **Driftwood** under **Gear → Pedals → Delay**. Use **Time** for 35–720 ms manual delay. Longer delays have darker repeats. **Feedback** sets how many repeats you hear, **Mod** adds stereo pitch movement, and **Mix** balances the repeats with the original signal.

Turn on **Sync** to set the delay to quarter notes, eighth notes, dotted eighths, or eighth-note triplets. In the standalone app, click **Tap** on consecutive quarter notes to set the tempo. In a DAW, Sync follows the host tempo. The same timing controls are available on Afterimage.

### Use Windlass tape echo

Choose **Windlass** under **Gear → Pedals → Delay**. Set **Time** from 50 to 900 ms or turn on **Sync** to use a beat division. **Wow** controls the slow pitch drift and **Flutter** controls the faster movement. Raise **Drive** to compress louder repeats, set **Feedback** for repeat length, and use **Mix** to blend the effect with the guitar.

### Use Crosswind ping-pong delay

Choose **Crosswind** under **Gear → Pedals → Delay**. Set **Start** to Left or Right to place the first repeat. Each later repeat moves to the opposite side. **Time** sets the interval from 35 to 1000 ms, and **Sync** locks it to the selected beat division. The pedal sums the stereo input for the echoes and preserves both dry channels. **Feedback** sets the number of repeats, and **Mix** sets their level relative to the dry signal.

### Use Undertow reverse delay

Choose **Undertow** under **Gear → Pedals → Delay**. **Time** sets how much audio each backward-playing section covers, from 60 to 1200 ms. The sections overlap so each fades into the next. Turn on **Sync** to set the section length in beats. The standalone app uses **Tap** tempo, and the plug-in follows the DAW tempo. **Feedback** controls how much audio is recycled into later sections, **Tone** darkens those repeats as you turn it down, and **Mix** sets the balance with the original guitar.

### Use Waypoint multi-tap delay

Choose **Waypoint** under **Gear → Pedals → Delay**. **Time** sets when the fourth echo arrives, from 50 to 1500 ms. The first three land at ⅜, ½, and ¾ of that time. Turn on **Sync** to align the fourth echo with a beat division and set the tempo using **Tap** in standalone or the DAW in the plug-in. **Spread** moves the echoes left and right in turn. **Feedback** repeats the full four-echo pattern, and **Mix** sets its level against the dry guitar.

### Use Breakwater ducking delay

Choose **Breakwater** under **Gear → Pedals → Delay**. Raise **Duck** to lower the echoes while you play. Use a short **Release** to bring the repeats up between notes or a longer one to let them swell after a phrase. At 0% Duck, the echoes play at their regular level. Set **Time** from 40 to 1200 ms or turn on **Sync** to use a beat division. **Feedback** controls how long the repeats last, and **Mix** balances them with the dry guitar.

### Use Moonwake modulated delay

Choose **Moonwake** under **Gear → Pedals → Delay**. **Rate** sets how quickly the echoes bend in pitch, and **Depth** sets how far they move. At 0% Depth, the delay stays steady. **Time** sets the center of the delay sweep from 35 to 1400 ms. **Sync** locks that center to the chosen beat division while **Rate** stays in hertz. **Feedback** sets how long the repeats last, and **Mix** balances them with the dry guitar.

### Use Starfall shimmer delay

Choose **Starfall** under **Gear → Pedals → Delay**. **Shimmer** blends the regular echoes with a voice one octave higher. Turn it to 100% to hear only the octave voice in the repeats. **Time** sets the echo interval from 60 to 1500 ms, and **Sync** sets it to a beat division. **Feedback** sets how long the repeats last, and **Mix** balances them with the dry guitar.

### Use Stillroom room reverb

Choose **Stillroom** under **Gear → Pedals → Reverb**. **Pre-delay** adds up to 80 ms before the room response, **Size** changes the spacing of the reflections, and **Decay** sets how long the tail lasts. **Diffusion** makes the tail denser, **Damping** controls how quickly its high frequencies fade, and **Mod** adds subtle movement to the tail.

Use **Low cut** and **High cut** to shape the wet signal, **Width** to move the reflections from mono to stereo, and **Mix** to balance them with the dry guitar. Click **Parameters** in the toolbar to enter exact values.

### Use Silverline plate reverb

Choose **Silverline** under **Gear → Pedals → Reverb**. **Pre-delay** adds up to 100 ms of separation between the guitar and the reverb. **Decay** sets the tail from 0.40 to 5.00 seconds, **Size** changes how quickly the tail builds, and **Diffusion** controls its density. Raise **Damping** to let more high frequencies ring, or raise **Mod** to add gentle movement.

Use **Low cut**, **High cut**, **Width**, and **Mix** to place the plate behind the guitar. Click **Parameters** for exact values.

### Use Twangline spring reverb

Choose **Twangline** under **Gear → Pedals → Reverb**. Raise **Diffusion** to bring out the spring's metallic drip on picked notes. **Size** changes the spacing between the spring pickups, and **Decay** controls the tail from 0.30 to 3.50 seconds. **Pre-delay** adds up to 80 ms before the spring response. **Damping** controls how much treble recirculates, and **Mod** adds a slight pitch movement.

Use **Low cut** and **High cut** to shape the wet sound, **Width** to choose its stereo spread, and **Mix** to set the level against the guitar.

### Use Glasshouse chamber reverb

Choose **Glasshouse** under **Gear → Pedals → Reverb**. **Size** changes the spacing of the first wall reflections and the buildup of the tail. **Pre-delay** adds up to 120 ms before the chamber response, and **Decay** sets a tail from 0.35 to 4.50 seconds. Raise **Diffusion** for a denser tail, use **Damping** to shape how quickly the treble fades, and use **Mod** to add gentle movement.

**Low cut** and **High cut** shape the wet signal. **Width** controls the stereo spread, and **Mix** balances the chamber with the dry guitar.

### Use Highvault cathedral reverb

Choose **Highvault** under **Gear → Pedals → Reverb**. **Size** moves the reflections farther apart as you turn it up. **Pre-delay** adds up to 180 ms before the reverb, and **Decay** sets the tail from 0.60 to 9.00 seconds. Raise **Diffusion** to make the tail denser, use **Damping** to control how quickly the highs fade, and use **Mod** to add gentle movement.

Set **Low cut** and **High cut** to shape the wet sound, **Width** to set its stereo spread, and **Mix** to blend it with the guitar.

### Use Nightbloom ambient reverb

Choose **Nightbloom** under **Gear → Pedals → Reverb**. Turn **Size** up for a slower buildup and set **Decay** for a tail from 0.90 to 14.00 seconds. **Pre-delay** adds up to 200 ms of separation from the dry note. **Diffusion** controls how densely the tail builds, **Damping** controls how quickly the treble fades, and **Mod** adds movement.

Use **Low cut**, **High cut**, **Width**, and **Mix** to shape and place the tail while keeping the attack of the guitar clear.

### Use Prismveil shimmer reverb

Choose **Prismveil** under **Gear → Pedals → Reverb**. Raise **Shimmer** to add layers an octave and two octaves above the guitar. The original pitch remains in the reverb, and **Decay** sets how long the combined tail lasts, from 0.80 to 12.00 seconds. Use **Pre-delay** and **Size** to place the tail behind the note. **Diffusion**, **Damping**, and **Mod** set its density, treble decay, and movement.

Use **Low cut**, **High cut**, **Width**, and **Mix** to shape the combined tail. At 0% Shimmer, the reverb keeps only the original pitch.

### Use Backwash reverse reverb

Choose **Backwash** under **Gear → Pedals → Reverb**. **Length** sets how much of the reverb is captured and played backward, from 120 to 1600 ms. The wet signal swells after the dry note as the buffer fills. **Decay** sets the length of the reverb that feeds the capture. Use **Pre-delay** and **Size** to change the timing and sense of space, **Diffusion**, **Damping**, and **Mod** to shape the texture, and the output filters, **Width**, and **Mix** to blend the swell into the rig.

### Use Stonefield convolution reverb

Choose **Stonefield** under **Gear → Pedals → Reverb**. It opens with the Factory Chamber IR, which is generated from Cyfrin Tone's chamber model. Use **IR → Load reverb IR** to load a mono or stereo WAV up to two seconds long. The import accepts 16-, 24-, and 32-bit PCM or 32-bit float WAV at 22.05–192 kHz. Stonefield resamples it to the current audio rate and retains the two channels of stereo files. Use **IR → Use factory IR** to switch back.

Set **Decay** to 100% for the IR's full envelope or turn it down to shorten the tail. **Damping** softens the later reflections, **Diffusion** adds scattering, and **Size** sets the spacing of that scattering. **Pre-delay** and **Mod** adjust the timing and movement of the wet signal. Use **Low cut**, **High cut**, **Width**, and **Mix** to shape the return. Each Stonefield instance can use a different file. Full rig presets and DAW projects save the file paths so keep the source files available.

### Use Terrace five-band graphic EQ

Choose **Terrace** under **Gear → Pedals → EQ**. Drag the **100 Hz**, **250 Hz**, **630 Hz**, **1.6 kHz**, or **4 kHz** fader up to boost its band or down to cut it. Each fader has a ±12 dB range. Double-click a fader to return it to 0 dB or open **Parameters** to enter a value. The graph shows the combined response of all five bands, including how nearby bands overlap.

Place Terrace before the amp to shape which frequencies drive it harder, or after the cabinet to shape the finished tone. A duplicate has its own faders, response curve, and DAW automation.

### Use Ridgeline ten-band graphic EQ

Choose **Ridgeline** under **Gear → Pedals → EQ**. Its ten faders cover 31.25 Hz, 62.5 Hz, 125 Hz, 250 Hz, 500 Hz, 1 kHz, 2 kHz, 4 kHz, 8 kHz and 16 kHz. Drag up to boost a band or down to cut it by up to 12 dB. Double-click a fader to reset it, or use **Parameters** to enter the exact gain. The response plot shows how the adjacent bands combine.

The 16 kHz fader is disabled at sample rates of 32 kHz and below. The preset retains its gain and reapplies it when the audio sample rate supports the band. Each Ridgeline instance has independent controls and DAW automation.

### Use Vector parametric EQ

Choose **Vector** under **Gear → Pedals → EQ**. **Frequency** moves the band centre from 60 Hz to 10 kHz. **Gain** sets the boost or cut up to 18 dB, and **Q** controls the width. Lower Q affects a wider range, while higher Q focuses the adjustment around the centre.

The live plot marks the centre frequency and shows the combined effect of Frequency, Gain and Q. Open **Parameters** to enter an exact value. The plot dims on bypass and continues to show the selected settings. Each Vector instance has its own curve and DAW automation.

### Use Airlock high-pass filter

Choose **Airlock** under **Gear → Pedals → EQ**. Set **Cutoff** from 20 Hz to 2 kHz to reduce frequencies below that point. Choose **12 dB/oct** for a gentler roll-off or **24 dB/oct** for a steeper cut. The graph marks the cutoff, where the signal is about 3 dB down, and shows how quickly the low frequencies roll off.

Use a low cutoff before the amp to reduce rumble, or a higher cutoff after the cabinet for a thinner tone. Open **Parameters** to enter an exact cutoff or select a slope by name. Each Airlock instance has its own controls, response and DAW automation.

### Use Dusk low-pass filter

Choose **Dusk** under **Gear → Pedals → EQ** to reduce frequencies above the cutoff. **Cutoff** runs from 120 Hz to 10 kHz and starts at 6.5 kHz. Choose **12 dB/oct** for a gentler roll-off or **24 dB/oct** for a steeper cut. The graph marks the cutoff at about −3 dB and shows the amount of treble reduction.

Place Dusk after the amp and cabinet to soften a bright tone, or after a delay to darken its repeats and the dry sound together. Open **Parameters** to enter an exact cutoff or select a slope by name. A second Dusk has its own controls and automation.

### Use Cinder wah pedal

Choose **Cinder** under **Gear → Pedals → EQ**. Drag the treadle down toward the heel for a darker sound or up toward the toe for a brighter sound. The resonant peak sweeps from 350 Hz to 2.2 kHz and follows the treadle on the live plot. Double-click the treadle to restore its 50% starting position. Click the metal footswitch to bypass or enable the effect.

Open **Parameters** to enter a position from 0 to 100%. In a DAW, automate **Wah Position** for the first pedal and **Wah 2 Position** for its copy. Place Cinder before the distortion pedal or amp to shape the frequencies driving those stages.

### Use Glint auto-wah

Choose **Glint** under **Gear → Pedals → EQ**. The resonant peak starts at 350 Hz and sweeps upward as you play harder, up to 2.2 kHz. Put Glint before heavy compression or distortion to keep the sweep sensitive to picking dynamics. The live plot follows the signal reaching Glint in the chain.

- **Sensitivity** changes how much input level opens the sweep. Higher settings respond to softer notes.
- **Range** sets how far the peak can travel. At 0% it stays at 350 Hz. At 100% a sufficiently strong signal opens it to 2.2 kHz.
- **Attack** controls how quickly the filter opens. **Release** controls how slowly it closes after the note decays.

Open **Parameters** for exact values. A second Glint has independent detection, controls, and DAW automation.

### Use Kestrel envelope filter

Choose **Kestrel** under **Gear → Pedals → EQ**. Set the resting **Cutoff** between 80 Hz and 4 kHz, then set **Depth** to control the direction and distance of the sweep. Positive values open the cutoff upward as you pick harder. Negative values sweep it downward. Zero holds a fixed cutoff. The maximum sweep is three octaves in either direction, with the moving cutoff limited to 31.25 Hz–8 kHz.

- **Mode** selects low-pass, band-pass, or high-pass. **Resonance** shapes the response around the moving cutoff.
- **Sensitivity** sets how much signal is needed to trigger the sweep. **Attack** controls how quickly it moves. **Release** controls how quickly it returns to the resting cutoff.

The live graph shows the cutoff as you play. Open **Parameters** to enter an exact setting or choose a mode by name. Kestrel 2 has independent detection, controls, and DAW automation.

### Use Aperture resonant filter

Choose **Aperture** under **Gear → Pedals → EQ**. Set **Frequency** from 50 Hz to 8 kHz and use **Resonance** to shape the response around that point. In low-pass and high-pass modes, higher resonance emphasizes the cutoff. In band-pass and notch modes, higher resonance narrows the band around the selected frequency.

Set **Mode** to low-pass, band-pass, high-pass, or notch. Blend in the dry signal with **Mix** to soften the filter. At 100% Mix, Notch rejects the selected frequency. At 0%, the signal is fully dry. The plot shows the response including the blend.

Open **Parameters** to enter exact values or choose a mode by name. You can automate **Resonant Filter Frequency** in a DAW for a timed sweep. A second Aperture has its own settings and automation.

### Use Larkspur acoustic simulator

Choose **Larkspur** under **Gear → Pedals → EQ**. For a direct acoustic-style sound, start with a clean electric-guitar input and bypass the amp and cabinet. **Concert** gives a tighter low end. **Jumbo** emphasizes a deeper body resonance.

Raise **Body** to bring out the modeled guitar-body resonances. Raise **Air** to emphasize string detail and **Mix** to blend more of the modeled sound into the dry guitar. The response plot shows how the selected voice and all three knobs shape that blend.

Open **Parameters** for exact values. A second Larkspur has its own controls and DAW automation.

### Run two branches in parallel

Select an effect and click **Split**. The selected effect starts in branch A and branch B carries dry signal from the split. Drag a tile into the other branch, including onto its **Dry** tile, or use the tile's **Move to** menu. Effects before the split and after the join process the common signal.

Use **Blend** to mix the branches. **0% B** plays branch A, **50% B** blends them equally, and **100% B** plays branch B. The plug-in exposes this control to DAW automation as **Parallel branch B**. Click **Join** to turn both branches into a single chain in A-then-B order. Routing edits support **Undo** and **Redo**. Presets and DAW sessions save the branches and blend.

### Put a complete rig on each branch

Split at **Vesper 50**, then use **Duplicate** on the amp and cabinet tiles. Use **Move to** on each tile to put an amp followed by a cabinet in each branch. Select a tile in the chain or **Gear** to edit that instance. For a stereo pair, set the cabinet in branch A to **L 100** and the cabinet in branch B to **R 100**. Leave **Blend** at **50% B** for equal branch weights, then adjust each cabinet's **Level** to balance the two sounds.

Open **Capture** on an amp to load a supported mono LSTM `.nam` capture at the current audio sample rate or switch back to the circuit model. When a capture is active, use **Capture input** and **Capture output** to adjust its levels. Full rig presets and DAW projects remember each capture's file path.

## Reuse an effect's settings

Right-click an effect tile or focus it and press **Shift+F10**, then open **Settings**. Use **Copy settings** and **Paste settings** to transfer controls between effects of the same type, including across rigs. Use **Save effect preset** and **Load effect preset** to keep those settings in a `.cyfrinfx` file.

The target effect keeps its place in the chain, its bypass state and any loaded amp capture or IR. Full rig presets use the separate `.cyfrin` format.
