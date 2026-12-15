# Multitrack recording projects

## Record and arrange a song

1. Click **Recorder**, then select **New project** to open an editable session immediately, or press **Record** on the empty arrangement to start recording. Both use a dated session with an armed **Guitar** track in the **Projects** subfolder of your recordings folder. Project edits save automatically. **Project → New project in folder** lets you choose a name and folder. **Open project** reopens a `project.json` file, and **Project → Show project folder** opens the active session's folder.
2. A **Guitar** or **Bass** track captures a mono DI from enabled input 1 and the stereo output of the current Studio rig. The linked DI lane starts muted. Use **Add track** and **Arm** to record on another lane. A **Mono | Input 2** lane can be armed at the same time to record a second input independently.
3. In Arrangement, click **Add backing track** to choose a file or **Add to Arrangement** to use the file already loaded in Practice. Recorder creates a session with an armed Guitar track if needed, then puts the backing on its own track at the playhead. The backing track supports the usual clip edits, mixer controls, and stem export. Recorder copies the source at the project sample rate. Use **Import audio** to put a different clip on the selected lane or create a new audio lane when none is selected.
4. Click the ruler to position the playhead. Press **Record** to record over existing playback. **Pause** holds both playheads. **Stop** finalizes and places the new clips. Set a one- or two-bar count-in under **Project settings** when needed.
5. Drag a clip horizontally to move it. The **Clip** menu splits or trims at the playhead, duplicates, mutes, removes, or applies gain and fades. **Project** provides undo and redo. **Timeline** adds and navigates markers, sets loop points, and offers punch recording and repeated loop passes.
6. Open **Mixer** beneath the Recorder transport to adjust faders, pan, mute, and solo during playback or overdubbing. Use **Mon** on an armed track to hear its live input. Use **Limit** on the Master strip to cap arrangement peaks. Open a track's **…** menu to rename it or load its saved rig into Studio. Use **Clip → Reamp DI with current Studio rig** to render a recorded DI into a new lane. The source recording remains available.
7. **Export** offers the full arrangement or the region between the loop points. Choose 16- or 24-bit WAV, 32-bit float WAV, 24-bit FLAC, or aligned 24-bit WAV stems. Recorder shows progress and **Cancel export** discards incomplete output. Stem export follows track gain, pan, clip edits, mute, and solo, with the master gain excluded for remixing.

Playback and recording require the device to run at the project rate. Supported project rates are 44.1, 48, 88.2, and 96 kHz. A project starts with a 16-track limit. **Project settings** allows up to 32 tracks. The arrangement limit is one hour and each recording pass is limited to 30 minutes. The input numbers refer to the first two enabled channels in the standalone device setup. The input mute leaves the project audible while muting live guitar monitoring. Choose **Review take** or select a saved take to use the performance timeline and its audio and video tools. **Arrangement** brings back the open project at its playhead. Both timelines share the transport and camera preview. The separate backing player, with speed, pitch, and A/B controls, is in **Review take**. Use the performance timeline to capture audio and video together.

To bring in a performance, select a saved take and choose its audio source, then use **Files → Import selected stem into project**. Recorder copies the source audio into the project at its playhead. The arrangement uses imported audio for overdub playback. **Play with Record** in the backing pane applies to performance takes.

## Monitor an armed input

**Mon** in the track header or mixer turns software monitoring on or off for that track while armed. Guitar and bass tracks use enabled input 1 through the current Studio rig. Dry and mono tracks monitor their assigned input directly. Guitar and bass monitoring starts on. Dry and mono monitoring starts off. The project remembers your choices. Use headphones when monitoring a microphone.

The track fader, pan, mute, and solo apply to the live monitor signal. Monitor changes use a 10 ms ramp. The project master fader affects arrangement playback. The app’s global input mute controls the live monitor. You can turn off **Mon** and use your interface’s direct monitor to hear its dry input without hearing the app's processed signal at the same time.

The Recorder captures the incoming audio and the rig output before the monitor faders, so changing **Mon** or a monitor level leaves the recorded stems unchanged. Opening the performance-take timeline restores regular Studio monitoring. An active project recording retains its monitor settings if you leave the Recorder view.

## Grid and snapping

**Timeline → Ruler and grid** switches between seconds, 4/4 bars, and quarter, eighth, or sixteenth notes. The grid uses the project tempo in **Project settings**. Changing the tempo moves the grid lines while existing clips keep their original sample positions and lengths.

**Timeline → Snap to** enables snapping to the grid, markers, or clip edges. These options apply when positioning the playhead or moving a clip by its start. Markers and clip edges snap only within a small distance on screen. Hold **Shift** when clicking or dragging to place the edit freely. The project saves its grid and snap settings.

