# Using Cyfrin Tone

## Connect and play

**Audio/MIDI Settings** opens the first time you run the standalone app. Reopen it from **Options → Audio/MIDI Settings**. In **Devices**, select your audio interface, guitar input channel, outputs, sample rate, buffer, and MIDI inputs. Start at 48 kHz and 128 samples. Use an instrument-level input. The standalone app starts with input muted to guard against microphone feedback. **Mute audio input** is available above every tab.

The Studio footer shows **Muted** beside the input gain when input mute is on. **No input** means there is no active input device or channel, so the app mutes input automatically. Click either status to open **Audio/MIDI Settings**. After reconnecting or enabling an input, clear **Mute audio input** when you are ready to hear the rig.

In **Levels**, play a note and check for **Input signal detected**. The indicator reads the selected input channels while **Mute audio input** is on. If it keeps waiting for a signal, check the selected channel and the interface's input gain. Clear **Mute audio input** when you are ready to hear the rig. Use computer playback on your interface for processed monitoring.

**Input peak** shows the loudest enabled interface input before mute and rig gain. **Output peak** shows the loudest channel of app playback before it reaches the driver. Both report dBFS and hold peaks and **CLIP** warnings for two seconds. If input clips, lower the interface gain. If output clips, lower the rig output or the level of the playback source.

Use **Rig input trim** and **Rig output level** to adjust the same gain values shown in the Studio footer. The values belong to the current rig and follow preset recall. Enable **Mute app playback** when monitoring directly on your interface. The checkbox shares Live's monitor mute and silences all app playback, including backing audio. Leave **Mute audio input** cleared when you want the guitar signal to reach the rig or Recorder.

To set a starting trim, keep your guitar at its usual pickup and volume settings. In **Levels**, click **Measure input** and play your loudest notes and chords for four seconds. The app measures the first enabled input before rig gain and suggests a trim that brings the peak near −12 dBFS. **Mute audio input** can stay on. Click **Apply trim** to use the suggestion in the current rig. If the signal is near clipping or too quiet for a useful trim, adjust the interface gain and measure again. Remeasure after switching pickups or changing interface gain.

In **Diagnostics**, keep your guitar connected at its normal playing settings, keep the strings quiet, and click **Measure noise**. The dialog measures two seconds from the first active input channel, which feeds the guitar rig. It shows the result in dBFS RMS before the rig's input gain or effects. **Mute audio input** can stay on. Measure again after changing the input channel or interface gain.

The monitoring readout adds the rig’s DSP delay to the latest valid loopback measurement. Until you measure, it uses the driver’s reported input and output delays when available. On supported backends the dialog also shows the driver's overrun and underrun count. Try a larger buffer if the count rises during playing and you hear interruptions.

