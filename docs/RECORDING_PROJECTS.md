# Multitrack recording projects

## Record and arrange a song

1. Click **Recorder**, then select **New project** to open an editable session immediately, or press **Record** on the empty arrangement to start recording. Both use a dated session with an armed **Guitar** track in the **Projects** subfolder of your recordings folder. Project edits save automatically. **Project → New project in folder** lets you choose a name and folder. **Open project** reopens a `project.json` file. **Recent projects** lists sessions opened or created on this machine. **Save As** opens an independent copy in a new folder. **Duplicate project** saves a copy and keeps the current project open.
2. A **Guitar** or **Bass** track captures a mono DI from its assigned input and the stereo rig output. The linked DI lane starts muted. Use **Add track** and **Arm** to record other mono lanes or stereo pairs in the same take. **Track settings → Enabled hardware input** changes the assignment. Arming a lane frees any overlapping input assignments. With an open project, choose **Recorder settings → Project settings** to choose 24-bit PCM or 32-bit float WAV and set the default Guitar and Bass recording mode. In each Guitar or Bass lane, open **Track settings → Recording mode** to use the project default, save processed audio with a linked DI, or save processed audio alone. Two armed rigs can use different modes in the same take. Raw input lanes record their assigned inputs.
3. In Arrangement, open **Import audio** and choose **Backing file onto a new track** or **Current Practice backing onto a new track**. Recorder creates a session with an armed Guitar track if needed, then puts the backing on its own track at the playhead. The backing track supports the usual clip edits, mixer controls, and stem export. Recorder copies the source at the project sample rate. Choose **Audio file onto selected track** to import a different clip. Recorder creates an audio lane when no track is selected.
4. Click the ruler to position the playhead. Press **Record** to record over existing playback. Each armed lane draws the audio being written, including the current pass during loop recording. **Pause** holds both playheads. **Stop** finalizes and places the new clips. The transport shows the current save step on both manual and automatic stops. The playhead follows the final recorded position even on a take shorter than a display update. Transport controls become available again after the writer finishes. Set a one- to four-bar count-in, time signature, and metronome subdivisions under **Project settings**. **Timeline → Navigate** moves to the beginning, by one bar, or between markers while stopped.
5. Drag a clip along the timeline or onto a compatible track. Ctrl-click on Windows and Linux or Command-click on macOS to select multiple clips and move, copy, duplicate, or remove them together. Select two partially overlapping clips on one track and choose **Clip → Crossfade selected overlap** to apply complementary fades. Open **Clip** or right-click a clip to split or trim at the playhead, crop to a highlighted range, duplicate, mute, remove, or apply gain and fades. **Project** provides undo and redo. **Timeline** adds and navigates markers, sets loop points, and offers punch recording and repeated loop passes.
6. Adjust gain, pan, mute, and solo from the track header or click the **Mixer** icon to show the docked mixer. Gain is displayed in dB and pan shows center or left and right percentages. The vertical L/R meters show playback peaks and mark clipping in red. Input tracks show **Arm** and **Mon**. Use **Mon** on an armed track to hear its live input. Use **Limit** on the Master strip to cap arrangement peaks. Use **FX** to adjust the master cut filters and limiter ceiling. Open the track’s vertical ellipsis and choose **Track rig** to save the current Studio rig to the track, load its saved rig while staying in Recorder, or open the saved rig in Studio for editing. To keep edits in the project, return to Recorder and choose **Save Studio rig to track**. The editable rig is stored separately from the take’s starting rig and rendered audio. Use **Clip → Reamp DI** for offline reamping.
7. **Export** offers the full arrangement, the region between the loop points, or a highlighted time selection. Choose 16- or 24-bit WAV, 32-bit float WAV, 24-bit FLAC, aligned 24-bit WAV stems, or MP3 with FFmpeg available. **Mixdown options** lets you export selected tracks, choose a sample rate and channel count, normalize to −1 dBFS, add TPDF dither for integer files, add a tail, or bypass the master effects. **Stem options** can combine routed tracks into group stems, export selected lanes, or use unity gain and center pan. Recorder shows progress and **Cancel export** discards incomplete output. Stem export follows track gain, pan, clip edits, mute, and solo, with the master gain excluded for remixing. **Export portable project** copies the whole arrangement and its project files.