## Loop takes

Set both loop points, arm the tracks, and choose **Timeline → Record repeated loop passes**. Recorder runs the optional count-in once. While you record, backing playback wraps at the loop endpoint. Press **Stop** to place the passes. Each session keeps one set of continuous source WAVs and stores each pass as an editable clip that references its source range. Recorder selects the newest complete pass by default when one is available and retains the final partial pass.

Select a loop clip and use **Clip → Loop takes** to choose another pass. The change applies to the linked processed, DI, and second-input tracks and is used for playback and export. **Duplicate after clip** copies the selected pass to an independent arrangement clip. Up to 64 passes can be kept per recording session, subject to the project clip limit and Recorder’s 30-minute limit.

## Punch recording

Set the punch start and end using **Timeline → Set loop start at playhead** and **Set loop end at playhead**. Arm the recording lane and choose **Punch record between loop points**. Capture starts at the first point and ends just before the second.

In **Project settings**, set **Punch pre-roll** to one through four bars to hear the arrangement before the punch. **Timeline → Punch record with pre-roll** starts playback at the lead-in, limited by the beginning of the project. The optional project metronome follows the arrangement during the lead-in. The ordinary count-in applies when no pre-roll can play. **Stop** during pre-roll cancels the pass. The new WAVs contain only the captured region, and the clips use the project's existing recording offset and rig latency compensation.

## Sample placement and mixer

The arrangement uses integer sample frames. A bounded 65,536-frame queue stores pre-fader audio from a disk worker. Each track has one mono contribution and two stereo contributions, so the mixer can pan mono and balance stereo within the same track. The audio callback mixes the ready samples, updates faders, and measures levels without locking or opening files. The existing Recorder writer copies raw and processed inputs separately from playback and the click. An overdub advances only for accepted capture frames. If project decoding stalls, Recorder discards the pending unsynchronized block and finalizes the synchronized prefix.

The wet clip advances its source offset by the rig latency reported when recording begins. The untouched wet file retains the original timing. The manual recording offset in **Project settings** shifts new clips in project samples. Positive values place clips later. A clip shifted past zero skips the equivalent number of source frames. Measure the interface offset using loopback and the actual device setup. Routing or latency changes during the take may affect alignment. An offline reamp uses the existing compensated renderer and adds a tail when the selected region reaches the source end.

Mono clips use equal-power panning. At center each output is approximately 3 dB below the mono source. Stereo balance attenuates the opposite channel while retaining unity on the other. An active solo excludes other tracks, and mute takes precedence. Fader, pan, and mute changes ramp over 10 ms and autosave after a brief pause. A group of mixer changes can be undone together.

The mixer shows stereo peak bars and holds a full-scale clip indicator for one second of playback. Hover over a meter for peak and RMS readings. The channel and master meters read arrangement playback. Live inputs and the count-in are heard separately, and the footer output meter shows the combined output. Digital clipping can occur above 0 dBFS. Use the master fader to leave headroom when exporting integer WAV or FLAC.

The stereo mixdown uses the saved track and master settings. Aligned stems use the track fader, pan, and mute or solo settings and are rendered before the master. Full exports start at project sample zero. Region exports start at the first loop point and stop just before the second, using that same origin and length for every stem. The count-in stays on the monitor path during recording.

## Master output limiter

Turn on **Limit** in the Master strip to cap stereo arrangement peaks. It starts off and the project saves the setting. **Project → Project settings** sets the ceiling from −24 to −0.1 dBFS. The default ceiling is −1 dBFS.

The limiter acts after the master fader and applies the same gain reduction to both channels. It caps sample peaks immediately, recovers with an 80 ms time constant, and adds no delay. Turning it off ramps to the original signal over 10 ms. The master meter shows the limited output and indicates gain reduction. Live input monitoring and the count-in join the hardware output on separate paths.

Stereo mix exports use the saved limiter settings. Both a fresh playback start and a region export begin with unity limiter gain and build their own release history. Aligned stems are taken before the master fader and limiter.

## Project files and recovery

| Path | Contents |
| --- | --- |
| `project.json` | Versioned manifest with project and track identities, edits, sample rate, mixer, count-in, markers, and loop points. |
| `audio/` | Imported mono or stereo project audio in float WAV. |
| `takes/` | Original Recorder stems, saved rig and automation, reamped WAVs, and temporary `Project Recording.json` journals. |
| `backups/project.previous.json` | Previous valid manifest from before the latest edit. **Project → Open previous saved revision** opens it. |

