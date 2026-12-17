# Multitrack recording projects

## Record and arrange a song

1. Click **Recorder**, then select **New project** to open an editable session immediately, or press **Record** on the empty arrangement to start recording. Both use a dated session with an armed **Guitar** track in the **Projects** subfolder of your recordings folder. Project edits save automatically. **Project → New project in folder** lets you choose a name and folder. **Open project** reopens a `project.json` file. **Recent projects** lists sessions opened or created on this machine. **Save As** opens an independent copy in a new folder. **Duplicate project** saves a copy and keeps the current project open.
2. A **Guitar** or **Bass** track captures a mono DI from its assigned input and the stereo rig output. The linked DI lane starts muted. Use **Add track** and **Arm** to record other mono lanes or stereo pairs in the same take. **Track settings → Enabled hardware input** changes the assignment. Arming a lane frees any overlapping input assignments. With an open project, choose **Recorder settings → Project settings** to choose 24-bit PCM or 32-bit float WAV and set the default Guitar and Bass recording mode. In each Guitar or Bass lane, open **Track settings → Recording mode** to use the project default, save processed audio with a linked DI, or save processed audio alone. Two armed rigs can use different modes in the same take. Raw input lanes record their assigned inputs.
3. In Arrangement, open **Import audio** and choose **Backing file onto a new track** or **Current Practice backing onto a new track**. Recorder creates a session with an armed Guitar track if needed, then puts the backing on its own track at the playhead. The backing track supports the usual clip edits, mixer controls, and stem export. Recorder copies the source at the project sample rate. Choose **Audio file onto selected track** to import a different clip. Recorder creates an audio lane when no track is selected.
4. Click the ruler to position the playhead. Press **Record** to record over existing playback. Each armed lane draws the audio being written, including the current pass during loop recording. **Pause** holds both playheads. **Stop** finalizes and places the new clips. **Saving take…** also appears when a take stops automatically. Transport controls become available again after the writer finishes. Set a one- to four-bar count-in, time signature, and metronome subdivisions under **Project settings**. **Timeline → Navigate** moves to the beginning, by one bar, or between markers while stopped.
5. Drag a clip along the timeline or onto a compatible track. Ctrl-click on Windows and Linux or Command-click on macOS to select multiple clips and move, copy, duplicate, or remove them together. Select two partially overlapping clips on one track and choose **Clip → Crossfade selected overlap** to apply complementary fades. Open **Clip** or right-click a clip to split or trim at the playhead, crop to a highlighted range, duplicate, mute, remove, or apply gain and fades. **Project** provides undo and redo. **Timeline** adds and navigates markers, sets loop points, and offers punch recording and repeated loop passes.
6. Adjust gain, pan, mute, and solo from the track header or click the **Mixer** icon to show the docked mixer. Gain is displayed in dB and pan shows center or left and right percentages. The vertical L/R meters show playback peaks and mark clipping in red. Input tracks show **Arm** and **Mon**. Use **Mon** on an armed track to hear its live input. Use **Limit** on the Master strip to cap arrangement peaks. Use **FX** to adjust the master cut filters and limiter ceiling. Open the track’s vertical ellipsis and choose **Track rig** to save the current Studio rig to the track, load its saved rig while staying in Recorder, or open the saved rig in Studio for editing. To keep edits in the project, return to Recorder and choose **Save Studio rig to track**. The editable rig is stored separately from the take’s starting rig and rendered audio. Use **Clip → Reamp DI** for offline reamping.
7. **Export** offers the full arrangement, the region between the loop points, or a highlighted time selection. Choose 16- or 24-bit WAV, 32-bit float WAV, 24-bit FLAC, aligned 24-bit WAV stems, or MP3 with FFmpeg available. **Mixdown options** lets you export selected tracks, choose a sample rate and channel count, normalize to −1 dBFS, add TPDF dither for integer files, add a tail, or bypass the master effects. **Stem options** can combine routed tracks into group stems, export selected lanes, or use unity gain and center pan. Recorder shows progress and **Cancel export** discards incomplete output. Stem export follows track gain, pan, clip edits, mute, and solo, with the master gain excluded for remixing. **Export portable project** copies the whole arrangement and its project files.

