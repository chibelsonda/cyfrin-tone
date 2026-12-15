# CYFRIN TONE — PROFESSIONAL MULTITRACK RECORDING STUDIO

Act as a principal software architect, senior C++20 developer, JUCE developer, digital signal processing engineer, recording engineer, and professional audio software UI/UX designer.

Extend the existing Cyfrin Tone application with a complete, professional multitrack audio recording studio designed specifically for guitarists, bassists, instrumental musicians, and songwriters.

Use the original `IMPLEMENTATION_GUIDE.md` as the authoritative project specification and extend its Recording and Practice Studio requirements.

The objective is to allow musicians to record, arrange, edit, reamp, mix, and export complete guitar-based songs without leaving Cyfrin Tone.

Use professional recording software such as REAPER, Studio One, Logic Pro, and AmpliTube as references for recording workflows, usability, stability, and visual quality.

Maintain an original product identity.

Do not attempt to recreate an unnecessarily complex full-featured DAW.

## 1. Primary development priorities

Preserve the original Cyfrin Tone priorities:

1. Exceptional audio quality.
2. Real-time audio stability and low latency.
3. Excellent user experience.
4. Professional and realistic graphical interfaces.
5. Clean, maintainable, and scalable architecture.

Recording reliability and preservation of recorded performances are critical requirements.

Never sacrifice recording accuracy, audio quality, or real-time stability for visual appearance.

## 2. Inspect the existing codebase

Before implementation:

- Read `AGENTS.md`.
- Read `IMPLEMENTATION_GUIDE.md`.
- Read the existing architecture, DSP, testing, performance, and implementation status documentation.
- Inspect the existing recording functionality.
- Inspect the audio engine, signal graph, device management, preset system, parameter architecture, and transport functionality.
- Inspect the existing JUCE components and UI design system.
- Identify reusable recording, playback, waveform, and audio file components.
- Identify architectural limitations that may affect multitrack recording.

Follow the actual project structure rather than assuming specific classes or files already exist.

Preserve existing functionality and avoid unnecessary architectural rewrites.

Do not create a second, incompatible audio processing engine.

## 3. Technology stack

Use the existing project technologies:

- Modern C++20.
- Native JUCE components.
- JUCE audio formats and audio device modules.
- Existing custom DSP engine.
- Existing Neural Amp Modeler integration.
- Existing cabinet convolution implementation.
- CMake and Ninja.
- Standard C++ threading primitives.
- Existing serialization and persistence mechanisms.

Use JUCE facilities where appropriate, but introduce custom implementations when existing components cannot satisfy professional recording requirements.

Do not use Electron, HTML, CSS, JavaScript, WebView, or browser-based recording interfaces.

Do not introduce cloud dependencies.

The entire recording studio must work offline.

## 4. Multitrack recording architecture

Implement a dedicated multitrack recording subsystem integrated with the existing audio engine.

Support:

- Multiple audio tracks.
- Simultaneous recording from available physical inputs.
- Sequential overdubbing.
- Mono and stereo audio tracks.
- Independent track inputs.
- Independent track recording modes.
- Track arming.
- Input monitoring.
- Timeline playback.
- Track mixing.
- Master output processing.
- Sample-accurate transport positioning.
- Recording latency compensation.
- Background audio file reading and writing.

Initially support 16 audio tracks, excluding the master channel.

Make the track limit configurable within documented and tested resource constraints.

Do not hardcode the architecture around exactly 16 tracks.

The number of simultaneous recording inputs must depend on the capabilities of the selected audio interface.

For example, a two-input audio interface should allow recording two independent physical input channels while previously recorded tracks continue playing.

## 5. Supported track types

Implement the following track roles.

### A. Processed Guitar Track

Records the guitar signal after the selected effects chain.

The recorded audio should contain the audible processing from applicable:

- Noise gates.
- Compressors.
- Overdrive and distortion.
- Amplifiers.
- Neural captures.
- Speaker cabinets.
- Equalizers.
- Modulation.
- Delay.
- Reverb.

Do not unintentionally include backing tracks, metronome audio, or unrelated playback tracks in the recorded guitar signal.

### B. Dry Guitar Track (DI)

Records the original guitar input before amplifier and effects processing.

Preserve sufficient headroom for future reamping.

Clearly distinguish any unavoidable interface gain and input calibration from effects processing.

### C. Dual Guitar Recording

Allows simultaneous recording of dry and processed guitar signals.

One recording operation should create two linked audio recordings:

- Dry mono DI recording.
- Processed mono or stereo recording.