The manifest saves atomically after edits and after a take is placed. Clip edits, undo, and removal leave the original audio files intact. Clip playback stores relative asset paths, a source offset and length, a timeline position, gain, fades, and take identity. A missing audio file prevents playback or export and identifies the asset. Select the affected clip and use **Clip → Relink missing audio source** to update that asset's clips while keeping their edits. A NAM model or IR referenced by a saved rig must remain accessible.

Recorder writes each project journal before capture starts. It contains the original track IDs, timeline position, recording offset, starting rig latency, and loop length. On reopen, Recorder looks for journals that still have audio to place. Use **Project → Recover interrupted take** to restore a finalized take or copy readable checkpoint audio and place it at its recorded position. Originals are preserved. Recovery uses the shortest valid checkpoint shared by the available stems. An interrupted save can leave samples beyond the last valid checkpoint, so playback and export can be shorter than the performance.

Projects use schema 2 for loop take selections, schema 3 for master mute, and schema 4 for a configured master limiter. The current Recorder reads schemas 1 through 4. Older manifests default to protection off. Back up the whole project folder and any external rig assets. Use one editing instance per project.

## Export a portable project

Choose **Project → Export portable project** and give the copy an unused folder name. The new folder contains the arrangement, audio for all its clips and loop passes, and the WAV stems, saved rigs, and automation for the associated takes. Recorder publishes `project.json` after the copy finishes. **Cancel export** removes the incomplete copy. Keep the exported folder together when moving it, and open its `project.json` in Recorder on the other machine.

Factory rigs and already bundled assets can be exported without additional selections. If a saved rig or recorded automation refers to an external NAM model or impulse response, choose **Include external files I may share** when you have permission to share the files. Recorder copies those assets beside their saved rig and checks that the files match when loading the relocated project. Missing or changed sources are reported during export or recall. To apply a saved rig in the copy, open the track’s settings and choose **Load saved rig**.

The portable folder represents the current saved arrangement and associated takes. Keep a backup of the original folder for previous revisions, interrupted recordings, and unrelated takes.

## MIDI footswitches

With Recorder visible, open **MIDI** beside **Review take**. Choose an action, select **Learn MIDI switch**, and press a pedal that sends a MIDI note-on or a CC value of 64 or higher. The menu displays the channel and binding. Use **Remove MIDI assignment** to clear it. Assignments are saved in the standalone app's MIDI settings. Recorder drops pending actions when you leave the workspace.

- **Record**, **Play**, **Pause / resume**, and **Stop** follow the on-screen transport for the arrangement or performance take. Use **Play** to resume auditioning a paused take.
- **Arm selected track** toggles the selected project input. **Toggle loop** uses the project's loop points in Arrangement and the backing track's A/B points in Review take. Project arming and loop changes are available while stopped.
- **Previous take** selects the older saved take. **Next take** selects the newer one.
- **Toggle metronome** uses the shared Practice metronome setting. During arrangement playback and overdubs the click follows the project tempo and loop timing. **Tap tempo** sets the project tempo while stopped or the local tempo in Review take. The click is heard in the monitor output and the capture and export taps receive their own audio.

## Keyboard shortcuts

Open Recorder or click its timeline to give it keyboard focus. **Space** starts, pauses, or resumes the current transport. **Ctrl+R** on Windows and Linux or **Command+R** on macOS starts recording when the Record button is available. While a field is active, typing and editing keys stay in that field.

Use **Ctrl** on Windows and Linux or **Command** on macOS for arrangement edits. Edits are available while stopped.

| Keys | Action |
| --- | --- |
| Ctrl/Command+S | Save the project. |
| Ctrl/Command+Z | Undo an edit. |
| Ctrl/Command+Shift+Z or Ctrl/Command+Y | Redo an edit. |
| Ctrl/Command+E | Split the selected clip at the playhead. |
| Ctrl/Command+C, then Ctrl/Command+V | Copy the selected clip and paste it at the playhead on the selected track. Copies stay within the open project. |
| Ctrl/Command+D | Duplicate the selected clip immediately after its end. |
| Plus, Minus, or 0 | Zoom in, zoom out, or fit the arrangement horizontally. |
| Up or Down | Select the adjacent track and scroll it into view. |

## Remaining scope

Additional master effects, automated driver-latency calibration, and time signatures beyond 4/4 remain open. The project supports two enabled inputs through the current standalone routing. Windows, macOS, long recordings, and physical multitrack alignment still need native or hardware validation. The full specification and verification procedures are linked below. [Specification](PROFESSIONAL_MULTITRACK_RECORDING_STUDIO.md) · [Verification](../TESTING.md#multitrack-project-verification)