To measure the interface round trip, connect the first enabled line output to the first enabled line input with a suitable line-level cable. Turn off hardware direct monitoring and keep **Mute audio input** checked until you remove the loopback cable. [Line-level loopback wiring](https://support.focusrite.com/hc/en-gb/articles/360005040720-How-to-set-up-a-Focusrite-interface-in-OBS) · [Hardware direct monitoring](https://support.focusrite.com/hc/en-gb/articles/207546305-What-is-direct-monitoring)

Click **Measure loopback** after finishing any active recording. The app briefly pauses playback to send a quiet test signal. It displays the measured interface delay in milliseconds and samples. The test signal goes directly through the selected device route and bypasses the rig. If there is no return, check the cable and enabled channels. If the return clips, lower the interface's line input gain and retry. Run the test again after changing the device, channels, sample rate, or buffer.

On Linux with a UMC204HD, choose **ALSA**, then select **UMC204HD 192k, USB Audio; Front output / input** for both Input and Output. Under **Active input channels**, select **channel 1** or **channel 2** to match the guitar jack you use. Select output channels **1** and **2** for the main output pair. Clear **Mute audio input** when you are ready to monitor through the rig. Duplex playback was verified at 44.1 kHz and a 512-sample buffer.

For a guitar plugged directly into the UMC204HD, set its channel to **INST** and start with **PAD** released. Watch the channel's **CLIP** light while playing your hardest notes and adjust the interface gain accordingly. Turn **MIX** fully toward **PB** to hear the processed rig on the main outputs. On headphones, select **MONITOR A** to hear playback channels 1 and 2. [Behringer UMC204HD quick start guide](https://cdn-media.empowertribe.com/80bb893501d44486b369f95e435a1548/QSG_BE_0805-AAR_U-PHORIA-Series_WW.pdf#page=17)

If the ALSA stream stops during recording, Recorder finalizes the audio captured up to the stop and reports that the audio device changed. Plug the interface back in and click **Reconnect audio** in **Diagnostics**. The app refreshes the device list and retries the configured input and output with their saved channels, sample rate, and buffer size. If the interface is still missing, the dialog identifies the unavailable endpoint. If you changed drivers, select the intended driver and interface in **Devices** first. Reopening the interface ends an active take. Check **Input signal detected** in **Levels** before resuming.

Click the current preset name in the toolbar to open the factory preset menu. Use the arrows on either side to step through factory presets. Use the preset library search to filter by name or category.

When a Factory preset is revised in a new build, select it again in **Presets → Factory** to load the revised controls. The standalone app restores the rig snapshot it saved at the end of the previous session, including edits.

Watch the meters in the footer and adjust input and output gain there. Each meter has separate **L** and **R** LED rows, with the louder channel's peak in dBFS below. A mono guitar input lights **L**. The output rows follow what you hear, including standalone playback and monitor mute. If you hear dry and processed guitar together, disable hardware direct monitoring on that interface channel. In a DAW, use its audio device and monitoring settings.

In the standalone app, click **Maximize** in the title bar or at the far right of the Studio toolbar, or press **F11**. The title bar stays visible, with **Minimize**, **Restore**, and **Close** available. Click **Restore** or press **F11** or **Esc** to return to the previous window size and position.

To make text, buttons, and icons easier to read, open **UI scale** in the footer beside **Scope**. Choose **Auto** or a saved scale from **100%** to **200%**. In the standalone app, Auto uses the current display and accounts for system scaling. At 100% system scaling, it targets 125% on a 2560 × 1440 display and 150% on a 3840 × 2160 display. In a DAW, Auto follows the host and system scaling. The percentage in the footer shows the app's own magnification. The editor may use a lower percentage to fit a smaller window.

From **Recorder**, **Practice**, **Looper**, **Live**, **Spectrum Analyzer**, or **Oscilloscope**, click **Back to Studio** at the upper left to return to the rig editor. Any recording, loop, or backing track already running continues while you edit the rig.

## Save and browse user presets

**Presets** hides automatically in narrow windows to give the rig and signal chain more room. Use the panel icon beside the Cyfrin Tone name to open Presets temporarily. Widen the window to restore your saved visibility choice. The panel icon saves your choice when there is room for the sidebar.

Open **⋯** in the **Presets** header to import or export a preset. In the standalone app, the same menu opens **MIDI preset assignments**.

Open **Presets → User** and choose **Save rig…**. Enter a name to save the current settings and signal chain in the managed preset folder. Reusing a name creates a numbered copy. Use **Search presets** to filter the User list and click a result to recall it.

Click **Folder** to open the managed directory. To bring an existing `.ct` or `.cyfrin` file into the library, copy it there and click **User** again to refresh the list. Standalone and plug-in editors in the same local profile share the folder. **Export preset** still saves a copy to a location you choose.

Use the **…** button beside a User preset for **Rename** and **Duplicate**. Rename saves the new display name in the existing file, so favorites and MIDI assignments keep opening that rig. Duplicate creates a separate file from the selected saved rig. Give it a name to distinguish it in the library.

Choose **… → Category and tags…** to organize a saved rig. Enter one optional category, such as Rock, and separate multiple tags with commas, such as Wide, Live. Leave a field empty to clear it. Use the category and tag dropdowns together with **Search presets**. Choose **Without a category** to find unclassified presets, or **All categories** and **All tags** to clear the filters.

The labels travel with the saved preset file and its duplicates. After editing labels on the current rig, click its library entry to recall the saved version before exporting.

## Favorite a preset

In **Presets → Factory**, click the outline star beside a preset. The filled star marks it as a favorite. Click the filled star in **Factory** or **Favorites** to remove it.

To favorite a saved rig, open **Favorites**, click **Add preset…**, and choose a `.ct` or `.cyfrin` file. Use **Save rig…** or **Export preset** first if you are still editing the rig. Use **Search presets** to filter the combined list, and click a favorite's name to recall it.

Favorites are shared between standalone and plug-in editors in the same local profile. Saved favorites link to the original files. If a preset moves, use its star to remove the old entry and add the file from its new location. Removing a favorite keeps the rig file on disk.

Use an updated build in both editors to open a list that contains factory favorites.

## Reopen a recent rig

Open **Presets → Recent** and click a rig to recall it. The list keeps up to 24 distinct presets with the most recently recalled first. **Search presets** filters the list. Factory selections, imported rigs, and standalone MIDI Program Change recalls appear automatically after they load successfully.

History is shared between standalone and plug-in editors in the same local profile. Reopen **Recent** to pick up changes from another editor. Saved rigs open from their original files. If a rig moved, import it from its new location to add that path to the list.

## Compare the input and output spectra

Click the bars icon in the footer. Hover over it to see **Spectrum analyzer**. **Input** shows the signal before the rig's input gain and effects. **Output** shows the final signal. In the standalone app, Output includes any backing track, metronome, or loop you hear, and follows monitor mute. **Compare** overlays the two traces and shows each signal's strongest frequency and level in dBFS.

The horizontal scale runs from 20 Hz to 20 kHz. The region above the current device's Nyquist limit is shaded. Each trace shows the stronger channel at each frequency, so opposite-polarity stereo signals remain visible. Click **Spectrum** again or use **Back to Studio** to close the analyzer. Opening the display leaves the signal chain and audio latency unchanged.

## Inspect the waveform with the oscilloscope

Click the waveform icon in the footer. Hover over it to see **Oscilloscope**. **Input** shows the audio before the rig and **Output** shows what the app sends to the output. Mono shows one trace and stereo shows separate left and right traces. The readings below the graph show each channel's peak level in dBFS.

Use **Time** to show 5, 10, 20, or 50 ms. Use **Range** to zoom from ±1 to ±0.25 full scale without changing audio gain. The dotted line marks a rising zero crossing when the scope can trigger. With silence or no clear crossing it shows the latest samples in Free run. **Freeze** holds the traces while audio keeps playing. Click **Resume** for live readings again.

## Blend clean guitar with the rig

Use **Clean blend** in the Studio meter bar to mix your dry guitar with the full signal chain. Drag toward the left to bring in more clean signal, or type the processed percentage in the value box. **0% rig** is fully clean, **50% rig** gives both paths equal weight, and **100% rig** uses the full processed sound. Double-click the slider to restore 100%.

The dry guitar is taken before the rig's input gain and aligned to the processed path. Output trim and protection apply to the processed path before mixing. **Blend** in a split chain still mixes its A and B branches. **Clean blend** then mixes that rig output with the dry guitar. Rig presets save the value, and DAWs can automate it through the existing **Mix** parameter. The global **Bypass** button plays the dry path and retains the blend setting for when you re-enable the rig.

## Find gear

The stacked **All gear** icon shows every factory amp, cabinet, and pedal in the right-hand Gear panel. The amp head, stompbox, and speaker cabinet icons filter the catalog. Hover over any icon for its label. Type in **Search gear** to narrow by name, category, or description. For example, try **Stonewall**, **spring reverb**, or **4x12**. The pedal type menu can further narrow the **Pedals** results.

Use the **List** icon at the top of Gear for previews alongside the device descriptions. Use the grid icon for **Tiles**, which put the name and status below the photo. Tiles use a single column when the panel is narrow. The app keeps your active search and filters as you switch views and remembers the view after relaunch.

Select a result to use it in your rig. Click **Clear** to browse the current tab again.

## Build a parallel rig

Save the current preset before loading a template. In Studio choose **Split → Load rig template → Wet-Dry-Wet lead**. The center carries your amp and cabinet. The other two paths return wet effects. Click a lane label to adjust its level or right-click for recording, editing and MIDI. **Route → Workspace** changes the board size. To start with your own gear, select a tile and use **Split → Split at selection**. [Signal routing guide](SIGNAL_ROUTING.md)

For four independent rigs, load **Four amplifier rig**. Right-click C or D to load a NAM capture, choose a cabinet or IR, or position the microphones. Drop effects on either side of the amp or cabinet. To remix a take later, [record the paths on separate tracks](RECORDING_PROJECTS.md#record-parallel-paths).

## Record a guitar take

Open **Recorder** in the standalone toolbar and click **Takes & Video**. The setup view opens with Record, camera, and backing controls. The take timeline appears when recording starts or you select a saved take. Open **Recorder settings → Capture settings → Choose recording folder** to change the destination. The default is **Cyfrin Tone/Recordings** under Music, with Documents as the fallback. Recorder remembers your chosen folder, WAV format, stem choices, and count-in settings between launches.

Click **Record**. The dot turns red while the take is recording. Use the pause bars to pause and the triangle in that same button to resume. Click the stop square to finish the take. Hover over any transport icon to see its action. Recorder defaults to 24-bit WAV at the audio device's sample rate. **Dry DI.wav** captures the selected guitar input before the rig. **Processed.wav** captures the rig output. Both files share a start time and length. Recorder compensates for rig latency while saving and lets the rig finish processing the last input frames. A notice identifies any dry samples used during a latency change or missing output replaced with silence after an interruption. Recorder leaves out paused intervals and stops after 30 minutes of captured audio.

Use **Capture settings** to choose 16-bit PCM, 24-bit PCM, or 32-bit float WAV and select the guitar stems to save. At least one guitar stem is required. **Save Input Gain DI** adds a separate WAV after the engine's input gain and before the rack. Reamping continues to use the raw Dry DI. Video with the processed guitar soundtrack requires the Processed stem. The menu shows the free space on the recording volume. If space falls below the reserve, Recorder stops and attempts to finish the take. After an interruption, choose **Capture settings → Recover interrupted take** and select the folder containing the partial WAVs. Recovery copies readable checkpoints to a new take folder.

For a separate microphone stem, enable two inputs under **Options → Audio/MIDI Settings** and choose **Capture settings → Use second input for microphone**. The first enabled input feeds the guitar rig. The second saves an independent mono **Microphone.wav**. It starts muted in the monitor mix. Open **Mixer**, enable it, and unmute the microphone only when your monitoring setup is ready.

**Capture settings → Count-in** defaults to **Off**. Choose **1 bar** or **2 bars** to hear four or eight beats before the take starts. The count uses the tempo and click level from **Practice**, including when the metronome is off. While counting, **Stop** cancels the take and preserves the previous recording. The lead-in stays out of both WAVs. With **Play with Record** checked in the backing section, the backing track starts with the take on the next downbeat.

To record over music, drop a mono or stereo MP3, WAV, AIFF, FLAC, or Ogg Vorbis file on **Takes & Video** or click **Import backing track**. Click or drag the waveform to cue the song, or focus it and use the arrow keys. Shift-drag to set an A/B loop. **Playback options** provides loop points, speed, transpose, pitch preservation, track replacement, and **Add backing to Arrangement**. Volume and **Play with Record** are beside the backing transport. With **Play with Record** checked, recording starts the backing at the cue and follows the take's pause, resume, and stop controls. Recorder remembers the last imported audio file and opens it paused on restart. Use a saved Practice session to restore the cue and loop settings as well.

Enable **Save practice mix** before recording to save **Practice Mix.wav** alongside the guitar stems. The stereo file captures the processed guitar, backing, and any microphone audio enabled in the monitor mix. It shares the guitar stems’ start, length, sample rate, and bit depth. Count-in clicks, metronome clicks, and paused intervals stay out of the mix. A mono monitor is saved identically in both channels. The **Mixer** provides volume, pan, mute, solo for input channels, peak and RMS readings, and an optional master limiter. Use **Restore take mix** to recall the settings from the start of a saved take.

Enable **Save backing stem** to save **Backing Track.wav** as a separate stereo file aligned with the guitar stems. It captures the backing player's speed, pitch, and loops before the monitor volume. Choose **Backing track** in the playback selector to audition it or in **Export…** to convert it to WAV or FLAC.

**Capture settings → Waveform color** changes the take and backing waveforms. Recorder and Practice share the color, and it is restored when you reopen the app. **Take options** also remembers the waveform height chosen from its menu and whether to show the separate backing and microphone lanes.

Open **Saved take** to select a recording. The list shows complete takes in the chosen folder, newest first, with their durations. Recorder selects a new take after saving it. On restart, it reopens the current recordings folder when available. Choose a different parent folder under **Capture settings** to browse another library, or use **Take files → Refresh saved takes** after moving take folders.

The **Dry DI** and **Processed** waveforms grow as you record. They hold their position during Pause and continue from the same point when you resume. After Stop, the saved take opens for playback. Select **Dry DI**, **Processed**, or **Practice mix** when available, then click **Play**. **Take files → Show take files** opens the selected take’s folder so you can drag the WAVs onto tracks in your DAW.

Click the shared time ruler or a saved waveform to seek. The ruler and playhead align the guitar, saved backing, microphone, and video lanes. Use **Take options** to set the in and out points, fades, common gain, track gains, and video delay, zoom to the edited range, toggle the separate backing and microphone lanes, or undo and redo edits in the current session. Edits are saved in **Take Edit.json** and applied during preview and new exports.

To export a take, click **Export…** and choose the available audio stems or practice mix. Choose 16- or 24-bit WAV or FLAC, 32-bit float WAV, or MP3 with an FFmpeg build that includes `libmp3lame`. Recorder shows progress while writing the new subfolder. **Cancel export** removes any partial export files and keeps the source take. WAV and FLAC retain the capture sample rate and channel count. Choose WAV if the FLAC encoder reports an unsupported sample rate. Use **Export… → Show last export** to open the new folder.

## Arrange and overdub a song

Open **Recorder** and choose **New project** or **Open project** to arm inputs, import backing audio, and arrange clips. To use a saved take in your project, open **Takes & Video**, select the take and source, then choose **Add to Arrangement**. The project retains the original recordings and supports mixdown and aligned stems. [Multitrack project guide](RECORDING_PROJECTS.md)

## Record a performance video

Open **Recorder** and click **Takes & Video** to use the performance timeline for audio and video capture. **Arrangement** returns to your project. The camera controls and live preview are available on both timelines.

In the standalone Recorder, click the **Video** icon, select your webcam, then choose **Processed guitar** or **Practice mix** for the video soundtrack. Practice mix includes the backing track at your monitor levels and also saves the mix as a WAV.

Use **Video → Camera microphone** to select a microphone exposed alongside the webcam. It starts off. Recorder keeps the microphone in the camera source and saves a separate **Camera Microphone.wav** aligned to the take without adding it to the MP4 soundtrack. If the microphone fails to open, Recorder retries with the camera alone. When there is readable audio in the source, **Recover camera microphone stem** can regenerate the WAV. New processed guitar soundtracks already align with the input. Video export still applies the saved delay for older takes. Use the timeline's video delay adjustment to correct a measured offset.

Install FFmpeg with `libx264`, AAC, and the camera input for your OS. Recorder uses Video4Linux2 on Linux, AVFoundation on macOS, and DirectShow on Windows. Make FFmpeg available on the app's `PATH`. On macOS, Recorder also checks common Homebrew and MacPorts locations. Allow camera access when your OS prompts for it. [FFmpeg input devices](https://ffmpeg.org/ffmpeg-devices.html)

**Camera preview** opens beside the timeline when video is on. Drag the divider to resize it or choose **Fullscreen** to fill the Recorder workspace. Press **Esc** or select **Exit fullscreen** to return to the timeline. **Hide preview** frees timeline space while the current video capture continues. Choose **Camera capture format** for modes reported by the device. Recorder prefers 1080p at 30 fps, then 720p at 30 fps, when advertised. **Compatible mode** uses the default input and caps the encoded picture at 720p. Use **Video framing** for a centered landscape, portrait, or square crop. **Mirror preview** affects the live view and is restored when you reopen the app. The preview can stay visible during count-in, recording, and pause. Choose **Video off** or leave Recorder to release the camera between takes.

Click **Record** and wait for the camera to open. The existing count-in, pause, resume, and stop controls also apply to the video. The camera stays active until you stop. The exported video omits the count-in and paused intervals. After **Stop**, Recorder shows export progress as it saves `Performance.mp4` beside the guitar WAVs. Use **Take files → Show take files** or **Open saved video** in the Video menu to find it.

**Cancel video** stops the export and keeps the saved WAVs, `Camera Source.mkv`, and `Video Timeline.json`. Select the take in **Saved takes** and choose **Retry video export** from the Video menu. The source camera file includes everything the camera captured while it was active. Keep the source and timing files with the take to retry the export later. Camera interruptions may leave partial footage in the take folder. Recorder reports the failure and saves any complete WAVs it can finalize.

Choose **Video → Play saved video in Recorder** to review the take alongside its audio and timeline. **Export… → Performance video** offers original-quality MP4, social presets, and custom output size, frame rate, quality, audio sample rate, and AAC bitrate. Custom and preset delivery try hardware H.264 when supported and fall back to software. Delivery settings resize or crop the saved footage. **Custom video** opens with the last successful resized export settings for that take, including settings used by a social preset. Keep **Video Export.json** when moving the take to another library.

## Reamp a saved take

Set up the amp, cabinet, and effects in the rig, then open **Recorder** and select the take. Click **Reamp…** and choose **Render through current rig** when that option appears. Recorder snapshots the current rig and tempo when you start the reamp, then runs the saved Dry DI through that snapshot in the background. The render contains only the guitar through the rig.

New takes save **Rig.ct** with the rig settings at the time you press **Record**. Choose **Reamp… → Restore rig saved with take** to bring those settings back into the studio. This also opens **Rig.cyfrin** snapshots from older takes. Keep any custom amp captures and impulse responses available at their original paths.

Control, routing, tempo, and external asset changes made during a take are saved in **Rig Automation.json**. Choose **Render with recorded rig changes** to replay them, including Live preset tail decisions. Restore the starting rig first to use the original chain and its assets. Keep referenced model and impulse-response files available. If recorded changes alter the rig's DSP latency, the reamp aligns each interval to the DI and reports the adjustment.

Each render gets its own subfolder with a stereo 24-bit **Reamped.wav** at the take’s sample rate. It aligns to the Dry DI and includes at least four seconds for delays and reverbs. Longer tails continue until both channels stay below −90 dBFS for three seconds. Recorder warns if the tail reaches 90 seconds. Reamping supports takes recorded from 22.05 to 192 kHz. Use **Export… → Show last reamp** to open the render folder and bring the WAV into a DAW.

Choose **Reamped 1**, **Reamped 2**, or another version in the playback selector and click **Play**. The lower waveform shows the selected version, including its tail. Switch to **Dry DI** or **Processed** to compare it with the original stems. Recorder remembers links to new renders with each take, including renders saved in another folder.

Recorder finds older renders saved beside their take folder automatically. For older or moved renders elsewhere, choose **Locate reamp…** in the playback selector and select the reamped WAV for the current take. Keep the **Reamp links** folder with the take when copying the recording library. Use **Refresh** after moving or removing a linked file.

To use a new guitar tone in a saved performance video, select the reamp in the playback selector and choose **Export video with selected reamp** from the Video menu. When backing or microphone stems are available, the menu can include them in the new soundtrack. Recorder creates a new MP4 using the saved timeline trim, fades, track gains, and sync adjustment. The reamp follows the Processed track's gain. The original video and WAVs remain available.

## Practice with a backing track

Open **Practice** in the standalone toolbar. Select **Import track** and choose a mono or stereo MP3, WAV, AIFF, FLAC, or Ogg Vorbis file. Click **Play** or **Pause** to control playback. **Stop** returns to the start. Click the waveform or drag the playhead to jump to a section.

Drag across the waveform to select and enable a loop. You can also seek to the start of the section and click **Set A**, then seek to the end and click **Set B**. A loop needs at least 50 ms. **Loop** toggles repeat and keeps the marks. **Clear** removes them. While looping, **Stop** returns to A and seeking stays within the marked section.

In Practice, open **Playback → Speed**, or use **Playback options → Speed** in Recorder’s backing player to choose 50%–150% playback. Use **Playback → Transpose** in Practice to shift the key by up to 12 semitones in either direction at the selected speed. Turn on **Keep pitch** to make that shift relative to the original key at any speed. With **Keep pitch** off, Transpose adds to the pitch change from Speed. The waveform, playhead, and A/B markers use the original file times. Choose the speed and pitch settings before starting a linked take.

Use **Backing track** and **Guitar** to balance what you hear. The guitar slider applies while the backing track plays. You can close the Practice panel and keep playing while you adjust your rig. If you record from the Recorder panel, the saved WAV pair contains the guitar. Backing track playback remains in the monitor mix.

## Save and reopen a Practice session

In **Practice**, choose **Session → Save session** after importing a backing track. The `.cyfrinpractice` file saves the backing track location, playhead, A/B markers and loop state, speed, **Keep pitch**, transposition, and the backing and guitar monitor levels. To reopen it, choose **Session → Open session**. Playback stays paused at the saved position until you press **Play**. Recorder’s backing panel uses the restored settings too.

Keep the backing audio with the session. If they are inside the same project folder, move that folder together to preserve the relative path to the audio.

If the backing audio has moved, open the session and click **Locate backing track**. Choose the audio at its new location. Practice restores the session’s saved settings and pauses at the saved cue. Choose **Session → Save session** to store the new link. If the selected file is unreadable or too short for the saved cue or loop, choose another file.

## Practice with the metronome

Click **Metronome** at the top of **Practice** to start a four-beat count with the first beat accented. Enter a tempo from 30 to 320 BPM, or click **Tap** on consecutive quarter notes. The metronome and tempo-synced delays share the standalone BPM. Use **Click level** to set the click volume or mute it at −60 dB while keeping the beat indicators visible.

The metronome runs with or without a backing track and continues when you switch to the rig or Recorder. The click stays in the monitor mix. Auditioning a saved take pauses the click.

## Use the performance looper

Open **Looper** in the standalone toolbar. Click **Record**, play through your rig, then click **Play** to finish the capture and repeat it. **Stop** keeps the loop for replay, including when you stop during recording. Click **Looper settings → Clear loop** to discard it and start another. Capture is limited to 30 seconds and starts playing automatically when it reaches its limit.

For a whole-bar loop, set the BPM in **Practice** and enable **Looper settings → Bar quantize** before pressing **Record**. Recording begins immediately and counts four beats per bar from that point. Press **Play** while recording to queue playback at the next bar end. **Stop** ends capture immediately. With quantization enabled, the recording limit is the last full bar within 30 seconds.

Enable **Looper settings → Tempo sync** to have a whole-bar loop follow changes to the **Practice** BPM without resetting its playhead. Pitch follows playback speed. Overdub at the captured tempo or turn off **Tempo sync** to layer guitar at the recorded speed. A tempo change during an overdub takes effect when the pass ends.

While the loop plays, click **Overdub** and play another part. Recording continues across loop repeats until you click **Overdub** again or press **Stop**. **Undo** removes that whole pass, and **Redo** restores it. Both work while stopped or playing and preserve the playhead. Undo during an active overdub also ends that pass. Starting another overdub replaces the previous pass in the undo history.

Use **Loop level** to balance the loop against your live guitar. At −60 dB the loop is muted and its playhead keeps moving. Double-click the slider to return to 0 dB. The level applies to playback and **Save practice mix**. The loop and overdubs retain their recorded levels.

Click **Export WAV** during playback or after stopping, then choose a filename. The stereo 24-bit WAV contains one loop cycle with its current overdubs, the recorded level and speed, and short seam fades. Finish an active overdub before exporting it.

The loop preserves the rig tone you recorded and plays alongside your live guitar. You can close the Looper panel and adjust the rig while it plays. The Dry DI and Processed stems capture the live guitar. Auditioning a saved take stops the loop and keeps it available for replay.

Loops are held in memory. Reconnecting the device at the same sample rate keeps the loop. Changing the sample rate or closing the app clears it. Loop level, bar quantization, and tempo sync are restored when you reopen the app.

### Control the Looper with a MIDI footswitch

Enable your controller under **Options → Audio/MIDI Settings → Active MIDI inputs**. In **Looper**, open **Looper settings → MIDI footswitch** and choose **Enable MIDI footswitches**. This setting lasts for the current app session, and the controls work with the Looper panel closed.

To use the default assignments, send a MIDI Control Change value of 127 on press and 0 on release, on any MIDI channel. The app responds to values 64–127.

| MIDI CC | Looper action |
| --- | --- |
| 80 | Record when empty, start playback from a recording or stopped loop, or start and finish an overdub during playback. Bar quantization and Tempo sync use the same rules as the on-screen buttons. |
| 81 | Stop and keep the loop. |
| 82 | Undo the last overdub. |
| 83 | Redo the last undone overdub. |

To assign your own switch, open **Looper settings → MIDI footswitch**, choose **Learn** for the action, then press the switch. The app learns a CC press or a Note On and remembers its MIDI channel. The learning press only assigns the switch. Press it again to run the action. Assigning a switch already in use moves it to the selected action. CC 102 stays assigned to rig bypass.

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

In the **Presets** header, open **⋯ → MIDI preset assignments → Assign preset file**. Choose a program from 24–127, then select a saved `.ct` or `.cyfrin` file. For example, assign Sweet Child Lead to program 24 and send 24 from the controller, or 25 if the controller starts its numbering at 1. Assigning a file leaves the current rig active. Send the program or choose **Recall assigned preset** to load it. [Sweet Child Lead preset file](../assets/presets/Sweet%20Child%20Lead.ct)

Choose the same program to replace its assignment, or use **Clear assignment** to remove it. The standalone app saves the file paths on exit and reads the current version of each file at recall. If an assigned file moves or becomes unreadable, the current rig keeps playing and the menu shows the failed program. Assign its new path to restore recall.

### Play from the Live workspace

Click **Live** in the standalone toolbar. Select a factory preset or a saved preset with a MIDI assignment from the large list. **Previous** and **Next** step through that same list. Program Change updates the active preset and shows its installed effects in chain order.

Click an effect footswitch to toggle it. Its indicator and status show whether it is on, off, or automatically bypassed. Right-click a footswitch or press **Shift+F10** on it to learn a MIDI switch or assign expression to Cinder or Headland. **Rig bypass** sends the dry signal through the monitor. **Mute output** silences the monitor while loops, playback and recording keep running. The toolbar shows **Muted** until you reopen Live and unmute.

Use **Tap tempo** to update the rig BPM. Open **Tuner** to tune from the dry input, including while the monitor is muted.

### Arrange Live setlists

In **Live**, choose **Manage → New setlist…** and enter a name. Open **Manage** again to add factory presets or saved `.ct` or `.cyfrin` files. Use **…** on a row to move or remove that entry. You can repeat a rig at different points in the set. **Manage** also lets you rename or delete a list.

Use **… → Edit song and section…** to label a row, for example **Night Drive** and **Chorus**. Either field can be blank. The labels appear on the row and above the rig name when that cue is active. Editing labels keeps the current rig and your place in the setlist.

Choose a setlist from the dropdown above the preset cards. Click a card to load it, or click **Next** to start at the first entry. **Previous** and **Next** stop at the ends. A missing or unreadable file leaves the current rig playing. Click another card to carry on.

Live prepares assets for **Next** in the background, including built-in cabinets and the cabinet IRs, NAM captures, and convolution reverb IRs referenced by saved rigs. **Assets ready** appears under **Next** when preparation finishes. You can switch at any time. If the assets are still preparing or a file has changed, the regular loader handles the recall.

Cyfrin saves the list order and selected setlist across restarts. Opening a list leaves the current rig playing. Choose **MIDI presets** to return to the factory and MIDI-assigned list. MIDI Program Change still recalls its assigned rig when a setlist is open.

### Step through a setlist with MIDI

Right-click **Previous** or **Next** in Live, or focus the button and press **Shift+F10**. Choose **Learn MIDI switch**, then press the footswitch you want to assign. Cyfrin learns the CC or note and its MIDI channel. The learning press leaves the current rig active.

The learned switches follow the same order and stop at the same ends as the on-screen buttons. They work while Live is open, and Cyfrin saves them when you quit. Use the button menu to remove an assignment or cancel learning.

### Choose how Live preset recalls handle tails

Open **Live settings → Preset transitions**. **Keep matching tails** lets a compatible delay or reverb continue when its routing and controls match. Synced delays also need the same tempo. A bypassed destination effect can finish its tail while new notes pass dry. Stonefield can also finish its old decay after a compatible recall loads a different IR.

On a Live recall, the last one or two consecutive compatible delays or reverbs, including Stonefield, can ring for up to four seconds if the new preset removes them. This works at the end of a serial rack, under **After join**, or at the end of **Branch A** or **Branch B**. Both branches can ring together using their outgoing level, pan, mute, Blend, and ABY settings.

At the end of a serial rack or after a parallel join, a recall can remove up to two compatible delays or reverbs and retain up to two, including Atrium and Stonefield. Keep the retained effects in their original relative order at the end of the incoming rack. For Stonefield, keep the same IR in both presets. In a parallel rig, this also works when both branches stay in the rack.

A retained delay or reverb ahead of a removed one drains on a separate voice. Matching stages after the last removal receive both the old repeats and the new notes. For example, if you keep a delay and a plate but remove the room reverb between them, the outgoing delay still feeds that room reverb. Its decay joins new notes at the retained plate. New notes reach the plate through a fresh delay.

An unchanged **Vector** parametric EQ can color the old tail and the new notes together. Keep Vector in the same relative order after the removed delays or reverbs, at the end of the serial rack or in **After join**. Keep its Frequency, Gain, Q, and bypass state the same in both presets. If those EQ settings change, the old tail stops.

Another preset recall ends a detached rack return. An unsupported effect after the join clears the branch tail during the routing fade. Changes to a retained effect's settings or bypass state clear it too. When old repeats feed the incoming effects, their downstream latency must also match.

Choose **Clear tails** to clear existing delay and reverb history on each Live preset recall. The setting also applies to MIDI preset recalls while Live is open and is saved when you quit. Scene recalls and individual footswitches keep their usual behavior.

### Switch effect combinations with Live scenes

Set the rig's effect footswitches, then click **Store A**, **Store B**, **Store C**, or **Store D**. Click a stored scene to recall its switches. Use the scene's right-click menu or **Shift+F10** to replace it with the current switches or clear it.

A scene applies to the captured effects that are still installed. The rig, knob settings, and setlist cue stay in place. The active scene highlight clears if you change one of its captured switches.

To recall a scene with a MIDI footswitch, right-click its slot or press **Shift+F10** while it has focus. Choose **Learn MIDI switch** and press the footswitch once. The learning press only assigns the control. Further presses recall that slot in the current rig while Live is open. Empty slots ignore MIDI presses. The A–D assignments apply across rigs and are saved when you quit. Remove an assignment from the same menu.

Use **Save rig…** or **Export preset** in Studio to keep the scene bank with the rig. To use those scenes in a setlist, add the saved rig to it.

## Tune your guitar

In the standalone app, click the tuning fork icon in the footer. Hover over it to see **Chromatic tuner**. The panel opens above the footer and stays available as you switch workspaces. Click the icon again to close it. **Practice** and **Live** also have their own tuner buttons.

Play one open string at a time and let the reading settle. The display shows the nearest chromatic note, its frequency, and how many cents flat or sharp it is. The center turns green within three cents of the note. The panel shows the A4 = 440 Hz reference. Standard guitar tuning from the lowest string to the highest is E2, A2, D3, G3, B3, E4.

The tuner reads the first active input before the rig. You can keep hearing your rig and any backing track while you tune, or mute the monitor from Live. Analysis stops when the last tuner panel closes.

## Shape the tone

Browse **Gear** by category. Choose **Pedals** and open **All pedal types** to filter by Dynamics, Distortion, EQ, Delay, Reverb, or Modulation. Select a card marked **+ Add to chain** to append that device and open its hardware controls. Select an installed card or a signal-chain tile to open its controls. **Ember** changes the amount, color and level of distortion. Click its metal footswitch or **Enabled** to bypass it. The circuit amps provide Gain, Bass, Mid, Treble, Presence, Sag, and Master controls. The **Cabinet** panel beneath the device displays the active impulse response and offers low cut, high cut and cabinet bypass.

Drag or scroll a knob. Double-click a knob to reset it. Choose **Parameters** in the selected amp or pedal header for labeled controls with keyboard adjustment and numeric entry. The toggle stays on as you switch devices. **Bypass** routes around the whole rig while retaining the same processing latency. **Protection** applies a soft ceiling at the processed output.

Open **⋯ → Export preset…** in the **Presets** header to save a `.ct` file. **Import preset…** in the same menu opens both `.ct` and older `.cyfrin` files. Keep existing files at their saved paths so favorites, setlists, and MIDI assignments can continue to recall them. A DAW also saves the rig in its session.

### Artist song presets

Open **Presets → Factory** and choose **Joe Satriani**, **Slash**, or **Steve Vai** from the **Artist** menu. Use **Search presets** to narrow that artist's songs by title or part. Choose **All presets** to browse the full Factory list again. Each preset uses Cyfrin Tone's built-in gear to approximate a specific part of the original recording.

Reselect a song in **Factory** to load its current voicing. A saved User preset or restored session recalls the settings it saved. The artist guide lists the target sections, suggested pickups, input calibration, and the A/B wah scenes for **Sweet Child O' Mine**. [Artist preset guide](ARTIST_PRESET_GUIDE.md) · [Recording research](ARTIST_TONE_RESEARCH.md)

The separate **Sweet Child Lead** file shares the Factory preset's drive and plate settings and pairs Loxley 90 with Foundry 4×12 and the angled Coil D1 mic. [Sweet Child Lead preset file](../assets/presets/Sweet%20Child%20Lead.ct)

### Control volume with Headland

Find **Headland** under **Gear → Pedals → Dynamics**. Drag its treadle up or down to set **Position**. It starts at 100%, which passes the stereo signal at unity gain. 0% mutes the signal smoothly.

Place Headland before distortion or the amp to change how hard you drive it. Place it before a delay or reverb to fade the guitar while existing repeats and tails ring out. Move it after those effects to fade them along with the guitar.

In the standalone app, right-click **Headland** in the signal chain and choose **MIDI expression → Learn MIDI expression**. Move your expression pedal to assign its CC and channel. Each Headland slot can have its own assignment. Linux saves the assignments when you quit.

### Breakline downward expander

Find **Breakline** under **Gear → Pedals → Dynamics**. It reduces the level of quiet signals below **Threshold**. Start with **Threshold** −48 dB, **Ratio** 2:1, and **Range** 15 dB. Raise Threshold to act on louder signals or lower Range to preserve more of quiet note tails. **Attack** sets how quickly an incoming note restores full level. **Release** sets how gradually attenuation returns as the note decays. The gain-reduction meter shows how much level the pedal is cutting.

### Stonewall peak limiter

Find **Stonewall** under **Gear → Pedals → Dynamics**. **Drive** raises the level going into the limiter. **Ceiling** sets the maximum sample peak at the pedal's output. **Release** sets how quickly the pedal restores gain after a peak. Start with 0 dB Drive, −3 dBFS Ceiling, and 80 ms Release. The gain-reduction meter shows how much attenuation the limiter is applying to both channels.

Place Stonewall late in the chain to catch peaks produced by earlier effects. Its ceiling applies at that point in the chain. Later effects and the output gain can increase the level again.

### Liftline clean boost

Find **Liftline** under **Gear → Pedals → Dynamics**. **Boost** adds 0–24 dB of gain equally to both channels. Put it before an amp or drive to push that stage harder, or after those stages to raise the level at that point in the chain. Start with the default +6 dB and watch the output meter.

### Seaglass analog-style chorus

Find **Seaglass** under **Gear → Pedals → Modulation**. **Rate** sets the sweep speed and **Depth** sets the delay excursion. **Tone** changes the brightness of the delayed voice, and **Mix** blends it with the dry signal. Start at 0.80 Hz Rate, 55% Depth, 45% Tone, and 42% Mix for a slow, warm chorus. At 100% Mix, the moving delay gives a vibrato sound.

### Halocline dimension chorus

Find **Halocline** under **Gear → Pedals → Modulation**. Two short delays sweep in opposite directions at a fixed 0.48 Hz. **Depth** controls the amount of motion, and **Width** changes the stereo spread of the delayed voices. **Mix** brings up those voices while keeping the dry sound audible. Start with Depth at 60%, Width at 85%, and Mix at 80%. For a stereo rig, place Halocline after the cabinet and listen on headphones or two speakers.

### Nullwake through-zero flanger

Find **Nullwake** under **Gear → Pedals → Modulation**. **Rate** sets the sweep speed, **Depth** sets how far the inverted voice moves on either side of the dry reference, and **Width** sets the stereo phase spread. **Mix** is strongest at 50%, where the two voices cancel as they cross. Start with Rate at 0.28 Hz, Depth at 85%, Width at 30%, and Mix at 50%. Set Width to 0% for both channels to cross together.

Each Nullwake slot in the rig adds about 2 ms of compensated processing delay. The footswitch keeps that timing through bypass. Removing the slot releases its delay.

### Facet multi-stage phaser

Find **Facet** under **Gear → Pedals → Modulation**. Turn **Stages** to select six, eight, or twelve all-pass stages. At equal Mix with Regen at zero, those settings create three, four, or six notches. **Rate** sets how fast the notches sweep, **Depth** sets how far they move, and **Width** offsets the sweep between the two channels. **Regen** feeds the phased signal back with either polarity, changing which parts of the sweep stand out. Start with eight stages and 50% Mix for an even blend of the phased and dry signals.

### Phosphor optical compressor

Find Phosphor under **Gear → Pedals → Dynamics**. Start with **Threshold** −22 dB, **Attack** 10 ms, **Mix** 85%, and **Makeup** +3.5 dB. Lower Threshold for more compression. A slower Attack lets more of the initial pick through, and lowering Mix blends more of the dry signal back in. The **GR** meter shows how much the compressed path is attenuated before Mix and Makeup.

### Latch FET compressor

Find Latch under **Gear → Pedals → Dynamics**. Start with **Threshold** −20 dB, **Ratio** 4:1, **Attack** 0.35 ms, **Release** 95 ms, **Mix** 80%, and **Makeup** +3 dB. Shorten Attack to tame pick spikes or lengthen it to let more of the attack through. Release sets how soon the gain recovers between notes. Use the **GR** meter to set the amount of compression and Makeup to match bypassed volume.

### Longleaf guitar sustainer

Find Longleaf under **Gear → Pedals → Dynamics**. Start with **Sustain** 55%, **Bloom** 95 ms, **Floor** −66 dB, and **Level** 0 dB. Turn up Sustain to lift the tail of a note. Shorten Bloom to bring that lift in sooner. Raise Floor if quiet pickup noise is being boosted, or lower Floor to follow notes as they fade more quietly. The **Boost** meter shows the lift before Level.

### Ember oversampling

Select **Ember** in the signal chain and use **Oversampling** beside **Parameters**. **Standard (4×)** keeps Ember's original voicing. **Eco (2×)** reduces processing cost. **High (8×)** uses more processing to reduce aliasing. Each Ember slot saves its own setting in rig and effect presets. Earlier presets recall Standard. All three modes have the same latency.

### Oversampling on high-gain and fuzz pedals

Select **Redcrest**, **Gravemark**, **Slagline**, **Quill**, **Patina**, or **Halation** in the signal chain and use the quality selector beside **Parameters**. Choose **Standard (4×)** for lower CPU use or **High (8×)** for lower aliasing. Rig and effect presets save each slot independently. Existing Redcrest, Gravemark, Slagline, and Quill presets open at High. Existing Patina and Halation presets open at Standard.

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

### Redvale Drive I and II

Find both pedals under **Gear → Pedals → Distortion**. Drive I pushes the mids into the amp and keeps some of the pick attack at high input levels. Drive II clips sooner, and **Hi Peak** adds presence. Both have **Drive**, **Tone**, and **Level** controls. Load **Redvale Neck Crunch** to hear Drive I into Normal Crunch or **Redvale Low Rhythm** to hear Drive II with Hi Peak into Overdrive.

**Redvale Pedal Crunch** runs Relay into Drive II with **Hi Peak**, then into the Normal channel with **Bright** enabled. **Redvale Plain Clean** uses the Normal channel with a light plate for a simpler clean sound. Find both under **Presets → Factory**.

## Choose an amplifier

Open **Gear → Amps** to choose an amplifier. The catalog changes the selected amp slot and opens its controls. If the rig has no amp, choosing a model adds one. Select an amp tile first to change its model in a dual-amp rig. Each amp slot retains its own model and controls.

Use the quality selector beside **Parameters** for a circuit amp. **Standard (4×)** keeps the original response and is the default for older presets. **Eco (2×)** lowers CPU use. **High (8×)** uses more CPU to reduce aliasing, with the largest benefit depending on the amp, input and sample rate. Switching modes keeps the same latency. Each circuit amp slot saves its own setting in rig and effect presets. The selector is hidden while a NAM capture is loaded.

- **Vesper 50** is voiced for sustained lead tones. Raise **Depth** to add up to 9 dB of low-frequency weight. Its knobs sit in one row below the grille.
- **Harbor 40** is an American vintage clean model that breaks up gently. Lower **Headroom** for earlier power-stage breakup or raise it for more room on hard-picked notes. Its eight controls sit in two straight rows on the right.
- **Sterling 65** is an American black-panel clean model with a mid scoop. Turn **Bright** on for more string attack at low gain. The effect tapers off as Gain rises. Its controls sit in one row above the silver grille.
- **Fieldnote 25** is an American tweed model with a mid-forward voice and soft power-stage compression. Turn **Bias** away from the centre for more asymmetric breakup. Its controls run along the centre of the tweed cabinet.
- **Ironwake 100** is an American modern high-gain amp with two rows of controls. Turn **Tight** on to reduce bass before the gain stages for more defined palm mutes. Raise **Resonance** to reinforce the low end after those stages. **Ironwake Rhythm** starts with Tight on and Ember bypassed.
- **Crownline 30** is a British Class A-inspired amp with a single row of controls. Switch **Chime** on for more high-frequency drive into the preamp. Turn up **Cut** to soften the highs after the power stage. **Crownline Chime** pairs it with the Foundry cabinet and starts with Ember bypassed.
- **Rookwell 45** is a British vintage crunch amp. Turn **Ch. Mix** toward **Normal** for a fuller voicing or toward **Bright** for leaner lows and more high-frequency bite. Switch **Boost** on to drive the shared gain stage harder. **Rookwell Crunch** starts at 42% Bright with Boost and Ember bypassed.
- **Northwick 80** is a British classic rock amp. Switch **Lead** on for extra preamp gain and a tighter low end. Turn up **Damping** to increase low-frequency feedback in the power stage. The valve window follows the amp's Power switch. **Northwick Rock** starts with Lead and Ember bypassed.
- **Loxley 90** is a British hot-rodded lead amp. Turn up **Focus** to push upper mids into the gain stages. Switch **Cascade** on for more compression and sustain. The four valves light when Power is on. **Loxley Lead** starts with Cascade on, Focus at 48%, and Ember bypassed.
- **Redvale 100** has separate Gain and Volume controls for its Normal and Overdrive channels. The **Channel** lever selects Overdrive when engaged. **Bright** and **Crunch** shape the Normal channel. **Presence** shapes the upper frequencies and **Depth** adjusts low-end resonance. **Standby** mutes the amp stage, and **Power** bypasses or enables the amp. **Redvale Default** recalls the dry factory Overdrive tone. **Redvale SLO Lead** pairs Overdrive with **Redvale 4×12**, a gate, quarter-note ping-pong delay, and plate reverb. The cabinet's **Factory mic** is voiced for that lead setup.
- **Juniper 35** is a boutique blues amp voiced for clean notes under a light touch and breakup under a stronger attack. Turn up **Bloom** for more compression and harmonic change after hard-picked notes. Switch **Fat** on to push more low mids into the preamp. **Juniper Blues** starts with Bloom at 58%, Fat on, and Ember bypassed.
- **Orison 55** is a boutique melodic lead amp. Turn up **Sustain** to lift quieter notes and compress harder attacks before the preamp. Switch **Silk** on to soften the highs between gain stages. **Orison Lead** starts with Sustain at 56%, Silk on, and Ember bypassed.
- **Strata 120** is a modern progressive metal amp. Lower **Low Drive** to keep palm-muted notes tighter, or raise it for more low-string saturation. Switch **Contour** on to cut low mids around 360 Hz. **Strata Rhythm** starts with Low Drive at 28%, Contour on, and Ember bypassed.
- **Marlow 80** is a solid-state-inspired jazz clean amp. Turn up **Warmth** to bring out the body of chords and soften the highs. Switch **Pad** on to lower the preamp input by 6 dB for hotter pickups. **Marlow Clean** starts with Warmth at 46%, Pad off, and Ember bypassed.
- **Alder DI** is an acoustic pickup preamp. A fixed 2 dB output trim gives stronger transients more headroom. Saved rigs also use this trim. Turn **Notch** on and sweep **Notch Frequency** from 75 to 800 Hz until the resonant note drops. **Alder Direct** starts with the notch off and both Ember and the guitar cabinet bypassed for full-range output.
- **Trestle 300** is a bass amp. Turn up **Drive Blend** to mix in overdrive on the upper frequencies while retaining the clean low end. Switch **Deep** on for extra weight around 47 Hz. **Trestle Direct** starts with Drive Blend at 34%, Deep on, and both Ember and the guitar cabinet bypassed.

Click the metal **Power** toggle on an amp to enable or bypass that amp slot. The indicator lights when the amp is enabled. **Power** uses the same setting as the on-screen bypass control, including for a loaded NAM capture.

Load **Harbor Clean**, **Sterling Clean**, or **Fieldnote Breakup** to start with the Foundry cabinet and Ember bypassed. **Master** sets the amp output level.

Choosing a model in Gear switches that slot to its circuit amp. Use **Capture** to load a NAM file into the slot. A loaded capture uses its own input and output trims. In a DAW, **Amp Model** selects the first circuit amp and **Amplifier 2 Amp Model** selects its copy.

When a NAM capture is tagged as including a cabinet, the amp shows **Cab included** and a downstream cabinet on that path shows **NAM bypass**. Each branch of a split is handled independently. A cabinet after the branches rejoin only bypasses when both paths contain a cabinet-inclusive capture. Captures without a recognized cabinet tag follow the cabinet’s ordinary enable setting. [NAM file metadata](https://neural-amp-modeler.readthedocs.io/en/latest/model-file.html)

To deliberately use a separate IR after a cabinet-inclusive capture, open the Cabinet panel’s **IR** menu and turn on **Keep cabinet active with NAM**. The setting saves independently for each cabinet slot. The cabinet’s regular enable switch still controls whether it processes audio.

### Browse the NAM library

Select the amp slot you want to use, then open **Capture → Browse NAM library**. Choose **Add captures…** to add one or more compatible `.nam` files. Cyfrin keeps local copies for the standalone app and plug-ins. Adding the same file again keeps its existing library entry and favorite.

Search by capture name, filename, author, or gear. Use the category menu to narrow the results by capture type. Select a capture and choose **Add favorite** to find it under **Favorites**. Favorites persist across sessions.

Choose **Load capture**, or double-click a row, to load the selected file into the amp named at the top of the library. Cyfrin supports mono LSTM and classic mono WaveNet captures through NAM file version 0.5.4. Classic WaveNet supports single-channel conditioning, regular convolutions with up to 16 channels, and gated layers. Cyfrin also supports A2 Standard and Nano WaveNet files in versions 0.6.0 and 0.7.0.

When a version 0.7.0 A2 container includes both models, use **A2 size** beside the capture trims to switch between **Standard** and **Nano**. Newly loaded containers start at Standard. The currently playing model stays active while Cyfrin prepares the other size. Each amp slot saves its choice in rig presets and DAW projects. Recorder includes size changes in the rig timeline for reamping.

Cyfrin plays the capture at its recorded rate and converts the signal when your interface or DAW runs at a different rate. The library shows both rates when conversion is needed. Capture and playback rates from 22.05 to 192 kHz are supported. Conversion adds a small delay that Cyfrin includes in the reported DSP latency.

### Calibrate a NAM capture

Open **Calibration** beside the **Capture input** and **Capture output** trims. The panel shows the full-scale analog levels recorded in the capture’s metadata. Enter the dBu reference that corresponds to 0 dBFS for the signal feeding the capture or for the output scale you want. Enable **Calibrate input** or **Calibrate output** to apply that correction. The panel shows the correction in dB. [NAM calibration metadata](https://neural-amp-modeler.readthedocs.io/en/stable/tutorials/calibration.html)

The manual input and output trims still apply. Each calibration is off by default and saves independently for both amp slots. A capture can provide one or both reference levels. A missing level leaves that side on its manual trim.

### Prepare and train a NAM capture

Open **Capture → Prepare NAM capture**. In **Check WAV files**, select the original NAM v3 signal with **Choose training WAV** and the matching recording with **Choose response WAV**. Export the return from your DAW as a mono 48 kHz WAV with the same start and length as the training signal. **Check WAV pair** reports the return peak, the estimated delay in samples, and any format or sync findings.

In the standalone app, **Record hardware** can capture the return directly on a running 48 kHz device. Choose a dedicated line output and the input receiving the hardware return. Use a reamp box for an instrument input and a suitable speaker or load box on the amplifier. Never connect an amplifier’s speaker output directly to an interface input. Turn off hardware direct monitoring and enable **Mute audio input** and **Mute app playback** in Audio/MIDI Settings. [Reamp routing and load box guidance](https://helpdesk.two-notes.com/portal/en/kb/articles/capture-studio-understanding-reamp-boxes-loadboxes-and-di-units)

With the route confirmed and return gain set low, **Check return** sends a four-second rehearsal at the selected send level. It shows the return peak and the RMS level before and during playback. If the return is weak, check the routing and levels. If it approaches clipping, lower the interface input gain and repeat the check. **Start capture** records the full signal and displays elapsed time and return peak. **Save response WAV** writes the completed return and selects it for checking and training.

If the audio driver reports overruns or underruns during the check or capture, the report warns that the return may contain dropouts. Review **Audio settings → Diagnostics**, then repeat the send before training on the return.

In **Training**, use **Choose Python** to select a local environment with `neural-amp-modeler==0.13.0` and Tk support. Set the epoch count and click **Train model**. Cyfrin trains on the CPU and checks the exported capture against the held-out passage. Once evaluation succeeds, **Play A** auditions the recorded return and **Play B** auditions the model over the same passage at matched levels. Unmute app playback to listen.

Before **Save .nam model**, choose the **Capture type** that matches the equipment in the recorded return. The NAM Library can filter by that type. Choose **Amp + cabinet** or **Pedal + amp + cabinet** when the return includes the cabinet sound. This lets the rig skip another cabinet under its automatic cabinet setting. **Uncategorized** saves the trainer's original export. Use **Capture → Load NAM capture** to load the saved model into an amp slot. [Training setup and verification](../TESTING.md#local-nam-training)

## Play the Melodic Lead reference rig

In **Presets → Factory**, search for **Melodic Lead** and choose the **Instrumental lead** entry. It loads Hush → Relay → Keystone → Orison 55 → Foundry 4×12 → Vector → Afterimage → Silverline.

The preset starts with **Input** at −4 dB, Orison **Gain** at 52%, and **Silk** on. Afterimage uses 325 ms with 24% feedback and 18% mix. Silverline starts at 2.6 s decay, 26 ms pre-delay, and 14% mix. Every stage is editable. Use **Save rig…** to keep your adjustments.

The original dry guitar phrase covers sustained notes, bends, vibrato, and both slow and fast passages. [Dry guitar WAV](../tests/fixtures/audio/reference-di.wav) · [Render and comparison commands](../TESTING.md#melodic-lead-reference-verification)

The listening comparison generates level-matched WAVs for Orison Lead, Melodic Lead, and Melodic Lead with delay and plate bypassed. You can compare the factory Relay **Threshold** with −30 dB at the factory input or with 6 dB more input trim. [Listening comparison and cue times](../TESTING.md#melodic-lead-listening-comparison) · [Sustain comparison](../TESTING.md#melodic-lead-sustain-check) · [Hotter input comparison](../TESTING.md#melodic-lead-input-trim-check)

### Compare live sustain

Search **Melodic Lead** in **Presets → Factory** to find both rigs. **Melodic Lead** sets Relay **Threshold** to −23 dB. **Melodic Lead Sustain** sets it to −30 dB and uses the same amp, cabinet, and other settings. Play the same held note and fast phrase on each preset. Repeat with a different pickup to hear how it responds.

For footswitch control, add both presets to the same Live setlist and step between them with **Previous** and **Next**. Those buttons also support MIDI Learn. [Setlist setup](#arrange-live-setlists) · [MIDI setup](#step-through-a-setlist-with-midi)

## Analyze a reference passage

Click **Tone Match** in the Studio footer. Use **Import audio** under **Reference** for an isolated guitar recording and under **Dry DI** for an unprocessed recording. Both panels accept mono or stereo WAV and MP3 at 22.05 kHz or higher, up to 192 kHz for WAV. Each file opens with a waveform and an analysis of its first 60 seconds, or the whole file if it is shorter. Enter **Start (s)** and **End (s)**, then click **Analyze** to inspect a different passage up to 60 seconds long. The reports show levels, band energy, overtones when available, and stereo readings for stereo files. **Back to Studio** keeps the files and ranges available while the editor is open.

The same analyzer is available offline from the command line with WAV files. The range is given in seconds and can cover up to 60 seconds. Omit the range to analyze a shorter file from start to end.

```sh
cmake --preset core
cmake --build --preset core --target cyfrin-render
build/core/cyfrin-render --analyze-reference reference.wav --range 1 2.5
```

The report shows peak and RMS level, crest factor, the spread between quiet and loud active windows, and the share of energy in each frequency band. Stereo files also report channel correlation and the share of energy in the difference signal. Use a passage with the playing you want to compare. For a mixed recording, the analysis describes the whole selected mix.

For isolated single notes, the report shows how many analysis windows had a dominant pitch and measures even and odd overtones relative to the fundamental. During calibration, the dry DI provides a baseline for the overtone change on shared notes. This measures a possible effect of saturation along with contributions from the instrument, EQ, cabinet, and recording. Chords and noisy passages may yield too few pitched windows for this comparison.

### Calibrate the current rig in Studio

Analyze the same phrase in both Tone Match panels and click **Calibrate rig**. Studio renders the dry passage through a snapshot of the current rig. It shows progress and offers **Cancel** during the search.

Review the current and suggested values alongside the spectral error and rendered RMS. **Apply changes** updates the listed controls in the active rig. The search can adjust Bass, Middle, and Treble on an enabled primary circuit amp and Output for the full rig. With a NAM capture on the primary amp, or when that amp is absent or bypassed, the search covers Output. Run calibration again if you change the rig before applying the suggestions.

Use **Play A** to hear the current rig and **Play B** to hear the suggested settings on the same dry passage. The first click prepares both clips at equal loudness and includes four seconds for delay and reverb to decay. Switching while a clip is playing keeps your place in the phrase. **Stop** returns to live monitoring and the next play starts from the beginning. Playback also stops when you leave Tone Match. In a plug-in host, the track must be processing audio for you to hear the preview.

After applying the changes, use **Back to Studio → Presets → User → Save rig…** to keep the result as a `.ct` preset.

### Rank amp and cabinet pairs in Studio

Load and analyze the reference and dry passages, then click **Rank amp and cab**. The active chain needs an enabled primary circuit amp and modeled cabinet. The search holds the settings and the rest of the rack fixed. It keeps your current microphone setup when testing the starting cabinet and uses the factory mic on other cabinets.

Select one of the five closest tested pairs. The review shows their spectral errors and the starting rig's score when available. **Play A** plays the starting rig and **Play B** plays the selected pair at matched loudness. **Apply amp and cab** updates the pair after checking that the rig still matches the starting snapshot. You can then run **Calibrate rig** to tune EQ and Output for the selected hardware.

### Calibrate a preset with dry guitar

Pair an isolated reference with a dry guitar WAV of the same phrase. Choose a starting rig from `cyfrin-render --presets`. Use `--range` for the reference and `--di-range` for the dry guitar when the phrase starts at different times. Both ranges use seconds and support up to 60 seconds each.

```sh
build/core/cyfrin-render --calibrate reference.wav dry.wav melodic-lead --range 1 3.5 --di-range 2 4.5
```

Calibration renders up to 14 trials locally. It compares the rig's frequency-band energy and RMS level with the reference, then reports accepted changes to the amplifier's Bass, Middle, and Treble and the rig's Output. The result depends on the starting rig, guitar, and playing. Apply the suggested values in Studio or copy the printed `--set` options into `cyfrin-render --render`. Press **Ctrl+C** to cancel.

For a delay timing estimate, use the dry DI from the same take as the reference. Start the two selected ranges within about 25 ms of the same point in the performance and include at least one second of audio with distinct attacks. The report gives the strongest resolved repeat in milliseconds for each channel. It searches from 50 to 2,000 ms when the selected ranges contain enough audio to observe the repeat. Use the estimate as a starting point for the pedal's Time control. Heavily modulated, weak, or diffuse repeats may be unresolved.

For a reverb decay estimate, use the same take and select a passage where the dry guitar stops. Leave at least 120 ms of quiet at the end of `--di-range` and include the entire fading tail in `--range`. The reference range can extend beyond the dry range. The command fits a 20 dB drop above the noise floor and reports the estimated time for a 60 dB drop. Use the measured decay as a starting point for the pedal's Decay control. Strong delay repeats leave the reverb estimate unresolved.

Add `--ab-dir` with a new directory name to export a level-matched listening comparison.

```sh
build/core/cyfrin-render --calibrate reference.wav dry.wav melodic-lead --range 1 3.5 --di-range 2 4.5 --ab-dir lead-comparison
```

Play `A-before.wav` and `B-calibrated.wav` from the new folder at the same player volume. Both clips use the selected dry phrase and include four seconds for delay and reverb to decay. The command targets −23 LUFS over the phrase and lowers both clips together when a peak in either clip needs more headroom. Comparison gain is applied only to the exported files.

### Rank amp and cabinet combinations

Add `--rank-rigs` to compare the built-in circuit amps and modeled cabinet IRs. Choose a starting preset with both stages enabled.

```sh
build/core/cyfrin-render --calibrate reference.wav dry.wav melodic-lead --range 1 3.5 --di-range 2 4.5 --rank-rigs --ab-dir lead-rig-comparison
```

The search compares every amp with the starting cabinet, tests other cabinets with the three closest amps, then rechecks all amps if a different cabinet ranks first. It uses up to 48 renders with the same control settings and effects chain. Lower spectral error means the rendered frequency balance is closer to the reference. Pairs within 0.15 dB of their group's best spectral match can be reordered by overtone similarity when every pair in the group has enough shared pitched material.

The report shows the top five pairs and calibrates the best one. Select the named amp and cabinet in Studio and apply the suggested settings, or copy the printed `--cabinet` and `--set` options into `cyfrin-render --render`. With `--ab-dir`, clip A uses the original rig and clip B uses the calibrated winner.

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

Select any factory cabinet in Gear. Open **Factory mic** in the Cabinet header and choose a microphone and starting position. Drag the capsule sideways and release to hear the new position. Choose **Factory mic** to restore the cabinet’s original response. Imported WAVs use the response in the file.

| Microphone | Starting positions |
| --- | --- |
| Coil D1 | Angled and on-axis at 8.5 cm, or on-axis and cone edge at 25 cm. Use **Distance** to switch. |
| Weft R1 ribbon | Angled and on-axis at 18 cm. Its figure-eight response includes a reflection arriving behind the mic. |
| Folio C1 condenser | Angled and on-axis at 18 cm. The cardioid condenser has a brighter upper range. |
| Room 41 omni | Off-center and centered room positions, 1.10 m from the baffle. Both include modeled room reflections. |

Click **Position** for exact values. **Offset** moves the capsule up to 10 cm either side of its starting point. **Distance** sets the gap from the baffle in 1 mm steps, from 5 to 35 cm for close mics and 75 to 150 cm for Room 41. **Aim offset** turns a directional mic up to 35° either way from its starting aim. Click **Apply** to audition the new position. **Reset**, then **Apply**, restores that mic's starting geometry. Room 41 is omnidirectional and has offset and distance controls.

To blend two microphones, choose the first mic and click **Add second mic**. **Mic Blend** sets the balance from 0% for the first mic to 100% for the second. Choose **Mic 1** or **Mic 2** to position one when the capsules overlap. Each cabinet slot recalls its own mic positions and blend. Choose **Off** in the second mic menu to return to one mic. Both cut filters shape the combined sound.

Click **Ø** next to the second mic selector to invert that mic's polarity. The button lights up when polarity is inverted. With both mics mixed in, the switch changes where their signals reinforce or cancel.

Use **Mic Delay** to shift the timing between the two mics by up to 5 ms. Positive values delay **Mic 2**, negative values delay **Mic 1**, and zero aligns their first arrivals. Type a value below the knob for finer adjustment. Double-click the knob to return to zero.

Each cabinet slot saves its mic choices, fine positions, blend, polarity, and delay. Recorder preserves placement changes for reamping. You can automate **Mic Blend**, **Invert Second Mic**, and **Mic Delay** independently for both cabinet slots in a DAW. Loading a factory preset uses its factory voicing.

### Add cabinet room ambience

With a factory cabinet selected, turn **Room** up beside **Low cut** and **High cut**. It adds modeled Room 41 reflections while keeping your selected microphone blend. Start around **30%** for a subtle room. **0%** gives the original cabinet sound, and both cut filters, Level, and Pan shape the combined output.

Each cabinet slot has its own automatable **Room** setting, saved with the rig or cabinet effect preset. Earlier rigs open at **0%**. Imported IRs use the room sound already in the WAV, and the modeled Room control is hidden.

## Edit the signal chain

The signal chain displays the hardware on a shared board below the amp and cabinet controls. A thin line traces the signal from input to output, with junctions marking the split and merge points of an A/B route. The board grows taller as the window gains space, and longer chains scroll sideways to reach their input and output ends.

Click **Add effect** and choose a category to append a module. Right-click a tile, or focus it and press **Shift+F10**, to insert before or after it, replace it, remove it, move it one step or toggle bypass. The insert and replace menus use the same categories. Drag a tile onto another tile to move it to that position.

Choose **Duplicate** on a pedal, amp or cabinet to place a second instance immediately after the original. The copy starts with the original's settings, bypass state and any imported asset. It has its own controls and DAW automation parameters. Scroll horizontally to see longer chains.

Selecting a module opens its hardware controls. Other new insertions and replacements start enabled. Removed modules retain their settings, and bypassed modules stay in the chain. **Undo** and **Redo** cover the most recent 32 routing edits. Presets and DAW sessions save module membership, order and settings. Older sessions retain their original automation mappings.

Bypass a delay or reverb pedal to let its tail decay while new notes pass dry. Removing the pedal with a regular chain edit clears its tail. Live preset recall uses the tail policy selected in Live. The effect setting and footswitch use the same bypass behavior.

### Use Tidelight stereo chorus

Choose **Tidelight** in **Gear → Pedals** or in **Add effect**. **Rate** sets the modulation speed in hertz, **Depth** sets how far the delays sweep, **Width** spreads the left and right modulation phases, and **Mix** blends the chorus with the dry signal. At 0% Width, the channels modulate together. At 100% Mix, you hear only the modulated signal. Click the pedal's footswitch to bypass it.

### Use Redvale Chorus

Choose **Redvale Chorus** in **Gear → Pedals → Modulation**. **Delay** sets the center in milliseconds, and **Depth** sets how far the two taps move to either side of it. **Wide** scales the nominal 0–3 ms **Depth** range to 0–7.3 ms. The earliest tap stays at least 1 ms behind the input. Ambient Clean and Clean Dot8 enable Wide. **Rate** controls the sweep speed. **Mix** adds the moving taps over the dry signal. Load **Redvale Clean Chorus** for a stronger sweep and **Redvale Single Coil Clean** for a subtler one.

In **Presets → Factory**, **Redvale Ambient Clean** pairs a slow chorus with fixed 260 ms alternating echoes and a long Highvault tail. **Redvale Clean Dot8** uses the same slow chorus with Daymark dotted-eighth echoes and a short Silverline plate. Change the DAW tempo or the standalone rig tempo to move the Clean Dot8 repeats.

**Redvale Soft Repeats** uses Normal Bright with a faster chorus, Driftwood repeats fixed at 347 ms, and a light Highvault tail. **Redvale Warm & Clean** pairs Normal Bright with slower Relay compression and a fuller Highvault tail.

**Redvale Crunch** puts the Normal channel in Bright Crunch and adds a light plate. **Redvale Dirty Arpeggios** adds chorus before the same amp mode, then paired quarter-note echoes that follow the DAW or standalone rig tempo.

**Redvale Far Far Away** feeds fixed 174 ms Crosswind echoes into a fully wet Highvault reverb. **Redvale Korny Shoegaze** combines Relay and Redvale Chorus with tempo-synced dotted-quarter echoes and a dark Highvault tail.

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

### Use Daymark digital delay

Choose **Daymark** under **Gear → Pedals → Delay**. Each channel echoes at the same interval and feeds its own repeats. **Time** sets 20–2000 ms. **Repeats** controls feedback, **High Cut** darkens the second and later echoes, and **Mix** blends the echo with the dry signal. **Mod** adds slow stereo movement. Leave it at 0% for clean repeats at a fixed time.

Enable **Sync** to choose quarter notes, eighth notes, dotted eighths, or eighth-note triplets. Tap consecutive quarter notes in the standalone app or set the tempo in your DAW. The footswitch lets existing repeats decay while new notes pass through dry.

### Use Driftwood bucket-brigade delay

Choose **Driftwood** under **Gear → Pedals → Delay**. Use **Time** for 35–720 ms manual delay. Longer delays have darker repeats. **Feedback** sets how many repeats you hear, **Mod** adds stereo pitch movement, and **Mix** balances the repeats with the original signal.

Turn on **Sync** to set the delay to quarter notes, eighth notes, dotted eighths, or eighth-note triplets. In the standalone app, click **Tap** on consecutive quarter notes to set the tempo. In a DAW, Sync follows the host tempo. The same timing controls are available on Afterimage.

### Use Windlass tape echo

Choose **Windlass** under **Gear → Pedals → Delay**. Set **Time** from 50 to 900 ms or turn on **Sync** to use a beat division. **Wow** controls the slow pitch drift and **Flutter** controls the faster movement. Raise **Drive** to compress louder repeats, set **Feedback** for repeat length, and use **Mix** to blend the effect with the guitar.

### Use Crosswind ping-pong delay

Choose **Crosswind** under **Gear → Pedals → Delay**. Set **Start** to Left or Right to place the first repeat. Each later repeat moves to the opposite side. **Time** sets the interval from 35 to 1000 ms. Turn on **Sync** to choose a beat division, including **Dotted quarter** for repeats every 1.5 beats. The pedal sums the stereo input for the echoes and preserves both dry channels. **Feedback** sets the number of repeats, and **Mix** sets their level relative to the dry signal.

Open **Parameters** and turn on **Paired repeats** to hear two equally loud echoes one beat division apart, one on each side. Feedback then controls how much quieter the next pair is. **Redvale SLO Lead** uses paired quarter-note echoes.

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

Use **Low cut** and **High cut** to shape the wet signal, **Width** to move the reflections from mono to stereo, and **Mix** to balance them with the dry guitar. Click **Parameters** in the pedal header to enter exact values.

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

Choose **Stonefield** under **Gear → Pedals → Reverb**. It opens with the Factory Chamber IR, which is generated from Cyfrin Tone's chamber model. Use **IR → Load reverb IR** to load a mono or stereo WAV up to two seconds long. The import accepts 16-, 24-, and 32-bit PCM or 32-bit float WAV at 22.05–192 kHz. Stonefield resamples it to the current audio rate and retains the two channels of stereo files. Use **IR → Use factory IR** to switch back. New notes use the incoming IR while the outgoing one finishes its decay. Another quick IR change fades the oldest tail out early.

Set **Decay** to 100% for the IR's full envelope or turn it down to shorten the tail. **Damping** softens the later reflections, **Diffusion** adds scattering, and **Size** sets the spacing of that scattering. **Pre-delay** and **Mod** adjust the timing and movement of the wet signal. Use **Low cut**, **High cut**, **Width**, and **Mix** to shape the return. Each Stonefield instance can use a different file. Full rig presets and DAW projects save the file paths so keep the source files available.

### Use Crestline three-band amp-style EQ

Choose **Crestline** under **Gear → Pedals → EQ**. **Bass** sets a low shelf at 155 Hz, **Middle** shapes a broad band centered at 750 Hz, and **Treble** sets a high shelf at 2.7 kHz. Each knob cuts or boosts by up to 12 dB. All three controls start at 0 dB.

The frequency response plot shows the combined curve as you turn the knobs. Use **Parameters** to enter exact values. Place Crestline before the amp to shape what drives it, or after the cabinet to shape the finished tone.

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

### Use Rootline monophonic octaver

Choose **Rootline** under **Gear → Pedals → Pitch**. **Dry** sets the original guitar level. **Oct -1** and **Oct -2** add synthesized voices one and two octaves below the played note. **Tone** blends in upper harmonics for a more pronounced octave sound.

Start with **Dry** at 100%, **Oct -1** at 45%, and **Oct -2** at 0%. Play one note at a time and place Rootline before distortion so it can follow a clean signal. The dry path responds immediately, and the octave voices fade in as the tracker settles.

### Use Switchback pitch shifter

Choose **Switchback** under **Gear → Pedals → Pitch**. **Shift** transposes from −12 to +12 semitones. **Fine** adds up to ±50 cents, and **Mix** blends the shifted audio with the dry signal.

Start with **Shift** at +7 and **Mix** at 50% for a fifth above the original note. Use **Mix** at 100% to hear the transposed voice on its own. The shifted path crossfades short sections of audio, while the dry path stays immediate. Start with clean single-note lines for the clearest tracking.

### Use Twinrail stereo detune

Choose **Twinrail** under **Gear → Pedals → Pitch**. **Detune** sets how far the two voices move below and above the original pitch, from 0 to 30 cents per voice. At **Width** 0%, each channel gets an equal blend of both voices. At 100%, the lower voice plays on the left and the higher voice on the right. **Mix** sets their level against the dry signal.

Start at 9 cents, 75% Width, and 38% Mix for a gentle doubling sound. The dry path stays immediate, and reducing Width keeps the doubling centered.

### Use Keyline intelligent harmonizer

Choose **Keyline** under **Gear → Pedals → Pitch**. Select the **Key** above the pedal, then set **Scale** to Major or Natural minor. Use **Interval** to choose a third or fifth above or below the played note. **Mix** blends the harmony with the original.

In C major, a third above C is E and a third above D is F. Keyline adapts the interval to each note in the scale. Chromatic notes pass through dry. Use a clean single-note line for tracking, and set the key again when the song changes key.

### Use Switchyard expression pitch

Choose **Switchyard** under **Gear → Pedals → Pitch**. **Heel** and **Toe** set the pitch at the bottom and top of the treadle's travel, each from −24 to +24 semitones. Drag the treadle up to move toward Toe. **Mix** blends shifted and dry audio. Start at Heel 0, Toe +12, and Mix 100% for a one-octave lift. Set Toe to −12 for a dive.

In standalone, right-click the Switchyard tile in the signal chain, open **MIDI expression → Learn MIDI expression**, and move your controller. In a plug-in host, automate Switchyard's **Position** parameter. Each copy saves its own endpoint pitches, position, mix, and bypass state in the rig.

### Use Chordline polyphonic pitch

Choose **Chordline** under **Gear → Pedals → Pitch**. **Shift** transposes the chord from −12 to +12 semitones, and **Mix** blends the shifted and original chords. Start at −2 semitones and 100% Mix to drop a whole step. Place Chordline before drive or amplification for the clearest result. Closely voiced low notes can lose definition.

The pedal adds 64 ms at 48 kHz and about 70 ms at 44.1 kHz. Cyfrin Tone aligns the dry mix and parallel branches and reports the delay to the plug-in host. Bypass preserves that timing. Remove Chordline from the rack to release its delay.

### Use Frostline freeze

Choose **Frostline** under **Gear → Pedals → Pitch**. Click **Hold** while a note or chord rings. You can also arm it in silence and play into it. Click again to release the hold. **Mix** blends the held chord with the immediate live signal. **Release** sets how long the held chord fades after you let it go, from 40 ms to 2 seconds.

The **Enabled** button bypasses the effect independently of Hold. In standalone, the Live footswitch and a MIDI switch learned from the Frostline tile operate Hold. In a plug-in host, automate **Freeze Hold**. Rigs and effect presets save Mix and Release. A reopened rig starts ready for a new capture.

### Use Dawnrise automatic swell

Choose **Dawnrise** under **Gear → Pedals → Pitch**. **Attack** sets the fade-in from 30 ms to 2 seconds. **Threshold** sets the input level that starts a swell. Lower it for softer picking or raise it when background noise starts the effect. **Mix** blends the swell with the original picking attack.

Start at 350 ms and 100% Mix for a volume-pedal-style entrance. Pick after a short gap or accent a held note to start another swell. Place Dawnrise before distortion or ambience for the clearest detection. The dry path remains immediate, and each copy saves its own settings and bypass state.

### Use Howlback feedback simulator

Choose **Howlback** under **Gear → Pedals → Pitch**. Hold one note to let the feedback build, then mute the string to let it fade. **Rise** sets how long the feedback takes to build once it locks onto the note. **Harmonic** selects the fundamental, an octave above, or an octave and fifth above. **Level** controls how much feedback the pedal adds to the dry guitar.

For an octave of feedback, start with **Harmonic** at **2x**, **Rise** at 500 ms, and **Level** around 40%. Place Howlback before a high-gain amp or heavy distortion so it can follow a clean note. The pedal follows single notes and bends, and the dry signal stays immediate.

### Use Wireform guitar synth

Choose **Wireform** under **Gear → Pedals → Pitch**. It opens at the start of the chain, where the clean guitar is easiest to track. Play one note at a time. The synth follows the note, bends, and picking level. Mute the string to release the voice.

**Wave** selects a smooth sine, a bright saw, or a hollow pulse. **Cutoff** filters the synth from 250 Hz to 8 kHz. **Attack** sets the rise of the synth voice from 2 to 240 ms after pitch lock. **Mix** blends in the synth without delaying the dry guitar. Start with Saw, a cutoff around 2.4 kHz, an 8 ms attack, and 65% Mix, or use 100% Mix for the synth voice alone.

### Adjust stereo width with Spanline

Choose **Spanline** under **Gear → Pedals → Utility**. Set **Width** to 0% to send the stereo average to both channels, 100% to retain the original stereo image, or 200% to double the difference between the channels. The pedal preserves the mono sum and leaves centered sounds unchanged.

Place Spanline after a stereo chorus, delay, reverb, or parallel rig to adjust the width those stages create. Open **Scope → Output** to compare the left and right waveforms while adjusting the pedal. Both Spanline slots can be saved and controlled independently.

### Invert polarity with Counterphase

Choose **Counterphase** under **Gear → Pedals → Utility**. Flip **Invert L** or **Invert R** to reverse the polarity of that channel. Flip both to reverse the stereo pair. For a mono output, use **Invert L**. Both switches start in their normal position, and the footswitch bypasses the pedal while retaining the switch settings.

Use Counterphase on a parallel branch to correct reversed polarity before it joins the other branch. The switches ramp the gain through zero over 5 ms during a full reversal. The pedal adds no audio delay. Both slots save independent switch and bypass settings.

### Adjust stereo balance with Centerline

Find **Centerline** under **Gear → Pedals → Utility**. Turn **Balance** left to reduce the right channel or right to reduce the left channel. The favored channel stays at unity. **Center** passes both channels at their original level. Double-click the knob to return to Center, or enter a value from −100 to +100 in **Parameters**. The footswitch bypasses Centerline and keeps its settings.

Place Centerline after a stereo effect or a parallel join to adjust the resulting image. Place it on one branch to adjust just that path. On a mono output the signal passes through at unity. Both slots have independent settings and DAW automation. Use **Scope → Output** to compare the channels as you adjust the knob.

### Run two branches in parallel

Select an effect and choose **Split → Quick A/B split**. The selected effect starts in branch A and branch B carries dry signal from the split. Drag a tile into the other branch, including onto its **Dry** tile, or use the tile's **Move to** menu. Effects before the split and after the join process the common signal.

Use **Blend** to mix the branches. **0% B** plays branch A, **50% B** blends them equally, and **100% B** plays branch B. The plug-in exposes this control to DAW automation as **Parallel branch B**. Choose **Route → Join all paths in series** to turn both branches into a single chain in A-then-B order. Routing edits support **Undo** and **Redo**. Presets and DAW sessions save the branches and blend.

### Mix the parallel branches

With Quick A/B active, click **Mixer** in the signal chain. Each branch has its own **Level**, **Pan**, and **Mute**. These controls act after the branch effects and before **Blend**. Use Level to match two rigs, Pan to place them in stereo, and Mute to silence a branch while retaining its settings. **Blend** still determines how much of each branch reaches the join.

At 0 dB, centered Pan, and with Mute off, the mixer preserves the existing blend. Pan applies to stereo output. The branch settings stay in the preset or DAW session and take effect when the chain is split.

### Switch branches with ABY

After splitting the chain, use **A** for branch A, **B** for branch B, or **Y** for both branches at the saved **Blend** setting. The branch mixer still controls the level, pan, and mute of each branch. Both branches keep processing while you switch, and a 12 ms crossfade changes which signals reach the output.

The same **ABY** controls appear above the footswitches in **Live**. In the standalone app, right-click a selector or press **Shift+F10** while it has focus, then choose **Learn MIDI switch** and press a MIDI footswitch. Assignments are saved in the app settings. The selected route and Blend setting are saved in the rig preset or DAW session.

### Put a complete rig on each branch

Split at **Vesper 50**, then use **Duplicate** on the amp and cabinet tiles. Use **Move to** on each tile to put an amp followed by a cabinet in each branch. Select a tile in the chain or **Gear** to edit that instance. For a stereo pair, set the cabinet in branch A to **L 100** and the cabinet in branch B to **R 100**. Leave **Blend** at **50% B** for equal branch weights, then adjust each cabinet's **Level** to balance the two sounds.

Open **Capture** on an amp to load a supported mono LSTM, WaveNet, or A2 `.nam` capture or switch back to the circuit model. When a capture is active, use **Capture input** and **Capture output** to adjust its levels. Full rig presets and DAW projects remember each capture's file path.

## Reuse an effect's settings

Right-click an effect tile or focus it and press **Shift+F10**, then open **Settings**. Use **Copy settings** and **Paste settings** to transfer controls between effects of the same type, including across rigs. Use **Save effect preset** and **Load effect preset** to keep those settings in a `.cyfrinfx` file.

The target effect keeps its place in the chain, its bypass state and any loaded amp capture or IR. Full rig presets use the `.ct` extension.

### Choose a noise control pedal

In **Gear → Pedals**, open **Gates and Noise Control**. Use the search box to find a device by name. Start with one device. **Silent Core** handles general noise between notes, **Velvet Gate** suits quiet playing and sustained lead notes, and **Iron Gate** is for fast, tight stops. Put the gate before overdrive for input cleanup and before delay and reverb so their tails can ring.

- **Silent Core** opens above Threshold. It stays open while the signal is between the opening and closing thresholds. Range sets how much the closed gate attenuates.
- **Velvet Gate** attenuates gradually below its knee. For a melodic lead, lower Threshold until lightly picked notes pass and increase Range only as needed.
- **Iron Gate** uses a fast, filtered peak detector. Detector HP and LP affect what opens it. Begin with a low Threshold and raise it until pauses between muted notes are controlled.
- **Adaptive Silence** follows a steady background automatically when **Adaptive** is on. Turn **Adaptive** off to use the manual Threshold. Use **Freeze** to hold the current floor estimate.
- **Precision Gate** offers Peak or RMS detection and linked or independent stereo operation. Leave Lookahead off for the lowest monitoring latency. Enable it for 3 ms of anticipation and additional reported delay.
- **Signal Guardian** uses **Dry guitar** by default. Put it after the noisy gain stage and before the cabinet, delay and reverb. **Split input** uses the common feed of an upstream split. **External** uses the DAW's optional Gate Key input. An unavailable key falls back to the local detector.
- **Quiet Spectrum** estimates background noise automatically in four frequency bands. Adjust **Reduction** and **Mix** while comparing a note decay. **Freeze** holds the current estimate until the DSP resets.
- **Breakline** provides gradual downward expansion with Threshold, Ratio, Knee, Attack, Release and Range. Use a low ratio for subtle cleanup and set 1:1 to return to unity.

Search Factory for **Smooth Melodic Lead**, **Long Sustain**, **Tight Metal Rhythm**, or another starter rig. To take just that pedal's settings, open the pedal's context menu and choose **Settings → Factory effect presets**. The displayed defaults are starting points. Calibrate Threshold for your pickup and interface rather than lifting your interface gain to meet the preset.