Both recordings must use the same transport reference and associated take identifier.

The dry recording should be excluded from normal audible playback by default to prevent doubled guitar signals.

### D. Bass Track

Supports dry and processed bass recording using the existing bass amplifier and effects architecture.

### E. Microphone Track

Supports vocals, acoustic guitars, and other microphone-based instruments.

Allow appropriate input selection, gain staging, monitoring, and optional available effects.

### F. Backing Track

Imports existing instrumental backing music.

Support independent volume, pan, mute, solo, looping, and playback positioning.

### G. General Audio Track

Supports imported and recorded mono or stereo audio files.

### H. Reamped Track

Contains audio generated by processing a previously recorded DI through a selected guitar rig.

### I. Master Channel

Combines the audible tracks into the final stereo mix.

The master channel must not be treated as an ordinary recordable track unless an explicit master recording or bounce operation is implemented.

Use a shared audio-track architecture with configurable roles and capabilities.

Do not create unnecessary separate DSP implementations for every track type.

## 6. Simultaneous dry and processed recording

This is a core feature of Cyfrin Tone.

Implement the following audio flow:

Physical Guitar Input
→ Dry DI Capture

Physical Guitar Input
→ Guitar Effects Engine
→ Processed Guitar Capture

Both recordings
→ Linked Multitrack Takes

The live processed signal should also be available for software monitoring.

Requirements:

- Capture both signals during the same recording operation.
- Maintain sample-accurate timing relationships.
- Account for actual processing latency.
- Preserve the original DI recording.
- Associate both recordings with the same take identifier.
- Store the complete effects configuration used during recording.
- Preserve references to required NAM models and impulse responses.
- Allow independent playback and export.
- Allow reamping without requiring the guitarist to perform the original take again.

If the effects configuration changes during recording, document how those changes are represented in the recording metadata.

Do not claim that a single initial preset snapshot can reproduce an automated or subsequently modified performance exactly.

## 7. Individual guitar rigs per track

Allow each guitar and bass track to maintain an associated effects configuration.

Examples:

Rhythm Guitar Left:
Noise Gate → Overdrive → High-Gain Amplifier → 4x12 Cabinet

Rhythm Guitar Right:
Noise Gate → Distortion → British Amplifier → 4x12 Cabinet

Lead Guitar:
Compressor → Overdrive → Aurora 100 → Cabinet → EQ → Delay → Reverb

Clean Guitar:
Compressor → Clean Amplifier → Chorus → Hall Reverb

Bass Guitar:
Compressor → Bass Amplifier → Bass Cabinet

Selecting a track and opening its rig must allow the user to edit the associated configuration through the existing Studio workspace.

Distinguish between:

- The rig used for the original recording.
- The current editable track rig.
- The rig selected for live input monitoring.
- The rig selected for reamping.

Changing a track's associated rig must not silently modify previously rendered processed audio.

Initially prioritize efficient rendered-track playback.

Do not continuously process every recorded guitar track through an active amplifier simulation unless the user explicitly enables non-destructive live effects processing.

Support multiple concurrent live rigs only when the architecture and measured CPU budget permit.

## 8. Recording transport

Implement a shared transport controller.

Support:

- Record.
- Play.
- Pause.
- Stop.
- Return to beginning.
- Seek.
- Fast forward.
- Rewind.
- Previous marker.
- Next marker.
- Loop playback.
- Loop recording.
- Punch-in recording.
- Punch-out recording.
- Count-in.
- Metronome.
- Tap tempo.

Provide:

- Current timeline position.
- Recording duration.
- Playback duration.
- Bars and beats display.
- Hours, minutes, seconds, and milliseconds display.
- BPM.
- Time signature.
- Loop region indicators.
- Recording state indicators.

Define explicit transport states and valid transitions.

Ensure the same transport reference is used by audio playback, recording, timeline rendering, markers, metronome, and session editing.

Prevent conflicting operations during recording.

For example, do not allow a destructive session replacement while audio is being written.

## 9. Overdub recording

Allow guitarists to record new performances while listening to existing tracks.

Example workflow:

1. Import a backing track.
2. Record rhythm guitar.
3. Record a second rhythm guitar.
4. Record melodic lead guitar.
5. Record additional harmonies.
6. Record bass.
7. Mix and export the finished song.

Requirements:

- Existing tracks remain synchronized.
- Recording starts at the selected playhead position.
- Previously recorded clips remain intact.
- Playback and recording occur simultaneously.
- New recordings are aligned to the project timeline.
- Monitoring does not unintentionally duplicate the incoming guitar signal.
- Recording does not unintentionally capture existing playback tracks.