Playback and recording require the device to run at the project rate. Supported project rates are 44.1, 48, 88.2, and 96 kHz. A project starts with a 16-track limit. **Project settings** allows up to 32 tracks. The arrangement limit is one hour and each recording pass is limited to 30 minutes. Recorder supports up to 16 enabled hardware inputs. Input numbers follow the order of the enabled channels in **Audio/MIDI Settings → Devices**. Stereo lanes use consecutive enabled slots. On a device with more than two enabled inputs, use the **Mono input** or **Stereo inputs** submenu to add a lane with its assignment already set. The input mute leaves the project audible while muting live guitar monitoring. Choose **Takes & Video** or select a saved take to use the performance timeline and its audio and video tools. **Arrangement** brings back the open project at its playhead. Both timelines share the transport and camera preview. The separate backing player, with speed, pitch, and A/B controls, is in **Takes & Video**. Use the performance timeline to capture audio and video together.

To bring in a performance, select a saved take and choose its audio source, then use **Add to Arrangement**. Recorder copies the source audio into the project at its playhead. The arrangement uses imported audio for overdub playback. **Play with Record** in the backing pane applies to performance takes.

Use **Go to start** or **Go to end** in the shared transport to stop playback and move the playhead to either boundary. Arrangement uses the project start and the end of its last clip. Takes & Video uses the start and end of the saved edit. The controls are unavailable while recording.

## Remove a track

With the Arrangement transport stopped, open **…** on the track, choose **Remove track**, and confirm. This removes that lane and its clips. Other lanes keep their clips, including linked takes, and the source WAVs stay on disk. Use **Project → Undo** to restore the removed lane and its clips.

## Monitor an armed input

**Mon** in the track header or mixer controls software monitoring for an armed track while stopped or overdubbing. Dry and mono tracks monitor their assigned input directly. Guitar and bass monitoring starts on. Dry and mono monitoring starts off. The project remembers your choices. Use headphones when monitoring a microphone.

To play two rigs at once, assign the Guitar or Bass lanes to different enabled inputs. The first armed rig track uses the current Studio controls. For the second track, configure its tone in Studio and choose **Track settings → Track rig → Save Studio rig to track**. Arm both tracks and enable **Mon** on each one you want to hear. If needed, load the first track's saved rig back into Studio. The second track uses its prepared saved rig for monitoring and takes. Recorder saves both stereo outputs separately and aligns each one using its own active DSP latency. The current simultaneous limit is two rigs, alongside the remaining raw input tracks.

The track fader, pan, mute, and solo apply to the live monitor signal. Monitor changes use a 10 ms ramp. The project master fader affects arrangement playback. The app’s global input mute controls the live monitor. You can turn off **Mon** and use your interface’s direct monitor to hear its dry input without hearing the app's processed signal at the same time.

The Recorder captures the incoming audio and rig output before the monitor faders. Arrangement **Play** auditions the saved mix so you can judge the take through its current track and master settings. Opening the performance-take timeline restores regular Studio monitoring. An active project recording retains its monitor settings if you leave the Recorder view.

To compare a guitar take with the live Studio tone, open the take’s `Processed.wav` directly or solo the Guitar lane with its clip and track gain at 0 dB, centered balance, and the linked DI muted. Route the lane directly to Master and set the Master fader to 0 dB with filters and limiting off. The WAV includes the Studio output gain, Clean Blend, and output protection settings used during capture. Project clip edits and group and master processing apply during Arrangement playback. For the live comparison, listen to the app’s software monitor with the interface’s dry direct monitor turned down.

## Reamp a project take

Select a recorded DI or a numbered stem on a raw input lane, then open **Clip → Reamp DI**. **Loop DI through Studio** plays the clip through the editable Studio rig so you can hear changes as you make them. Use **Stop DI** in the Studio toolbar to return to your live input. For a linked DI and processed take, use **Compare with original at matched level** and switch between **Play matched original** and **Play matched reamp** in the same menu. The comparison uses up to 15 seconds of their shared range.

