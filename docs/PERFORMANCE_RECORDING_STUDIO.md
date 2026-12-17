# Guitar Performance and Recording Studio

Proposed requirements for extending Cyfrin Tone's standalone Recorder. The submitted brief follows the review notes in full. The [feature tracker](FEATURE_STATUS.md#recording-practice-and-live) records current implementation and verification status.

## Review against the current code

- Recorder supports selectable dry DI and processed stems at 16-bit PCM, 24-bit PCM, or 32-bit float, count-in, pause and resume, drag-and-drop backing import, and an optional stereo mix. It captures an optional separate microphone stem from the second enabled audio input. The worker checks storage and periodically saves WAV checkpoints for recovery. Recorder restores the recording folder, WAV format, stem choices, and count-in settings when reopened. [Recorder user guide](USER_GUIDE.md#record-a-guitar-take) · [Reamping user guide](USER_GUIDE.md#reamp-a-saved-take)
- The standalone camera path uses V4L2 on Linux, AVFoundation on macOS, and DirectShow on Windows. Recorder offers detected capture formats, saves framing and timing, and can capture a selected camera microphone as a separate stem. MP4 delivery includes social presets and custom controls, with VideoToolbox, NVENC, or Linux VAAPI for resized H.264 exports and a software fallback. Linux verified Logitech C310 capture and AMD VAAPI encoding. Native macOS and Windows camera and encoder checks and physical camera microphone alignment remain open. [Video capture and export](../src/features/recorder/PerformanceVideo.cpp) · [Desktop CI](../.github/workflows/desktop.yml)
- Dry DI captures the raw input for reamping. The optional Input Gain DI stem captures the signal immediately after the engine's input gain, before the rack. New processed soundtracks use the input-aligned WAV. Legacy video timelines retain their saved DSP delay. Practice mix and hardware offset checks remain part of acceptance on physical devices. [Capture taps](../apps/plugin/Processor.cpp) · [Engine](../src/core/audio/Engine.cpp)
- New takes can preserve independent backing and microphone stems and save the starting rig, mixer, parameter moves, routing, tempo, and external asset changes. Reamping can replay those events. External files must remain available. Offline reamping compensates for changes in DSP latency across the recorded rig timeline. The timeline supports a shared trim, fades, common and per-track gain, and manual video offset. Reamped MP4s follow those edits. The saved video preview follows the audio transport, and each take remembers its last successful resized export format. [Video file lifecycle](../src/features/recorder/PerformanceVideo.cpp) · [Take files](../src/features/recorder/Recorder.h)
- Verify synchronization and reliability on physical cameras and audio interfaces. Automated tests cover muxing, audio recovery, and generated media. The opt-in 30-minute fixture exercises clock drift, a paused interval, and a delayed soundtrack against known flash and audio markers. [Recording and video tests](../tests/recorder/RecorderTests.cpp) · [Acceptance checks](../TESTING.md#performance-studio-on-windows-macos-and-linux)

## Implementation sequence

1. Verify live preview, audio and video recording, two-input capture, and hardware encoding on physical devices across Windows, macOS, and Linux. Measure start offset and drift over a 30-minute take. Exercise device disconnection. Low-storage stop and retry passed on an isolated Linux volume. [Acceptance checks](../TESTING.md#performance-studio-on-windows-macos-and-linux)
2. Verify dependency packaging and codec availability on each supported platform.

## Submitted brief

Act as a senior C++ software engineer, real-time audio DSP engineer, multimedia systems engineer, and professional music production software developer.

Review the existing guitar effects application, particularly its implemented audio and video recording functionality. Improve it into a production-quality, integrated Guitar Performance and Recording Studio.

The goal is to allow guitarists to create professional guitar tones, play along with backing tracks, record synchronized high-quality audio and video, and export performances without requiring external recording software.

## 1. Audit the existing implementation

Before making changes:

- Inspect the entire existing codebase, architecture, dependencies, DSP engine, audio routing, recording implementation, and UI components.
- Identify existing working features, incomplete implementations, bugs, performance bottlenecks, and architectural weaknesses.
- Identify duplicated logic and unnecessary dependencies.
- Preserve all existing working amplifier models, pedals, cabinets, impulse responses, neural amp models, presets, and signal-chain functionality.
- Reuse existing components and services wherever appropriate.
- Do not rebuild functional features unnecessarily.
- Follow the existing project structure, coding conventions, and technology stack.
- Create an implementation plan based on the actual codebase, then proceed with the implementation.

## 2. Recording Studio

Improve the existing recording functionality into a dedicated Recording Studio integrated with the guitar effects application.

Implement or complete:

- Simultaneous audio and video recording.
- Audio-only recording mode.
- Camera device selection.
- Audio interface selection.
- Audio input and output channel selection.
- Real-time camera preview.
- Recording countdown with configurable duration.
- Recording duration display.
- Record, pause, resume, stop, and playback controls.
- Recording session management.
- Configurable recording destination.
- Automatic recording file naming.
- Recording quality settings.
- Available storage monitoring.
- Recording recovery when unexpected interruptions occur.
- Clear recording status indicators.

Users must be able to adjust their guitar effects and presets while recording without interrupting the recording session.

## 3. Professional audio signal routing

Ensure the application captures the actual digital audio signal from the guitar effects engine rather than relying on the camera microphone.

Implement the following signal-routing architecture:

Guitar Input
→ Input Gain
→ Dry Guitar Recording Tap
→ Pedalboard
→ Amplifier / Neural Amp Model
→ Cabinet / IR
→ Post Effects
→ Processed Guitar Recording Tap
→ Audio Mixer
→ Master Output

The backing track and optional microphone input should enter the mixer independently.

Prevent unintended feedback loops, duplicated signals, clipping, and audio routing conflicts.

Ensure that changing the master monitoring volume does not unintentionally change the individually recorded audio tracks.

## 4. Multitrack audio recording

Support separate recording tracks for:

- Dry guitar DI signal.
- Processed guitar signal with all applied effects.
- Backing track.
- Optional vocal or external microphone input.
- Final stereo master mix.
- Synchronized video.

Allow users to enable or disable individual recording tracks.

Support:

- 44.1 kHz, 48 kHz, and 96 kHz where supported by the audio device.
- 16-bit and 24-bit PCM WAV.
- 32-bit floating-point WAV where appropriate.
- Mono and stereo recording.
- Accurate audio level meters.
- Peak indicators and clipping detection.
- Non-destructive volume adjustments.

Use 48 kHz and 24-bit audio as the default recording configuration, subject to device capabilities.

## 5. Backing track player

Implement or improve an integrated backing track player.

Support:

- MP3, WAV, FLAC, and other formats supported by the existing audio framework.
- Drag-and-drop audio import.
- Play, pause, stop, and seek.
- Waveform visualization.
- Independent volume control.
- Mute and solo controls.
- Loop playback.
- Configurable playback speed.
- Pitch-preserving time stretching if a suitable implementation already exists or can be integrated reliably.
- Automatic playback when recording starts.
- Configurable recording pre-roll.

Backing tracks must remain independent of the guitar effects signal chain. Distortion, amplifier simulation, cabinet simulation, and guitar effects must not unintentionally affect backing tracks.

## 6. Audio mixer

Create a professional but intuitive recording mixer with independent channels for:

- Guitar.
- Backing track.
- Microphone.
- Master output.

Each applicable channel should support:

- Volume fader.
- Pan control.
- Mute.
- Solo.
- Real-time peak and RMS meters.
- Clipping indicators.
- Reset to default values.

Provide a master limiter option to prevent clipping in exported performances.

Do not unnecessarily compress or alter guitar dynamics.

## 7. Video recording

Review and improve the existing camera capture implementation.

Support available device resolutions, including:

- 720p.
- 1080p.
- 1440p.
- 4K where supported.

Support available frame rates, including:

- 24 FPS.
- 30 FPS.
- 60 FPS.

Implement:

- Landscape 16:9 recording.
- Portrait 9:16 recording.
- Square 1:1 recording.
- Camera preview mirroring.
- Configurable crop and framing.
- Fullscreen camera preview.
- Camera reconnect handling.
- Camera permission handling.
- Optional camera microphone recording, disabled by default.
- Hardware-accelerated video encoding where available.
- Graceful software encoding fallback.

Default to 1080p at 30 FPS to balance video quality and resource consumption.

Only expose recording configurations that the selected camera and encoder can actually support.

## 8. Accurate audio and video synchronization

Audio and video synchronization must be reliable and production-quality.

- Use a monotonic high-resolution clock.
- Maintain accurate audio sample positions and video frame timestamps.
- Account for differing audio and camera hardware clocks.
- Handle audio/video clock drift during long recording sessions.
- Compensate for measurable capture and DSP latency.
- Provide an optional manual synchronization offset.
- Handle dropped video frames without corrupting audio synchronization.
- Ensure pause and resume operations maintain synchronization.
- Preserve synchronization during trimming and final export.
- Avoid relying solely on recording start timestamps.

Prefer separately captured audio and video streams with synchronized timestamps and reliable final muxing when this fits the existing architecture.

Test synchronization using short recordings and extended recording sessions of at least 30 minutes.

## 9. Non-destructive reamping

Implement a reamping workflow using the recorded dry guitar DI track.

Allow users to:

- Open a previously recorded session.
- Change amplifier models.
- Change neural amp models.
- Change pedals and effects.
- Change cabinet impulse responses.
- Adjust amplifier and pedal settings.
- Preview the newly processed guitar tone.
- Render a new processed guitar track.
- Replace the guitar audio in the recorded video.
- Re-export the performance without recording the guitar or video again.

Preserve the original dry recording and previous rendered takes.

Save signal-chain configuration, model references, impulse response references, parameter values, and relevant automation events with the recording session.

Do not destructively modify original source recordings.

## 10. Recording timeline and editing

Implement a lightweight recording timeline instead of building an unnecessarily complicated full DAW.

Display:

- Video thumbnails.
- Dry guitar waveform.
- Processed guitar waveform.
- Backing track waveform.
- Optional microphone waveform.
- Playback cursor.
- Timeline ruler.
- Recording duration.

Support:

- Seeking.
- Timeline zoom.
- Trimming the beginning and end.
- Selection playback.
- Basic fade-in and fade-out.
- Non-destructive track volume adjustments.
- Undo and redo for supported editing operations.
- Synchronized audio and video preview.

Keep the editing workflow simple and optimized specifically for guitar performances.

## 11. Export functionality

Provide professional export options.

Audio formats:

- WAV.
- FLAC.
- MP3 when supported by the encoder.

Video formats:

- MP4 using H.264 and AAC as the default.
- Additional formats only when supported and useful.

Include export presets for:

- YouTube landscape.
- YouTube Shorts.
- Facebook Reels.
- Instagram Reels.
- TikTok.
- High-quality original recording.
- Audio-only studio recording.
- Custom export settings.

Allow users to configure:

- Resolution.
- Aspect ratio.
- Frame rate.
- Video bitrate or quality.
- Audio sample rate.
- Audio bitrate where applicable.
- Destination directory.
- Output filename.

Implement export progress, cancellation, error handling, and cleanup of incomplete temporary files.

Do not repeatedly re-encode video unnecessarily. Use stream copying when compatible with the selected editing and export configuration.

## 12. Real-time audio performance and thread safety

This is a critical requirement.

Audio processing must always have higher priority than video capture, encoding, waveform generation, and UI rendering.

The real-time audio callback must never perform:

- Disk writes.
- Video encoding.
- Network requests.
- Blocking synchronization.
- Unbounded memory allocation.
- Expensive logging.
- UI updates.
- Blocking file operations.

Use appropriate architecture for:

- Lock-free or real-time-safe audio buffers.
- Preallocated recording buffers.
- Dedicated audio recording workers.
- Dedicated video capture workers.
- Background encoding and export workers.
- Thread-safe communication.
- Atomic state management where appropriate.
- Controlled resource allocation.
- Proper thread termination and cancellation.
- Safe audio graph updates.

Ensure that starting or stopping camera recording does not introduce audible clicks, glitches, dropouts, or unnecessary guitar monitoring latency.

Avoid unnecessary memory copies and unbounded queues.

When system resources become constrained, prioritize uninterrupted guitar audio and explicitly report video performance degradation.

## 13. Recording Studio UI/UX

Maintain the application's existing professional, realistic, hardware-inspired visual identity.

The Recording Studio should resemble professional guitar production software rather than a generic web dashboard.

Use the existing theme, typography, spacing, colors, and component conventions.

Recommended layout:

- Top toolbar: recording mode, recording settings, session name, duration, and recording status.
- Main workspace: large camera preview.
- Side panel: professional audio mixer.
- Bottom workspace: multitrack recording timeline.
- Transport controls: record, pause, stop, playback, seek, and export.
- Collapsible guitar signal-chain panel for quick tone adjustments.

Include:

- Responsive resizing.
- Compact controls.
- Professional audio level meters.
- Clear hover and active states.
- Useful tooltips.
- Keyboard shortcuts.
- Accessible control labels.
- Clear disabled states.
- Empty states and error states.
- Consistent dialogs and settings panels.

Avoid:

- Excessive cards and rounded containers.
- Unnecessary gradients.
- Oversized typography.
- Excessive decorative colors.
- Generic AI-generated dashboard appearance.
- Non-functional controls.
- Placeholder waveforms or fake audio meters.
- Hardcoded camera previews.
- Duplicated UI components.

All controls, meters, waveforms, transport buttons, and camera previews must reflect actual application state and functionality.

## 14. Recording session persistence

Implement a reliable session format that stores:

- Session metadata.
- Original dry guitar recording.
- Processed guitar recordings.
- Backing track.
- Optional microphone recording.
- Original video recording.
- Audio and video synchronization metadata.
- Signal-chain configuration.
- Preset and model references.
- Mixer settings.
- Timeline edits.
- Export settings.

Support reopening existing sessions.

Use relative file paths where practical to make recording sessions portable.

Implement automatic session saving, versioned session schemas, and safe recovery from incomplete sessions.

Never silently delete original user recordings.

## 15. Cross-platform compatibility

Respect the operating systems already supported by the project.

Where applicable, use:

- JUCE for audio device management, DSP, and application functionality.
- FFmpeg for multimedia processing, encoding, decoding, and muxing.
- Media Foundation on Windows.
- AVFoundation on macOS.
- Video4Linux2 on Linux.
- Existing NAM integration for neural amp modeling.

Prefer existing multimedia abstractions and dependencies rather than introducing multiple competing frameworks.

Verify dependency compatibility, redistribution requirements, codec availability, and licensing obligations.

Avoid making unsupported operating-system-specific functionality appear available.

## 16. Error handling and reliability

Handle realistic failure scenarios, including:

- Audio interface disconnected during recording.
- Camera disconnected during recording.
- Camera permission denied.
- Unsupported resolution or frame rate.
- Encoder initialization failure.
- Insufficient disk space.
- Corrupted backing track.
- Recording buffer overflow.
- Audio device configuration changes.
- Missing neural amp model or impulse response.
- Unexpected application termination.
- Failed or cancelled video export.

Provide meaningful user-facing error messages and actionable recovery options.

Never fail silently.

Preserve recoverable recordings whenever technically possible.

## 17. Architecture and code quality

Follow:

- SOLID.
- DRY.
- KISS.
- YAGNI.
- Separation of concerns.
- RAII and modern C++ resource management.
- Dependency inversion where justified.
- Thread safety.
- Memory safety.
- Clear ownership semantics.
- Consistent error handling.
- Appropriate design patterns without overengineering.

Maintain clear boundaries between:

- Audio engine.
- DSP signal chain.
- Audio recorder.
- Video recorder.
- Synchronization engine.
- Mixer.
- Backing track player.
- Session manager.
- Timeline editor.
- Export engine.
- UI components.

Adapt these responsibilities to the existing architecture. Do not create unnecessary abstraction layers or services merely to satisfy a design pattern.

## 18. Testing and verification

Add or improve automated tests for:

- Audio signal routing.
- Dry and processed audio recording.
- Mixer behavior.
- Recording state transitions.
- Audio/video timestamp calculations.
- Clock drift compensation.
- Session persistence.
- Reamping.
- Timeline trimming.
- Export configuration validation.
- Resource cleanup.
- Error recovery.

Perform practical integration testing for:

- Guitar-only recording.
- Guitar recording with backing track.
- Simultaneous audio and video recording.
- Portrait and landscape exports.
- Long-duration recording.
- Changing guitar presets during recording.
- Camera disconnection.
- Audio interface disconnection.
- Low disk space.
- Reamping an existing video performance.
- Reopening saved sessions.

Measure CPU usage, memory consumption, audio callback timing, buffer underruns, dropped video frames, and audio/video synchronization accuracy.

Use actual measurements when possible. Do not claim performance improvements or successful hardware tests that have not been verified.

## 19. Implementation priorities

Implement missing functionality in the following order:

Phase 1 — Stability and audio quality
- Audit and fix existing recording functionality.
- Ensure reliable audio routing.
- Ensure low-latency DSP processing.
- Fix threading and recording stability issues.

Phase 2 — Recording essentials
- Simultaneous audio and video.
- Separate dry and processed recordings.
- Backing track player.
- Audio mixer.
- Accurate synchronization.
- Reliable MP4 and WAV export.

Phase 3 — Professional recording workflow
- Recording session persistence.
- Timeline editing.
- Portrait and landscape modes.
- Social media export presets.
- Non-destructive reamping.

Phase 4 — Optimization and refinement
- Hardware encoding.
- Resource optimization.
- UI refinement.
- Error recovery.
- Automated testing.
- Documentation.

Do not prioritize optional features over the stability and quality of essential recording functionality.

## 20. Final deliverables

After implementation:

- Build the application and resolve compilation errors.
- Run existing and newly added tests.
- Resolve relevant warnings and regressions.
- Review the implementation for memory leaks, race conditions, and real-time audio violations.
- Verify that existing guitar effects remain functional.
- Update the README and relevant architecture documentation.
- Document recording setup and supported formats.
- Document dependency and licensing requirements.
- Provide a summary of implemented features, modified files, architectural decisions, test results, performance measurements, and remaining limitations.
- Clearly identify functionality that requires physical audio interface or camera testing.

Do not stop after generating an implementation plan. Proceed with actual implementation using the existing codebase.

Do not use mock implementations, fake data, simulated functionality, or decorative controls as substitutes for working features.

The final product should feel like a combination of a professional guitar amplifier simulator, a lightweight recording studio, and a dedicated guitar performance video creator, while remaining efficient, intuitive, maintainable, and suitable for production use.