Ordinary multitrack overdubbing must create independent audio clips rather than destructively mixing new performances into existing source files.

## 10. Take management

Implement professional take management.

Support:

- Multiple takes per track.
- Automatic take numbering.
- Take names.
- Recording timestamps.
- Take duration.
- Active take selection.
- Take auditioning.
- Take duplication.
- Take deletion with appropriate confirmation.
- Linked dry and processed takes.
- Loop-recorded takes.
- Take history.

Use stable UUIDs for tracks, clips, recordings, takes, and recording sessions.

Keep the original recordings unchanged.

Allow users to select the best recorded performance.

Provide a simple take-selection interface before considering advanced comping systems.

## 11. Reamping system

Implement an integrated guitar reamping workflow.

Allow the user to:

1. Select an existing dry DI recording.
2. Open or select a guitar effects configuration.
3. Adjust the amplifier, distortion, cabinet, delay, and other effects.
4. Preview the new tone.
5. Render the DI through the selected effects chain.
6. Create a new reamped audio clip or track.
7. Compare the original and new processed recordings.

Requirements:

- Reuse the existing DSP engine.
- Use an independent rendering context where necessary.
- Preserve the original DI recording.
- Preserve the original processed recording.
- Support cancellation and progress reporting.
- Handle missing neural models and impulse responses gracefully.
- Account for DSP latency and effect tails.
- Preserve the original timeline position.
- Prevent unintended clipping.
- Support loudness-matched comparisons where appropriate.
- Store the reamping configuration with the resulting audio.

Support both real-time preview and offline rendering where practical.

Do not mutate the active monitoring rig unexpectedly during offline reamping.

## 12. Professional timeline and arrangement editor

Create a dedicated multitrack timeline.

Each track should display:

- Track number.
- Track name.
- Track role.
- Track color.
- Input source.
- Recording mode.
- Record-arm button.
- Monitoring state.
- Mute.
- Solo.
- Volume.
- Pan.
- Audio clips.
- Waveform previews.
- Peak and clipping indicators where appropriate.

The timeline must support:

- Horizontal and vertical scrolling.
- Horizontal zoom.
- Track-height adjustment.
- Fit project to window.
- Fit selected region.
- Playhead positioning.
- Time selection.
- Multiple clip selection.
- Timeline markers.
- Loop regions.
- Punch-in and punch-out regions.
- Time-based and beat-based rulers.
- Configurable grid resolution.
- Snap to grid.
- Snap to markers.
- Snap to clip boundaries.

Maintain accurate conversion between screen coordinates, project sample positions, seconds, and musical time.

Use integer sample positions for audio placement wherever practical to avoid accumulating timing errors.

Tempo changes should update the musical grid without silently stretching audio recordings.

## 13. Non-destructive audio editing

Implement essential audio editing functionality.

Support:

- Move clips.
- Split clips.
- Trim clip boundaries.
- Crop clip playback regions.
- Copy and paste.
- Duplicate clips.
- Delete clips.
- Adjust clip gain.
- Fade-in.
- Fade-out.
- Crossfade overlapping clips.
- Move clips between compatible tracks.
- Select and arrange multiple clips.
- Undo and redo.

Original audio files must remain unchanged.

Represent edits using metadata such as:

- Source asset identifier.
- Source offset in samples.
- Timeline position in samples.
- Playback length.
- Clip gain.
- Fade-in duration.
- Fade-out duration.
- Associated track identifier.
- Associated take identifier.

Use non-destructive editing commands and the existing undo/redo architecture where appropriate.

Ensure crossfades and clip boundaries do not introduce unnecessary audible discontinuities.

Avoid implementing advanced spectral editing, MIDI piano rolls, or virtual instruments.

## 14. Waveform visualization

Generate waveform visualizations from actual recorded or imported audio.

Implement:

- Mono waveform display.
- Stereo waveform display.
- Progressive waveform generation during recording.
- Waveform caching.
- Zoom-dependent waveform detail.
- Peak-based waveform summaries.
- Clip selection highlighting.
- Visible recording progress.
- Optional waveform amplitude scaling.

Use background processing for waveform analysis.

Do not repeatedly decode entire audio files during UI repainting.

Use cached, multiresolution waveform summaries for efficient timeline rendering.

Waveform generation must not block the real-time audio callback.

Do not display fabricated waveforms or randomly generated recording data.

## 15. Professional multitrack mixer

Create a dedicated mixer that can be shown or hidden within the Recorder workspace.