Playback and recording require the device to run at the project rate. Supported project rates are 44.1, 48, 88.2, and 96 kHz. A project starts with a 16-track limit. **Project settings** allows up to 32 tracks. The arrangement limit is one hour and each continuous take, including its loop passes, is limited to 30 minutes. Recorder supports up to 16 enabled hardware inputs. Input numbers follow the order of the enabled channels in **Audio/MIDI Settings → Devices**. Stereo lanes use consecutive enabled slots. On a device with more than two enabled inputs, use the **Mono input** or **Stereo inputs** submenu to add a lane with its assignment already set. The input mute leaves the project audible while muting live guitar monitoring. Choose **Takes & Video** or select a saved take to use the performance timeline and its audio and video tools. **Arrangement** brings back the open project at its playhead. Both timelines share the transport and camera preview. The separate backing player, with speed, pitch, and A/B controls, is in **Takes & Video**. Use the performance timeline to capture audio and video together.

To bring in a performance, select a saved take and choose its audio source, then use **Add to Arrangement**. Recorder copies the source audio into the project at its playhead. The arrangement uses imported audio for overdub playback. **Play with Record** in the backing pane applies to performance takes.

Use **Go to start** or **Go to end** in the shared transport to stop playback and move the playhead to either boundary. Arrangement uses the project start and the end of its last clip. Takes & Video uses the start and end of the saved edit. The controls are unavailable while recording.

## Record parallel paths

Before recording a Guitar or Bass rig, right-click a Studio path label. Select **Record path before fader** for individual returns and **Record merge output** for the sum of a group. These selections apply to the primary processed rig. Each tap adds one stereo WAV and one audio track per take. Leave room for the selected tracks and any linked DI under the project track limit.