To keep a render, choose **Current Studio rig**, **Saved track rig**, or **Original take rig**. The primary DI also offers **Original rig with recorded changes** when it has a capture timeline. In **Takes & Video**, **Render with recorded rig changes** starts from that take’s own saved rig.

Recorder shows render progress and offers **Cancel reamp**. A completed render goes to a new arrangement lane. It keeps the selected clip’s position and edits and adds the reamp tail when the region reaches the end of its source. The render uses an independent DSP instance. The live Studio rig and original WAVs stay available. Playback uses the rendered audio and applies recorded automation during render when selected. When a recorded rig change alters DSP latency, the renderer aligns each interval to the DI. It blends overlapping samples and bridges gaps at the transition while preserving the clip length and placement. The second live rig uses its saved settings for the take and supports reamping from that snapshot.

## Grid and snapping

**Timeline → Ruler and grid** switches between seconds, bars, and quarter, eighth, or sixteenth notes. The bar grid follows the meter. **Project settings** supports 1–12 beats per bar with half, quarter, eighth, or sixteenth notes as the beat unit. Set up to four click pulses per beat. BPM remains in quarter notes per minute. Changing the tempo moves the grid lines while existing clips keep their original sample positions and lengths.

**Timeline → Snap to** enables snapping to the grid, markers, or clip edges. These options apply when positioning the playhead or moving a clip by its start. Markers and clip edges snap only within a small distance on screen. Hold **Shift** while dragging a clip to place it freely. Shift-drag the ruler to select a time range, then choose **Timeline → Fit time selection** or export that range. **Timeline → Track height** adjusts the height of all lanes. The project saves its grid, snap, track height, waveform scale, and transport clock. **Timeline → Transport clock** switches between hours, minutes, seconds, and milliseconds and the bars-and-beats display. **Track settings** assigns a color and output route to each lane.

## Timeline zoom

In **Arrangement** and **Takes & Video**, use **−**, **+**, or **Fit** above the ruler. The zoom buttons use the playhead as their anchor. Hold **Ctrl** on Windows or Linux, or **Command** on macOS, while scrolling over a waveform to zoom around the pointer. Drag the horizontal scrollbar to move through the zoomed range.

At a zoomed-in scale, press and hold the mouse wheel over a waveform or the ruler, then drag left or right to pan. The playhead keeps its position. Left-dragging a clip in Arrangement moves it on the timeline.

During playback or capture, a zoomed waveform scrolls horizontally when the playhead reaches about three quarters of the visible waveform area. Arrangement keeps the track names and controls visible on the left when time scrolls. Dragging the waveform with the middle button or holding the horizontal scrollbar temporarily takes over. **Pause** holds the current view. **Stop** rewinds playback and brings its start into view if needed. Time zoom and track height stay fixed.

Hold **Shift** and scroll over a waveform to resize the track lanes and their peaks together. Scroll up to enlarge them or down to shrink them. Standard Arrangement lanes are 72 logical pixels tall. A lane can fill the available track area, so taller Recorder windows allow taller lanes. In **Arrangement**, **Timeline → Track height → Fill view** takes the selected track to that limit. Scroll vertically to see the other lanes. Choose **Timeline → Waveform height** in Arrangement or **Take options → Waveform height** in Takes & Video to adjust peaks alone at **1×**, **2×**, or **4×**. These controls work during recording and leave audio levels unchanged. Arrangement saves the lane and peak settings when the project is editable. In **Takes & Video**, **Take options → Zoom to edited range** fits the current trim.

For a temporary combined view adjustment, use **Ctrl + Shift + wheel** on Windows and Linux or **Command + Shift + wheel** on macOS. Scrolling up grows the lane and zooms time around the pointer. Once the lane fills the view, further steps zoom time only. Scrolling down retraces the steps. Separate time or lane adjustments start a new sequence.

When a loud waveform fills its lane at **4×**, select **1×** to recover visible peak detail while keeping the current time zoom and lane height.