Each channel strip should include:

- Track name.
- Track color.
- Volume fader.
- Pan control.
- Mute.
- Solo.
- Record arm where applicable.
- Monitoring control.
- Peak meter.
- RMS meter where appropriate.
- Clipping indicator.
- Numerical gain value.
- Effects configuration access.
- Output routing.

Implement the master channel with:

- Master volume fader.
- Stereo peak meters.
- Optional RMS or loudness measurement.
- Clipping indicators.
- Optional master effects chain using available processors.
- Master mute.
- Configurable output protection.

Use appropriate mono panning and stereo balance behavior.

Document the selected pan law.

Track mute and solo must behave consistently across playback and export.

Smooth mixer parameter changes to avoid audible clicks.

Avoid adding compression or limiting to the master output without making the behavior clear to the user.

## 16. Recording studio UI

Follow the original AmpliTube-inspired Cyfrin Tone visual identity.

Use:

- Dark charcoal backgrounds.
- Restrained warm brass accents.
- Professional typography.
- Compact toolbars.
- Clear waveform regions.
- Realistic mixer faders.
- Rotary pan controls.
- Actual audio meters.
- Clear recording indicators.
- Subtle track colors.
- Consistent selected states.
- Readable numerical values.

Recommended layout:

Top:
- Existing main application navigation.
- Recording project name.
- Project save controls.

Transport toolbar:
- Record, play, pause, stop, loop, metronome, BPM, time signature, position, and count-in.

Left:
- Track headers and recording controls.

Center:
- Multitrack arrangement timeline.

Right:
- Optional track inspector, clip properties, take management, and rig details.

Bottom:
- Collapsible mixer.
- Master channel.
- Audio device and recording status.

Keep the majority of available space dedicated to the timeline.

Provide resizable and collapsible panels.

Support keyboard shortcuts, high-DPI rendering, accessible labels, tooltips, and compact window layouts.

Do not use a generic web dashboard appearance or excessive cards.

## 17. Practice studio integration

Integrate the recording studio with the existing Practice workspace.

Support:

- Import backing tracks.
- Playback speed adjustment.
- Pitch-preserving time stretching where implemented and validated.
- Pitch transposition where supported.
- A/B looping.
- Metronome.
- Count-in.
- Practice recording.
- Transfer practice recordings into a multitrack project.

Reuse shared transport and audio playback components where appropriate.

Do not maintain conflicting transport clocks or duplicate incompatible playback systems.

Unsupported processing features must be clearly identified rather than presented as working.

## 18. Metronome and count-in

Implement a sample-accurate metronome synchronized with the recording transport.

Support:

- BPM adjustment.
- Tap tempo.
- Time signatures.
- Accented first beat.
- Beat subdivision.
- Metronome volume.
- Count-in duration.
- Metronome during playback.
- Metronome during recording.

Allow count-in options such as:

- Off.
- One bar.
- Two bars.
- Four bars.

The metronome must not be recorded into ordinary guitar or microphone tracks unless explicitly routed by the user.

Exclude the metronome from normal mixdown exports by default.

## 19. Latency compensation and synchronization

Recording synchronization is a critical acceptance requirement.

Account for relevant:

- Audio driver input latency.
- Audio driver output latency.
- Device buffering.
- DSP algorithmic latency.
- Oversampling latency.
- Cabinet convolution latency.
- Neural processing latency where applicable.
- Lookahead processing.
- Resampling latency.
- Playback and recording alignment.

Use a common sample-based project transport.

Keep physical device latency, DSP latency, and timeline placement compensation distinct.

Do not subtract the same latency twice.

Do not assume that the configured audio buffer size represents the complete physical round-trip latency.

Implement:

- Reported device latency handling.
- Known DSP latency compensation.
- Dry/processed recording alignment.
- Manual recording offset calibration.
- Optional hardware loopback measurement.
- Compensation for supported playback processing paths.
- Accurate latency reporting.

Store sufficient timing metadata to support reproducible alignment.

Use impulse and transient-based regression tests to verify sample placement.

Document measured accuracy and remaining hardware-dependent limitations.

## 20. Real-time audio safety

Follow the original IMPLEMENTATION_GUIDE.md real-time requirements.

The audio callback must not perform:

- Dynamic memory allocation.
- Blocking mutex acquisition.
- Filesystem operations.
- Audio file encoding.
- Audio file decoding.
- Project serialization.
- Network requests.
- UI rendering.
- Blocking logging.
- Unbounded processing.

Use:

- Preallocated audio buffers.
- Bounded recording queues.
- Appropriate single-producer/single-consumer queues.
- Background disk-writing threads.
- Buffered audio file reading.
- Atomic transport state where appropriate.
- Real-time-safe parameter communication.
- Deferred resource destruction.
- Denormal protection.
- Numerical stability protection.

When recording queues overflow:

- Detect the condition.
- Preserve available recorded data.
- Report the affected recording accurately.
- Stop safely when continued recording would corrupt or compromise the performance.

Never silently discard audio while presenting the recording as successful.

Keep project saving, waveform analysis, reamping, and export operations outside the real-time callback.

## 21. Audio file storage

Use reliable, disk-backed audio recording rather than storing complete recording sessions in memory.

Default recording format:

- WAV.
- 24-bit PCM.
- Project sample rate.

Also support 32-bit floating-point recording where appropriate.

Support mono and stereo recording based on the selected recording source.

Support these project sample rates initially:

- 44.1 kHz.
- 48 kHz.
- 88.2 kHz.
- 96 kHz.

Use one consistent project timebase.

If imported audio uses a different sample rate, convert it using suitable offline or validated playback resampling.

Avoid cumulative timing drift.

Implement:

- Unique recording filenames.
- File size validation.
- Disk space monitoring.
- Write error handling.
- Safe file finalization.
- Recovery of incomplete recordings where technically possible.
- Appropriate large-file handling.
- Documented recording duration and storage limits.

Never overwrite an existing source recording unintentionally.

## 22. Recording project management

Implement a recording project system separate from individual guitar presets.

Recommended project structure:

    My Guitar Song/
    ├── project.json
    ├── audio/
    ├── takes/
    ├── presets/
    ├── cache/
    ├── backups/
    └── exports/

Each project should preserve:

- Project identifier.
- Project name.
- Schema version.
- Creation and modification timestamps.
- Sample rate.
- Tempo and time signature.
- Tracks.
- Audio asset references.
- Timeline clips.
- Take history.
- Track mixer settings.
- Master settings.
- Recording modes.
- Associated guitar rigs.
- NAM and IR dependencies.
- Loop regions.
- Markers.
- Session settings.

Implement:

- New project.
- Open project.
- Save project.
- Save As.
- Rename project.
- Duplicate project.
- Recent projects.
- Automatic project saving.
- Project backup.
- Project recovery.
- Portable project export.
- Missing audio detection and relinking.
- Missing model and IR detection.

Use versioned schemas and migration mechanisms.

Use relative project asset paths where practical.

Validate paths and prevent imported project metadata from accessing unintended files.

Never execute scripts embedded in imported projects.

Only bundle third-party models and impulse responses when redistribution is permitted.

## 23. Crash recovery and recording protection

Protect the user's recorded performances.

Implement:

- Periodic metadata autosave.
- Atomic project metadata replacement.
- Recovery snapshots.
- Recording journals or equivalent recovery metadata.
- Detection of unfinished recording operations.
- Safe recovery of partially written files where possible.
- Preservation of the last known valid project state.

Handle:

- Unexpected application shutdown.
- Audio interface disconnection.
- Insufficient disk space.
- Disk-writing errors.
- Missing audio files.
- Invalid project files.
- Interrupted project saves.
- Recording buffer overruns.

Do not promise recovery of audio data that never reached durable storage.

Never silently delete an original recording.

Provide clear, actionable recovery messages.

## 24. Export and mixdown

Implement offline project exporting.

Support:

- Complete stereo mix.
- Individual tracks.
- Multiple selected tracks.
- Track groups and stems.
- Dry DI recordings.
- Processed recordings.
- Reamped recordings.
- Selected timeline regions.
- Complete portable recording projects.

Supported export formats:

- WAV 16-bit PCM.
- WAV 24-bit PCM.
- WAV 32-bit float.
- FLAC.
- MP3 where a suitable encoder is available.

Provide configurable:

- Sample rate.
- Bit depth.
- Export range.
- Mono or stereo output.
- Tail duration.
- Normalization.
- Dithering where appropriate.
- Master effects inclusion.
- Stem export behavior.

Stems must share a consistent timeline origin when exported for use in other DAWs.

Clearly define whether stems are exported before or after track faders, pan, track processing, and master processing.

For lower integer bit depths, provide appropriate optional dithering.

Use genuine offline audio rendering rather than recording the application's speaker output.

Provide cancellation, progress, error handling, and protection against overwriting existing files.

## 25. Audio device integration

Reuse the existing audio device management architecture.

Support:

- Audio driver selection.
- Input device selection.
- Output device selection.
- Independent track input channels.
- Mono and stereo input assignments.
- Sample rate.
- Buffer size.
- Input calibration.
- Output gain.
- Software monitoring.
- Hardware direct monitoring guidance.

Ensure compatibility with commonly used audio interfaces, including the Behringer UMC204HD, subject to actual testing.

Do not assume a particular number of hardware inputs is available.

Handle device reconnection and invalid input assignments gracefully.

Explain that hardware direct monitoring normally provides the dry input signal, while software monitoring provides the processed signal.

Avoid unintended simultaneous dry and processed monitoring.

## 26. Standalone and plugin integration

Implement the full multitrack recording studio primarily in the native standalone application.

Preserve the existing shared DSP engine and plugin architecture.

Standalone mode:

- Full recording studio.
- Physical audio device configuration.
- Multitrack playback.
- Recording.
- Backing tracks.
- Mixing.
- Reamping.
- Project management.
- Audio export.

Plugin mode:

- Existing guitar effects processing.
- Host automation.
- Host transport synchronization.
- Host tempo synchronization.
- Plugin state restoration.
- DAW-managed audio routing.
- DAW-managed recording.

Do not introduce standalone-only audio device management into plugin mode.

Do not attempt to replace the host DAW's multitrack timeline.

Do not allow plugin initialization or standalone recording functionality to break existing VST3, AU, or LV2 behavior.

## 27. MIDI and keyboard controls

Integrate with the existing MIDI architecture where appropriate.

Support configurable assignments for:

- Record.
- Play.
- Stop.
- Pause.
- Loop toggle.
- Track arming.
- Previous take.
- Next take.
- Metronome toggle.
- Tap tempo.

Allow MIDI foot controllers to trigger recording operations while the guitarist is playing.

Provide conventional keyboard shortcuts for:

- Playback.
- Recording.
- Saving.
- Undo and redo.
- Clip splitting.
- Copy and paste.
- Clip duplication.
- Zoom.
- Track navigation.

Prevent keyboard shortcuts from triggering recording commands while the user is editing text or entering numerical values.

## 28. Performance optimization

Prioritize predictable real-time performance.

Implement:

- Disk-streamed playback.
- Efficient audio caching.
- Bounded read-ahead buffers.
- Background waveform generation.
- Efficient track mixing.
- Selective UI repainting.
- Cached waveform graphics.
- Controlled meter refresh rates.
- Background export.
- Resource limits.
- Efficient processing graph reuse.

When possible, render recorded processed guitar tracks as ordinary audio playback rather than keeping their original amplifier rigs active.

Measure:

- Audio callback execution time.
- CPU utilization.
- Memory usage.
- Disk throughput.
- Recording queue usage.
- Playback underruns.
- Recording overruns.
- Algorithmic latency.
- Project loading performance.

Benchmark representative projects containing:

- Four audio tracks.
- Eight audio tracks.
- Sixteen audio tracks.
- Simultaneous DI and processed recording.
- Live guitar monitoring while multiple tracks play.
- Neural amplifier processing.
- Cabinet convolution.
- Active waveform generation.
- Background mixdown or export.

Define supported workloads using actual test results.

Do not claim professional recording stability solely because the application compiles.

## 29. Suggested feature-based architecture

Adapt the following structure to the existing project:

    src/
    ├── core/
    │   ├── audio/
    │   ├── graph/
    │   ├── transport/
    │   └── realtime/
    ├── features/
    │   ├── recorder/
    │   │   ├── recording/
    │   │   ├── playback/
    │   │   ├── tracks/
    │   │   ├── clips/
    │   │   ├── timeline/
    │   │   ├── takes/
    │   │   ├── mixer/
    │   │   ├── reamping/
    │   │   ├── projects/
    │   │   ├── export/
    │   │   └── recovery/
    │   ├── practice/
    │   ├── presets/
    │   └── effects/
    ├── infrastructure/
    │   ├── devices/
    │   ├── filesystem/
    │   └── storage/
    └── ui/
        ├── recorder/
        ├── timeline/
        ├── mixer/
        └── components/

Suggested components include:

- RecordingSession
- RecordingProject
- TransportController
- AudioTrack
- AudioClip
- AudioAsset
- TakeManager
- TrackMixer
- MasterMixer
- RecordingEngine
- PlaybackEngine
- AudioFileWriter
- WaveformCache
- RecordingLatencyCompensator
- ReampingEngine
- MixdownRenderer
- ProjectSerializer
- RecoveryManager
- TimelineView
- TrackHeader
- WaveformComponent
- MixerChannelStrip
- RecorderWorkspace