The new tracks start muted so they do not double the processed mix. Mute the processed track and unmute the parts you want to remix. Path clips include the effect chain and manual offset. Pan, solo, mute and return gain affect the merge recording. The [routing guide](SIGNAL_ROUTING.md#recording-taps) shows where each tap sits. Project recovery uses the tap selection saved at record start. Portable export includes the recorded audio.

## Start from a template

**Project → Session templates** creates a disarmed Solo over backing, Double-tracked rhythm or Guitar plus vocal session with the current Studio rig. Check channel assignments before arming. Record rhythm left and right separately. Use **Save audio-free project copy** to reuse a layout with its rig assets. The ordinary automatic project still starts with Guitar armed.

## Remove a track

With the Arrangement transport stopped, open **…** on the track, choose **Remove track**, and confirm. This removes that lane and its clips. Other lanes keep their clips, including linked takes, and the source WAVs stay on disk. Use **Project → Undo** to restore the removed lane and its clips.

## Monitor an armed input

For an armed track, cycle the monitor button in its header or mixer, or select the mode in **Track settings**. Guitar and bass default to Auto. Raw inputs default to Off. The global input mute still applies. Use headphones when monitoring a microphone.

| Mode | Stopped or ordinary overdub | Playback and punch rolls | Inside punch |
| --- | --- | --- | --- |
| Off | No software input | Existing clips | No replacement monitor |
| Auto | Live input | Existing clips | Live input |
| On | Live input | Live input plus existing clips | Live input |

The punch silences the old section on its target lanes only. Choose **Project → Monitor in mono** to check the combined monitor without changing the stereo file. This switch resets when switching projects.

To play two rigs at once, assign the Guitar or Bass lanes to different enabled inputs. The first armed rig track uses the current Studio controls. For the second track, configure its tone in Studio and choose **Track settings → Track rig → Save Studio rig to track**. Arm both tracks and select **Auto** or **On** on each one you want to hear. If needed, load the first track's saved rig back into Studio. The second track uses its prepared saved rig for monitoring and takes. Recorder saves both stereo outputs separately and aligns each one using its own active DSP latency. The current simultaneous limit is two rigs, alongside the remaining raw input tracks.

The track fader, pan, mute, and solo apply to the live monitor signal. Monitor gain changes use a 10 ms ramp. Punch gates change on the selected samples. The project master fader affects arrangement playback. The app’s global input mute controls the live monitor. You can select **Off** and use your interface’s direct monitor to hear its dry input without hearing the app's processed signal at the same time.

The Recorder captures the incoming audio and rig output before the monitor faders. Arrangement **Play** auditions the saved mix so you can judge the take through its current track and master settings. Opening the performance-take timeline restores regular Studio monitoring. An active project recording retains its monitor settings if you leave the Recorder view.

To compare a guitar take with the live Studio tone, open the take’s `Processed.wav` directly or solo the Guitar lane with its clip and track gain at 0 dB, centered balance, and the linked DI muted. Route the lane directly to Master and set the Master fader to 0 dB with filters and limiting off. The WAV includes the Studio output gain, Clean Blend, and output protection settings used during capture. Project clip edits and group and master processing apply during Arrangement playback. For the live comparison, listen to the app’s software monitor with the interface’s dry direct monitor turned down.

## Independent headphone mix

In the standalone audio settings, enable four outputs in device order. Route the third and fourth enabled channels to the headphone amplifier and start with its volume low. With playback stopped, choose **Project → Headphones and click on outputs 3 + 4**. This moves the project click and count-in from the main mix to the headphones. Devices with fewer than four active outputs keep a single mix.

Set **Headphones 3 + 4 pre-fader** in **Track settings** for each track you want to hear. Sends start at zero. The amber meter shows that track’s playback send peak. The blue meter shows the Hall send. Track trim, polarity, mute, solo, group mute and armed input monitoring still apply. Changing the main fader, balance, automation, group volume, Hall or master mute leaves the headphone level alone. Lower the hardware volume before changing routing.

The project saves each send amount. Re-enable the output pair after opening a project or restarting the device. The cue mix never enters the recorded stems or exported audio.

## Reamp a project take

Select a recorded DI or a numbered stem on a raw input lane, then open **Clip → Reamp DI**. **Loop DI through Studio** plays the clip through the editable Studio rig so you can hear changes as you make them. Use **Stop DI** in the Studio toolbar to return to your live input. For a linked DI and processed take, use **Compare with original at matched level** and switch between **Play matched original** and **Play matched reamp** in the same menu. The comparison uses up to 15 seconds of their shared range.

To keep a render, choose **Current Studio rig**, **Saved track rig**, or **Original take rig**. The primary DI also offers **Original rig with recorded changes** when it has a capture timeline. In **Takes & Video**, **Render with recorded rig changes** starts from that take’s own saved rig.

Recorder shows render progress and offers **Cancel reamp**. A completed render goes to a new arrangement lane. It keeps the selected clip’s position and edits and adds the reamp tail when the region reaches the end of its source. The render uses an independent DSP instance. The live Studio rig and original WAVs stay available. Playback uses the rendered audio and applies recorded automation during render when selected. When a recorded rig change alters DSP latency, the renderer aligns each interval to the DI. It blends overlapping samples and bridges gaps at the transition while preserving the clip length and placement. The second live rig uses its saved settings for the take and supports reamping from that snapshot.

On a linked DI, use **Clip → Reamp DI → Pin current rig as A**, change Studio to B, then choose **Compare A and Studio B solo** or **Compare A and Studio B in mix**. In the mix, the matched phrase replaces the audible stereo original through the same routing. The two previews share peak attenuation. Rebuild the comparison after editing the mix. Switch matched versions over the same phrase, up to 15 seconds. The match is for audition only. Render A or B to a separate lane at its original gain. Use **Render entire DI lane through Studio** for a continuous pass with one effect history across edits. Mute the previous processed lane when comparing the rendered lane in the arrangement.

Choose **Render DI lane with recorded pedals** to replay wah, volume and pitch positions through the current Studio rig. Enable the corresponding effects in Studio. Each phrase restores the last position in both effect banks at the source cut. Later movements follow the new phrase position. The incoming phrase controls the pedals from its start, including during a crossfade. This option requires the original primary DI, starting rig and a readable pedal recording for each contributing take. It keeps the Studio effect chain throughout. Use **Render entire DI lane through Studio** to ignore recorded pedal movements.

## Live rig and freeze

Select a **Dry DI.wav** phrase and use **Clip → Reamp DI → Add live rig lane with 4 s tail**. The new lane uses an independent copy of the Studio rig. Mute the printed guitar if you want to hear the new tone alone. The waveform represents the source DI. The project includes four seconds of rig output after the phrase with a final 10 ms fade. Long delays can exceed this window. Use a full offline render for longer decays.

Select the new clip and choose **Freeze live rig** to render a stereo float cache. The track subtitle changes to **Frozen rig**. Volume, balance, send envelopes, channel mute, routing and master processing remain editable. **Unfreeze rig** restores processing. **Use Studio rig and unfreeze** saves a fresh rig. Changing a source edit or dependency, or losing the cache, stops playback with a request to unfreeze or rebuild. Older cache files can remain for undo. A portable copy carries the source and saved rig and reopens unfrozen.

One live lane with one mono clip is supported. Use the original DI lane for comping. Starting playback late in a phrase takes time because the rig needs the earlier audio to reconstruct its state. Short loops reuse that work on subsequent passes. The cache holds up to about 43.7 seconds at 48 kHz or 21.8 seconds at 96 kHz, including any overlapping tail. Freeze before recording over an expensive rig, seeking repeatedly or using a longer loop. Canceling a freeze leaves the previous version available.

## Grid and snapping

**Timeline → Ruler and grid** switches between seconds, bars, and quarter, eighth, or sixteenth notes. The bar grid follows the meter. **Project settings** supports 1–12 beats per bar with half, quarter, eighth, or sixteenth notes as the beat unit. Set up to four click pulses per beat. BPM remains in quarter notes per minute. Changing the tempo moves the grid lines while existing clips keep their original sample positions and lengths.

**Timeline → Snap to** enables snapping to the grid, markers, or clip edges. These options apply when positioning the playhead or moving a clip by its start. Markers and clip edges snap only within a small distance on screen. Hold **Shift** while dragging a clip to place it freely. Shift-drag the ruler to select a time range, then choose **Timeline → Fit time selection** or export that range. **Timeline → Track height** adjusts the height of all lanes. The project saves its grid, snap, track height, waveform scale, and transport clock. **Timeline → Transport clock** switches between hours, minutes, seconds, and milliseconds and the bars-and-beats display. **Track settings** assigns a color and output route to each lane.

Shift-drag the ruler and choose **Timeline → Song regions → Name time selection**. Selecting a saved region moves the playhead and restores the range. **Audition** plays it once from its first sample, leaving the edit selection and saved loop alone. The playhead stops at the exclusive end while any shared Hall return decays. **Loop** sets the loop points and enables looping. The export menu lists regions inside the arrangement.

**Clip → Link aligned take edits** groups active channels with the same take, pass and boundaries. Moving, splitting, trimming, duplicating, slipping, nudging and setting fades can affect the entire group. Gain, mute and deletion use the explicit selection. **Clip gain and fades** accepts signed sample nudges and absolute source offsets. The source offset change is relative for linked partners. Locked clips block affected edits. To duplicate a time selection, pick the clips or track, Shift-drag the ruler and use **Timeline → Copy time selection**. Duplicate after the range or copy to the playhead, with or without the gain, balance and send envelopes. The command checks every destination before committing.

**Timeline → Tempo and meter at playhead** sets a downbeat at the current sample. It can start a new measure partway through the previous bar. Use **Jump to tempo change** to revisit or remove a change. Project settings control the initial tempo and meter. The ruler, bar navigation, tap tempo, click and musical rolls follow the current section. The arrangement stays at project speed.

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

For a composite, zoom to the loop and choose **Clip → Show take lanes** on a recorded pass. The upper row shows the composite. Drag across a lower row to promote that interval on every linked channel. Up to four source rows appear per page. The menu also supports **Promote time selection**. Choosing a whole pass clears local choices. **Clip → Project phrase crossfades** adds 2, 5, 10 or 20 ms of linear overlap where a pass changes and a contiguous outgoing handle exists. It leaves locked edges and manual fades alone. Choose Off for exact cuts. Undo and redo work on the entire edit. Missing or short linked audio, locks and splits through fades block promotion.

## Punch recording

Set the punch start and end using **Timeline → Set loop start at playhead** and **Set loop end at playhead**. Arm the recording lane and choose **Punch record between loop points**. These points define the audible replacement.

Set pre-roll and post-roll independently in **Project settings**. Choose up to four bars, sixteen beats or sixteen seconds. Session templates start with two bars before and one after. Available pre-roll carries count-in clicks over the existing arrangement. With no pre-roll, including at project zero, count-in plays before the project clock advances. Enable the ordinary metronome for clicks throughout.

Choose **Timeline → Punch crossfades** before recording. **Off** keeps hard cuts. The 2, 5, 10 and 20 ms settings blend the original and replacement inside the punched interval. Existing clips that cross the boundaries supply the overlap. Where there is no original, the new recording fades from or to silence. Each fade uses at most half the usable replacement and shortens to fit the original source. This setting affects future punches. The monitor switches at the selected samples and the captured WAVs remain unchanged.

The WAVs retain both rolls as hidden handles. Only the selection from the first sample up to the exclusive end is placed, subject to the project offset and available input. Original audio outside that intersection stays intact. Stopping before the selection leaves the old placement. An interrupted replacement that covers part of the selection is labeled Partial. Use **Project → Undo edit** to restore the previous arrangement. Unlock affected clips or move the boundary outside a fade if Recorder declines the split.

## Sample placement and mixer

The arrangement uses integer sample frames. A bounded 65,536-frame queue stores pre-fader audio from a disk worker. Each track has one mono contribution and two stereo contributions, so the mixer can pan mono and balance stereo within the same track. The audio callback mixes the ready samples, updates faders, and measures levels without locking or opening files. The existing Recorder writer copies raw and processed inputs separately from playback and the click. Additional armed lanes write numbered WAV stems under the same take folder and commit on the same project clock. An overdub advances only for accepted capture frames. If the read-ahead queue is temporarily empty during audition, the transport holds its sample position until the queue refills. During an overdub, a disk stall discards the pending unsynchronized block and finalizes the synchronized prefix.

Recorder aligns each processed WAV with its input before saving. Both rigs can finish rendering the last accepted notes after stop or punch-out without extending the clip. Older projects retain their saved source offsets. If a routing change skips input positions, Recorder fills those positions with the dry signal and reports it. If the device stops before a rig finishes, Recorder keeps the captured DI and reports the missing processed range in zero-based take frames. The processed WAV contains silence in that range to keep file lengths aligned. The arrangement excludes those frames, so a punch leaves the earlier performance audible there. For a loop, the most recent complete processed pass is preferred. Use the saved DI to reamp the missing ending.

Near the end of the hour, a normal overdub stops when the playhead or the shifted clip reaches the limit, whichever comes first. A punch must overlap the selection after the recording offset is applied. If the offset puts the entire take out of range, Recorder asks you to adjust it or move the recording position before writing audio.

The manual recording offset in **Project settings** shifts new clips in project samples. Positive values place clips later. A clip shifted past zero skips the equivalent number of source frames. Use the loopback test in **Audio/MIDI Settings → Diagnostics** with the actual interface setup. In **Project settings**, choose the measured loopback offset to apply its negative in project samples. Changing the active device configuration invalidates the measurement. An offline reamp uses the existing compensated renderer and adds a tail when the selected region reaches the source end.

Mono clips use equal-power panning. At center each output is approximately 3 dB below the mono source. Stereo balance attenuates the opposite channel while retaining unity on the other. An active solo excludes other tracks, and mute takes precedence. Fader, pan, and mute changes ramp over 10 ms and autosave after a brief pause. A group of mixer changes can be undone together.

A track can route directly to Master or through one of four stereo mix groups. Set its output in **Track settings**, then use **Project → Mix groups** to set the subgroup gain, balance, mute, or solo. Group processing applies to arrangement playback and mixdown. The software input monitor retains its own route.

The mixer shows stereo peak bars and holds a full-scale clip indicator for one second of playback. The blue third column measures that channel’s post-fader Hall send. Hover for stereo peak, RMS and send levels in dBFS. At the end of playback the playhead holds through a 1.8-second Hall decay. Set the export tail separately. The channel and master meters read arrangement playback. Live inputs and the count-in are heard separately, and the footer output meter shows the combined output. Digital clipping can occur above 0 dBFS. Use the master fader to leave headroom when exporting integer WAV or FLAC.

The stereo mixdown uses the saved track and master settings. Aligned stems use the track and group mix and are rendered before the master. Custom stems can omit track and group gain and balance. Clip gain, fades, and mute remain in the rendered audio. Full exports start at project sample zero. Range exports start at the selected first frame and stop just before the end frame, using that same origin and length for every stem. The count-in stays on the monitor path during recording.

Open **Track settings → Automation** to enter sample-based volume, balance and post-fader Hall send points. Read interpolates points. Off retains them while using static controls. The amber curve shows relative gain. Choose Touch level, Touch balance or Touch Hall send and save the mode. During arrangement playback, drag vertically on the marked track. The red line shows the armed envelope. Release returns to Read over 10 ms and saves the gesture as one edit for the next cue. A gesture ends on release, transport stop, a detected loop wrap or reaching the point budget. Touch arming lasts only in this editor. Select Read to disarm. Track trim and polarity affect the arrangement. Mute and solo gate new sends as well as the direct signal. All sends share one wet return.

For a REAPER transfer, import one aligned set at the same project position, at unity gain with time stretching disabled. Use individual tracks or combined groups and include **Hall Return.wav** exactly once when present. The set excludes master processing. Nonlinear master processing can change the result. The separate **Dry DI stems** command includes muted mono DI lanes before their faders and writes float WAVs with clip edits intact. Keep those files out of the summable set. Each folder includes `manifest.json` with origin, rate, duration, layout, source names, processing and project tempo and meter.

**Export mix → Batch export** previews up to four outputs from the same arrangement. Enable each row and choose the range, source, format, name and folder. Select a shared cut or tail of up to ten seconds. A name conflict blocks the whole batch before rendering. If interrupted later, completed rows stay on disk. The stem manifest carries absolute project-frame tempo changes. Subtract the origin when positioning changes relative to the exported files.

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

Recorder buffers two to four seconds of project audio for the disk writer, depending on the active inputs and rigs. A long storage stall can still fill the buffer. If Recorder stops early, check the take length and the stop message before continuing. Keep large file transfers and repeated exports off a busy recording drive.

After **Stop**, the transport shows which save step is still running. **Syncing WAV files to disk...** can take longer on a busy drive. Wait for the save result before starting another take or disconnecting storage.

Closing the standalone window during a take stops capture and keeps the window open while the WAVs finish saving. Recorder places the take and saves the arrangement before the window closes. If the arrangement save fails, its recovery journal stays available for the next launch.

Rename the project in **Project → Project settings → Project name**. The folder stays in place. The manifest stores `createdAtMs` and `modifiedAtMs` as UTC milliseconds since the Unix epoch. An older project without dates gets both on its next successful save. Undo and revision restore keep the creation date and update the save time. Portable export keeps the identity and creation date. **Save As**, **Duplicate project**, template copies and recovered copies start independent histories.

The manifest saves atomically after edits and after a take is placed. Clip edits, undo, and removal leave the original audio files intact. Clip playback stores relative asset paths, a source offset and length, a timeline position, gain, fades, and take identity. A missing audio file prevents playback or export and identifies the asset. Select the affected clip and use **Clip → Relink missing audio source** to update that asset's clips while keeping their edits. A NAM model or IR referenced by a saved rig must remain accessible.

Recorder writes each project journal before capture starts. It contains the original track IDs, timeline position, recording offset, source advances and loop length. New aligned stems use zero source advance. For a wider take it also stores the track ID for each numbered input and the requested DI mode for each rig. On reopen, Recorder looks for journals that still have audio to place. Use **Project → Recover interrupted take in a copy** to open a sibling project with its own identity. This can restore a finalized take or copy readable checkpoint audio and place it at its recorded position. An intermediate repair folder may appear under the source takes directory. The original journal and source files remain available. Recovery uses only the streams requested for that take at the saved project sample rate. A readable finished WAV takes priority over a partial file. If the guitar recording is missing, a surviving microphone or second rig can still be restored. The copy ends at the shortest verified length shared by the available streams. The report names unavailable streams and lists the inclusive, zero-based frame ranges left only in longer originals. The last note may still be incomplete. The writer updates the WAV headers after the first completed write, then aims to refresh them every 250 ms as audio arrives. Disk stalls can delay these checkpoints. The operating system schedules those writes to storage, and Recorder synchronizes the final WAVs before publishing the take. An interruption or sudden power loss can leave the recovered take shorter than the performance.

Projects use schema 2 for loop take selections, schema 3 for master mute, and schema 4 for a configured master limiter. Schema 5 supports custom meter, extended count-in, pinned track rigs, stereo input lanes, master filters, and group routing. Schema 6 adds explicit hardware inputs. Schema 7 saves the capture format, DI preference, and removed take history. Schema 8 adds Guitar and Bass capture overrides. Schema 9 covers new roll units and post-roll, On monitoring, named regions, locks, phrase choices, crossfades, review labels, tempo changes and automation. Schema 10 identifies a live rig lane and an optional frozen cache. Schema 11 saves nonzero headphone sends as linear fractions from 0 to 1. Missing sends default to zero. Journal schema 6 includes the exclusive punch window. Schema 7 records the accepted input length and each rendered rig length when a drain is interrupted. The checkpoint WAV headers carry the recoverable lengths. A missing processed stream leaves surviving DI on its linked lane, muted by default. Older manifests default to 24-bit capture with linked DI, 4/4 with one click per beat, and protection off. Back up the whole project folder and any external rig assets. Use one editing instance per project.

Arm an available input to see the estimated **Disk** minutes next to the project name. The estimate counts each stored mono or stereo channel, including both rigs and each enabled DI. It uses the project rate and sample size, with a 16 MiB reserve. **Disk low** means less than two minutes remain. **Disk space unknown** means the volume did not report usable capacity. The estimate can exceed the 30-minute limit per take.

While stopped, changing an armed lane or the capture format recalculates the estimate using the latest free-space reading. The recording worker checks the target independently at startup and during capture. Other writes and separate video files can reduce available time. Wait for the saved notice before disconnecting storage. If a required WAV fails its final disk sync, Recorder identifies the file and keeps partial stems for recovery.

If **Take saved early because the disk buffer filled** appears, the recording ends at the last complete input block the queue accepted. The recorder still collects the delayed rig output for those frames while the device runs. Check the end of the take before continuing. If the device also stops, a separate warning identifies missing processed audio. Reduce disk activity or choose a faster recording volume before retrying.

## Export a portable project

Choose **Export → Export portable project** and give the copy an unused folder name. The new folder contains the arrangement, audio for all its clips and loop passes, and the WAV stems, saved rigs, and automation for the associated takes. Recorder publishes `project.json` after the copy finishes. **Cancel export** removes the incomplete copy. Keep the exported folder together when moving it, and open its `project.json` in Recorder on the other machine.

Factory rigs and already bundled assets can be exported without additional selections. If a saved rig or recorded automation refers to an external NAM model or impulse response, choose **Include external files I may share** when you have permission to share the files. Recorder copies those assets beside their saved rig and checks that the files match when loading the relocated project. Missing or changed sources are reported during export or recall. To apply a saved rig in the copy, open the track’s settings and choose **Load saved rig**.

**Save As** and **Duplicate project** use the same copying workflow for local archiving and give the copy a new project identity.

The portable folder represents the current saved arrangement and associated takes. Keep a backup of the original folder for previous revisions, interrupted recordings, and unrelated takes.

## Manage saved takes

In Arrangement, the track settings’ **Take history** lists recorded clips on that lane, including loop passes. It can move to a take, select a loop pass across linked tracks, or audition an edit in isolation. Use **Linked take** from that history or the **Clip** menu to rename, duplicate, or remove the whole take across lanes and loop passes. Duplicating places the copied edits immediately after the original with their relative timing intact. Removing a take asks for confirmation and can be undone. The underlying WAVs remain available on disk.

In **Takes & Video**, use the **Take files** button to rename a saved take, duplicate it as a separate recording, or confirm moving a standalone take to Trash. Renaming keeps the original folder and file paths. Project recordings stay protected from the library’s Trash action.

## Temporary idea capture

With Arrangement stopped, select a guitar or bass track. Under **Project**, choose **Retain 30 s of dry input** for the displayed hardware input. **IDEA ON** identifies that input in the transport. This is off by default and has no saved preference. Only the selected mono input is retained in memory. **Save last idea as muted DI** ends capture and writes a 32-bit float take on a new muted lane at the cursor. The start moves earlier if needed to fit the one-hour limit. Select that clip for reamping. Disabling, changing the input or audio device, cueing the arrangement, closing or switching projects, or leaving Arrangement discards the unsaved buffer.

## Practice intervals

In Practice, enable A/B, stop the backing, and open the speed menu. Choose **Rest after A/B loop** for a pause of 1, 2, 4 or 8 seconds. Choose **Raise speed 5% up to 100%** for an increase of five percentage points after 1, 2, 4 or 8 passes below normal speed. Keep pitch uses the existing backing player. Playback waits for the speed change to finish on the loader, which can extend the interval. These temporary settings apply to manual playback. Linked recording cancels the progression and rests. The project clock stays at its recorded rate.

## MIDI footswitches

With Recorder visible, open **Recorder settings → MIDI footswitches**. Choose an action, select **Learn MIDI switch**, and press a pedal that sends a MIDI note-on or a CC value of 64 or higher. The menu displays the channel and binding. Use **Remove MIDI assignment** to clear it. Assignments are saved in the standalone app's MIDI settings. Recorder drops pending actions when you leave the workspace.

- **Record**, **Play**, **Pause / resume**, and **Stop** follow the on-screen transport for the arrangement or performance take. Use **Play** to resume auditioning a paused take.
- **Arm selected track** toggles the selected project input. **Toggle loop** uses the project's loop points in Arrangement and the backing track's A/B points in Takes & Video. Project arming and loop changes are available while stopped.
- **Previous take** and **Next take** step through passes on a selected Arrangement loop clip or through saved takes in Takes & Video.
- **Keep selected take** and **Favorite selected take** toggle a label on the selected stopped pass and its linked channels. **Drop project marker** uses the stopped cursor or playback position. **Retry arrangement loop** starts a fresh loop with one armed input while stopped. Earlier passes inside the range are muted after a successful retry. Undo restores the prior arrangement. Unlock or move partially overlapping sources first. Each of these switches ignores repeats within 100 ms.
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

Playback normally uses rendered tracks. One mono DI phrase can run through a live rig. The standalone input limit is 16 enabled channels, with up to two software rig tracks. Linux verified a controlled close and reopen and a real-time 30-minute overdub on a two-channel hardware device using generated audio. The [UMC204HD test](../TESTING.md#silent-umc204hd-duplex-check) matched both physical input streams to the recorded files and tested controlled close and reopen with all outputs silent. Jack-to-channel mapping, analog overdub alignment, USB cable removal, MIDI footswitches and extended sessions on other hardware remain unverified. Native Windows and macOS checks remain open. [Specification](PROFESSIONAL_MULTITRACK_RECORDING_STUDIO.md) · [Verification](../TESTING.md#multitrack-project-verification)