## Loop takes

Set both loop points, arm the tracks, and choose **Timeline → Record repeated loop passes**. Recorder runs the optional count-in once. While you record, backing playback wraps at the loop endpoint. Press **Stop** to place the passes. Each session keeps one set of continuous source WAVs and stores each pass as an editable clip that references its source range. Recorder selects the newest complete pass by default when one is available and retains the final partial pass.

Select a loop clip and use **Clip → Loop takes** to choose another pass. The change applies to the linked processed, DI, and second-input tracks and is used for playback and export. **Duplicate after clip** copies the selected pass to an independent arrangement clip. Up to 64 passes can be kept per recording session, subject to the project clip limit and Recorder’s 30-minute limit.

## Punch recording

Set the punch start and end using **Timeline → Set loop start at playhead** and **Set loop end at playhead**. Arm the recording lane and choose **Punch record between loop points**. Capture starts at the first point and ends just before the second.

In **Project settings**, set **Punch pre-roll** to one through four bars to hear the arrangement before the punch. **Timeline → Punch record with pre-roll** starts playback at the lead-in, limited by the beginning of the project. The optional project metronome follows the arrangement during the lead-in. The ordinary count-in applies when no pre-roll can play. **Stop** during pre-roll cancels the pass. The new WAVs contain only the captured region, and the clips use the project's existing recording offset and rig latency compensation.

## Sample placement and mixer

The arrangement uses integer sample frames. A bounded 65,536-frame queue stores pre-fader audio from a disk worker. Each track has one mono contribution and two stereo contributions, so the mixer can pan mono and balance stereo within the same track. The audio callback mixes the ready samples, updates faders, and measures levels without locking or opening files. The existing Recorder writer copies raw and processed inputs separately from playback and the click. Additional armed lanes write numbered WAV stems under the same take folder and commit on the same project clock. An overdub advances only for accepted capture frames. If the read-ahead queue is temporarily empty during audition, the transport holds its sample position until the queue refills. During an overdub, a disk stall discards the pending unsynchronized block and finalizes the synchronized prefix.

Recorder aligns each processed WAV with its input before saving. Both rigs can finish rendering the last accepted notes after stop or punch-out without extending the clip. Older projects retain their saved source offsets. If a routing change skips input positions, Recorder fills those positions with the dry signal and reports it. If the device stops before all the audio arrives, Recorder preserves the DI and reports any missing processed frames filled with silence.

The manual recording offset in **Project settings** shifts new clips in project samples. Positive values place clips later. A clip shifted past zero skips the equivalent number of source frames. Use the loopback test in **Audio/MIDI Settings → Diagnostics** with the actual interface setup. In **Project settings**, choose the measured loopback offset to apply its negative in project samples. Changing the active device configuration invalidates the measurement. An offline reamp uses the existing compensated renderer and adds a tail when the selected region reaches the source end.

Mono clips use equal-power panning. At center each output is approximately 3 dB below the mono source. Stereo balance attenuates the opposite channel while retaining unity on the other. An active solo excludes other tracks, and mute takes precedence. Fader, pan, and mute changes ramp over 10 ms and autosave after a brief pause. A group of mixer changes can be undone together.

A track can route directly to Master or through one of four stereo mix groups. Set its output in **Track settings**, then use **Project → Mix groups** to set the subgroup gain, balance, mute, or solo. Group processing applies to arrangement playback and mixdown. The software input monitor retains its own route.

The mixer shows stereo peak bars and holds a full-scale clip indicator for one second of playback. Hover over a meter for peak and RMS readings. The channel and master meters read arrangement playback. Live inputs and the count-in are heard separately, and the footer output meter shows the combined output. Digital clipping can occur above 0 dBFS. Use the master fader to leave headroom when exporting integer WAV or FLAC.

The stereo mixdown uses the saved track and master settings. Aligned stems use the track and group mix and are rendered before the master. Custom stems can omit track and group gain and balance. Clip gain, fades, and mute remain in the rendered audio. Full exports start at project sample zero. Region exports start at the first loop point and stop just before the second, using that same origin and length for every stem. The count-in stays on the monitor path during recording.