These are suggested responsibilities, not mandatory class names.

Avoid creating unnecessary empty directories, speculative abstractions, or excessive inheritance.

## 30. Automated testing

Implement comprehensive automated tests.

### Recording tests

Verify:

- Recording start and stop.
- Mono and stereo recording.
- Independent input channel selection.
- Simultaneous multitrack recording.
- Simultaneous DI and processed recording.
- Recorded sample counts.
- Audio file validity.
- Recording queue behavior.
- Take linking.
- Recording error handling.
- Device disconnection behavior.

### Transport and synchronization tests

Verify:

- Sample-accurate transport position.
- Playback seeking.
- Pause and resume.
- Loop boundaries.
- Punch-in and punch-out.
- Count-in.
- Metronome timing.
- Overdub alignment.
- Latency compensation.
- Sample-rate conversion.
- Consistency across variable audio block sizes.

### Timeline and editing tests

Verify:

- Clip movement.
- Splitting.
- Trimming.
- Duplication.
- Fade calculations.
- Crossfades.
- Undo and redo.
- Timeline coordinate conversion.
- Non-destructive editing.

### Mixer tests

Verify:

- Volume.
- Pan.
- Stereo balance.
- Mute.
- Solo.
- Master mixing.
- Gain smoothing.
- Independent track state.
- Clipping detection.
- Numerical stability.

### Project tests

Verify:

- Save and load.
- Schema migration.
- Missing asset handling.
- Relative path handling.
- Autosave.
- Crash recovery metadata.
- Portable project exporting.
- Malformed project rejection.

### Reamping and export tests

Verify:

- Actual DSP processing.
- Original DI preservation.
- Timeline alignment.
- Effect tail rendering.
- Export duration.
- Exported sample rate.
- Mono and stereo channel counts.
- Stem synchronization.
- Cancellation.
- Invalid output destination handling.

### Stress and performance tests

Verify:

- Repeated recording operations.
- Long-running recording sessions.
- Simultaneous recording and playback.
- Sixteen-track playback.
- Rapid transport operations.
- Recording-buffer exhaustion.
- Simulated disk failure.
- Sample-rate changes.
- Buffer-size changes.
- Real-time memory allocation restrictions.

Use deterministic audio fixtures for objective verification.

Use legally available real guitar DI recordings for musical evaluation where available.

## 31. Coding and commenting standards

Follow the permanent rules in `AGENTS.md`.

Apply:

- C++ Core Guidelines.
- JUCE conventions.
- Doxygen documentation.
- SOLID.
- DRY.
- KISS.
- YAGNI.
- RAII.
- Composition over inheritance.
- Explicit resource ownership.
- Separation of concerns.
- Feature-based organization.

Document all meaningful public functions and nontrivial private functions.

Document:

- Recording lifecycle.
- Transport state transitions.
- Buffer ownership.
- Thread boundaries.
- Sample positions.
- Latency calculations.
- Audio file lifetimes.
- Project serialization.
- Recovery behavior.
- Mixer calculations.
- Real-time restrictions.

Place public API documentation in header files and implementation-specific explanations in source files.

Do not add repetitive or misleading comments.

Never claim thread safety or real-time safety without supporting implementation evidence.

## 32. Implementation phases

Implement incrementally in the following order.

### Phase 1 — Multitrack recording foundation

- Shared transport.
- Audio tracks.
- Recording and playback.
- Track arming.
- Input selection.
- Background audio writing.
- Basic synchronization.
- Automated recording tests.

### Phase 2 — Guitar-specific recording

- Dry DI recording.
- Processed recording.
- Simultaneous dual recording.
- Linked takes.
- Track-associated guitar rigs.
- Recording latency compensation.
- Reamping.

### Phase 3 — Timeline and editing

- Native JUCE timeline.
- Actual waveform generation.
- Clip movement.
- Splitting and trimming.
- Fades and crossfades.
- Zoom and scrolling.
- Markers.
- Undo and redo.

### Phase 4 — Mixing and exporting

- Track mixer.
- Pan and gain.
- Mute and solo.
- Master channel.
- Offline mixdown.
- Track export.
- Stem export.

### Phase 5 — Advanced recording workflows

- Loop recording.
- Punch-in and punch-out.
- Take management.
- Metronome.
- Count-in.
- MIDI control.
- Practice integration.

### Phase 6 — Project management and reliability

- Project serialization.
- Autosave.
- Backups.
- Crash recovery.
- Missing asset handling.
- Portable projects.
- Recording failure recovery.