## Master output effects

Turn on **Limit** in the Master strip to cap stereo arrangement peaks. It starts off and the project saves the setting. **Project → Master effects** or **Mixer → FX** sets the ceiling from −24 to −0.1 dBFS. The default ceiling is −1 dBFS.

The master can apply optional 12 dB/octave low- and high-cut filters before the limiter. Set the low cut between 20 and 400 Hz and the high cut between 2 and 20 kHz. Enter zero to bypass a filter.

The limiter acts after the master fader and filters and applies the same gain reduction to both channels. It caps sample peaks immediately, recovers with an 80 ms time constant, and adds no delay. Turning it off ramps to the original signal over 10 ms. The master meter shows the limited output and indicates gain reduction. Live input monitoring and the count-in join the hardware output on separate paths.

Playback and mixdown share the master signal path. Each start clears filter and limiter history. Add tail time in **Mixdown options** to let the filter response decay after the selected range. Aligned stems are taken before the master fader and effects.

## Project files and recovery

| Path | Contents |
| --- | --- |
| `project.json` | Versioned manifest with project and track identities, edits, sample rate, mixer, count-in, markers, and loop points. |
| `audio/` | Imported mono or stereo project audio in float WAV. |
| `takes/` | Original Recorder stems, saved rig and automation, reamped WAVs, and temporary `Project Recording.json` journals. |
| `backups/project.previous.json` | Previous valid manifest from before the latest edit. **Project → Open previous saved revision** opens it. |

Closing the standalone window during a take stops capture and keeps the window open while the WAVs finish saving. Recorder places the take and saves the arrangement before the window closes. If the arrangement save fails, its recovery journal stays available for the next launch.

The manifest saves atomically after edits and after a take is placed. Clip edits, undo, and removal leave the original audio files intact. Clip playback stores relative asset paths, a source offset and length, a timeline position, gain, fades, and take identity. A missing audio file prevents playback or export and identifies the asset. Select the affected clip and use **Clip → Relink missing audio source** to update that asset's clips while keeping their edits. A NAM model or IR referenced by a saved rig must remain accessible.

Recorder writes each project journal before capture starts. It contains the original track IDs, timeline position, recording offset, source advances and loop length. New aligned stems use zero source advance. For a wider take it also stores the track ID for each numbered input and the requested DI mode for each rig. On reopen, Recorder looks for journals that still have audio to place. Use **Project → Recover interrupted take** to restore a finalized take or copy readable checkpoint audio and place it at its recorded position. Originals are preserved. Recovery uses the shortest valid checkpoint shared by the available stems. During capture, Recorder refreshes the WAV headers so a restarted app can read the checkpoints. The operating system schedules those writes to storage, and Recorder synchronizes the final WAVs before publishing the take. An interruption or sudden power loss can leave the recovered take shorter than the performance.

Projects use schema 2 for loop take selections, schema 3 for master mute, and schema 4 for a configured master limiter. Schema 5 supports custom meter, extended count-in, pinned track rigs, stereo input lanes, master filters, and group routing. Schema 6 adds explicit hardware inputs. Schema 7 saves the capture format, DI preference, and removed take history. Schema 8 adds Guitar and Bass capture overrides. Older manifests default to 24-bit capture with linked DI, 4/4 with one click per beat, and protection off. Back up the whole project folder and any external rig assets. Use one editing instance per project.

## Export a portable project

Choose **Export → Export portable project** and give the copy an unused folder name. The new folder contains the arrangement, audio for all its clips and loop passes, and the WAV stems, saved rigs, and automation for the associated takes. Recorder publishes `project.json` after the copy finishes. **Cancel export** removes the incomplete copy. Keep the exported folder together when moving it, and open its `project.json` in Recorder on the other machine.

Factory rigs and already bundled assets can be exported without additional selections. If a saved rig or recorded automation refers to an external NAM model or impulse response, choose **Include external files I may share** when you have permission to share the files. Recorder copies those assets beside their saved rig and checks that the files match when loading the relocated project. Missing or changed sources are reported during export or recall. To apply a saved rig in the copy, open the track’s settings and choose **Load saved rig**.