### Phase 7 — UI refinement and production validation

- Professional visual refinement.
- High-DPI testing.
- Accessibility.
- Responsive layout.
- Performance optimization.
- Long-duration testing.
- Physical audio interface testing.
- Existing plugin regression testing.

After every meaningful milestone:

1. Compile the relevant targets.
2. Execute automated tests.
3. Perform available runtime verification.
4. Fix confirmed issues.
5. Update implementation status.
6. Preserve previous working functionality.

Do not stop after completing only the first phase.

Continue implementing subsequent phases as far as the actual environment and available resources permit.

## 33. Scope boundaries

Include:

- Professional multitrack audio recording.
- Guitar and bass recording.
- Vocal and acoustic recording.
- Backing tracks.
- Individual guitar rigs.
- DI recording and reamping.
- Non-destructive editing.
- Recording project management.
- Mixing.
- Audio export.
- Practice integration.
- MIDI transport control.

Do not implement in this iteration:

- MIDI piano roll.
- Virtual instrument hosting.
- Third-party VST instrument hosting.
- Full music notation editor.
- Advanced orchestral sequencing.
- Complete DAW replacement.
- Cloud collaboration.
- Video editing.
- Complex mastering suites.

Prepare appropriate architectural boundaries for future video recording synchronization, without prematurely implementing an entire video production system.

## 34. Documentation updates

Update the relevant existing documentation:

- IMPLEMENTATION_GUIDE.md
- AGENTS.md
- ARCHITECTURE.md
- DEVELOPMENT.md
- DSP_DESIGN.md
- UI_DESIGN_SYSTEM.md
- TESTING.md
- PERFORMANCE.md
- IMPLEMENTATION_STATUS.md
- CHANGELOG.md
- README.md

Add recording-specific documentation where useful:

- RECORDING_ARCHITECTURE.md
- RECORDING_USER_GUIDE.md
- PROJECT_FILE_FORMAT.md

Document the actual implementation, including:

- Recording signal flow.
- Transport architecture.
- Threading model.
- Recording queue design.
- Audio storage.
- Project schema.
- Reamping workflow.
- Latency compensation.
- Mixer behavior.
- Recovery mechanisms.
- Supported formats.
- Measured performance.
- Known limitations.

Preserve the original guide and clearly distinguish new requirements from previously completed functionality.

Do not rewrite the specification to make unfinished features appear complete.

## 35. Definition of done

The multitrack recording studio is complete only when:

- Actual audio is recorded from supported inputs.
- Multiple tracks can record and play correctly.
- Existing tracks remain synchronized during overdubbing.
- Dry and processed recordings remain correctly aligned.
- Individual guitar rigs are preserved.
- Reamping genuinely processes recorded DI audio.
- Waveforms are generated from actual audio.
- Timeline editing is non-destructive.
- Mixer controls affect actual audio.
- Projects save and restore correctly.
- Original recordings remain protected.
- Crash recovery works within documented limits.
- Export generates valid audio files.
- Recording failures are handled safely.
- Real-time processing remains stable under documented test conditions.
- Automated tests pass.
- The native application compiles and launches.
- Actual application screenshots are inspected.
- Existing effects and plugin functionality remain operational.
- Remaining platform, hardware, or listening-validation limitations are explicitly documented.

Do not implement fake recording controls, simulated waveforms, fabricated meters, placeholder exports, or nonfunctional reamping interfaces.

Do not present a visual prototype as a functioning recording studio.

## 36. Final deliverables

Provide:

- Complete updated C++ source code.
- Native JUCE recording interface.
- Multitrack recording and playback engine.
- Recording project management.
- Timeline editor.
- Mixer.
- Reamping system.
- Audio export system.
- Automated tests.
- Actual recorded or rendered audio examples.
- Actual application screenshots where the native application can run.
- Performance benchmark results.
- Updated technical documentation.
- Updated implementation status.
- Reproducible build and test instructions.

Provide a final implementation report clearly distinguishing:

- Completed and tested functionality.
- Implemented but unverified functionality.
- Partially implemented features.
- Blocked requirements.
- Remaining work.

Do not invent successful compilation, recording, hardware compatibility, listening evaluations, or performance results.

Begin by inspecting the current codebase, then proceed with the actual implementation.

Preserve all existing working Cyfrin Tone functionality.

The ultimate objective is to create a professional, guitar-focused multitrack recording environment that allows musicians to practice, compose, record, reamp, mix, and export complete instrumental guitar performances without unnecessarily depending on a separate DAW.

Begin implementation now.