**Save As** and **Duplicate project** use the same copying workflow for local archiving and give the copy a new project identity.

The portable folder represents the current saved arrangement and associated takes. Keep a backup of the original folder for previous revisions, interrupted recordings, and unrelated takes.

## Manage saved takes

In Arrangement, the track settings’ **Take history** lists recorded clips on that lane, including loop passes. It can move to a take, select a loop pass across linked tracks, or audition an edit in isolation. Use **Linked take** from that history or the **Clip** menu to rename, duplicate, or remove the whole take across lanes and loop passes. Duplicating places the copied edits immediately after the original with their relative timing intact. Removing a take asks for confirmation and can be undone. The underlying WAVs remain available on disk.

In **Takes & Video**, use the **Take files** button to rename a saved take, duplicate it as a separate recording, or confirm moving a standalone take to Trash. Renaming keeps the original folder and file paths. Project recordings stay protected from the library’s Trash action.

## MIDI footswitches

With Recorder visible, open **Recorder settings → MIDI footswitches**. Choose an action, select **Learn MIDI switch**, and press a pedal that sends a MIDI note-on or a CC value of 64 or higher. The menu displays the channel and binding. Use **Remove MIDI assignment** to clear it. Assignments are saved in the standalone app's MIDI settings. Recorder drops pending actions when you leave the workspace.

- **Record**, **Play**, **Pause / resume**, and **Stop** follow the on-screen transport for the arrangement or performance take. Use **Play** to resume auditioning a paused take.
- **Arm selected track** toggles the selected project input. **Toggle loop** uses the project's loop points in Arrangement and the backing track's A/B points in Takes & Video. Project arming and loop changes are available while stopped.
- **Previous take** selects the older saved take. **Next take** selects the newer one.
- **Toggle metronome** uses the shared Practice metronome setting. During arrangement playback and overdubs the click follows the project tempo and loop timing. **Tap tempo** sets the project tempo while stopped or the local tempo in Takes & Video. The click is heard in the monitor output and the capture and export taps receive their own audio.

## Keyboard shortcuts

Open Recorder or click its timeline to give it keyboard focus. **Space** starts, pauses, or resumes the current transport. **Ctrl+R** on Windows and Linux or **Command+R** on macOS starts recording when the Record button is available. While a field is active, typing and editing keys stay in that field.

Use **Ctrl** on Windows and Linux or **Command** on macOS for arrangement edits. Edits are available while stopped.

| Keys | Action |
| --- | --- |
| Ctrl/Command+S | Save the project. |
| Ctrl/Command+Z | Undo an edit. |
| Ctrl/Command+Shift+Z or Ctrl/Command+Y | Redo an edit. |
| Ctrl/Command+E | Split the selected clip at the playhead. |
| Ctrl/Command+C, then Ctrl/Command+V | Copy the selected clips and paste them at the playhead, relative to the focused track. Copies stay in the open project. |
| Ctrl/Command+D | Duplicate the selection immediately after the last selected clip. |
| Delete or Backspace | Remove the selected clips from the arrangement. |
| Home | Return to the beginning. |
| Alt+Left or Alt+Right | Go to the previous or next marker. |
| Plus, Minus, or 0 | Zoom in, zoom out, or fit the timeline horizontally in Arrangement and Takes & Video. |
| Up or Down | Select the adjacent track and scroll it into view. |

## Remaining scope

Playback uses rendered tracks. The standalone input limit is 16 enabled channels, with up to two software rig tracks. Linux verified a controlled close and reopen and a real-time 30-minute overdub on a two-channel hardware device using generated audio. Tests still need to cover physical channel ordering and analog overdub alignment, USB disconnect, MIDI footswitches, and extended sessions on other hardware. Native Windows and macOS checks remain open. [Specification](PROFESSIONAL_MULTITRACK_RECORDING_STUDIO.md) · [Verification](../TESTING.md#multitrack-project-verification)
