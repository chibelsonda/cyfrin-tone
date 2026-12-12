# Cyfrin Tone feature tracker

Last reviewed December 12, 2026. Status reflects the current checkout. Requirements and acceptance gates are in the [implementation guide](IMPLEMENTATION_GUIDE.md) and [implementation plan](IMPLEMENTATION_PLAN.md). Detailed verification is in [implementation status](../IMPLEMENTATION_STATUS.md) and [testing](../TESTING.md).

| Status | Meaning |
| --- | --- |
| Implemented | Available in the scope listed. Evidence identifies the platforms and workflows tested. |
| Partial | A usable subset is available. The row lists the remaining work. |
| Verification pending | The implementation exists and the listed acceptance checks are open. |
| Pending | The feature still needs implementation. |
| Deferred | Future work outside the current local application milestone. |

## Recording, Practice, and Live

Requirements in [§23 Recording and practice studio](IMPLEMENTATION_GUIDE.md#23-recording-and-practice-studio) and [§24 Live performance mode](IMPLEMENTATION_GUIDE.md#24-live-performance-mode).

| Feature | Status | Scope, evidence, or remaining work |
| --- | --- | --- |
| Guitar capture and transport | Implemented | Standalone Recorder captures simultaneous Dry DI and Processed 24-bit WAVs. Record, pause, resume, stop, and audition of either stem are available. Background writing uses bounded buffering and a 30-minute capture limit. [Recorder tests](../tests/recorder/RecorderTests.cpp) |
| Waveforms and colors | Implemented | Dry DI and Processed previews grow during capture, freeze on pause, and hand off to the saved WAV previews on stop. Peak storage is bounded and runs on the disk writer. Recorder and Practice share the five-color picker for the current session. [User guide](USER_GUIDE.md#record-a-guitar-take) · [Recorder tests](../tests/recorder/RecorderTests.cpp) |
| Backing-track import and playback | Implemented | MP3, WAV, AIFF, FLAC, and Ogg Vorbis. Recorder and Practice share the loaded track, playhead, and A/B selection. Practice provides independent backing and guitar monitor levels. [Practice tests](../tests/practice/PracticeTests.cpp) |
| A/B looping | Implemented | Drag a waveform range or set A and B at the playhead. Loop boundaries have short edge fades. [User guide](USER_GUIDE.md#practice-with-a-backing-track) |
| Record over a backing track | Implemented | Optional linked playback starts on the first captured block and follows pause, resume, and stop. Both saved stems contain guitar only. [Practice tests](../tests/practice/PracticeTests.cpp) |
| Saved-take browser | Implemented | Recorder lists complete WAV pairs in the chosen folder, including previous sessions. Select a take to preview or audition either stem and open its folder. Refresh discovers changes on disk. [Take scan](../src/features/recorder/TakeLibrary.cpp) · [Recorder tests](../tests/recorder/RecorderTests.cpp) |
| Take export | Partial | Export Dry DI, Processed, or both as 16- or 24-bit WAV or FLAC. Exports preserve the original sample rate, channel count, and alignment in a new folder. MP3 encoding remains pending. [User guide](USER_GUIDE.md#record-a-guitar-take) · [Recorder tests](../tests/recorder/RecorderTests.cpp) |
| Reamping | Partial | Recorder renders saved Dry DI through a snapshot of the rig to an aligned stereo 24-bit WAV with four seconds for tails. The playback selector auditions versions, remembers links across sessions, and can locate older renders. External hardware reamping remains pending. [User guide](USER_GUIDE.md#reamp-a-saved-take) · [Recorder tests](../tests/recorder/RecorderTests.cpp) |
| Practice metronome and tap tempo | Implemented | Four-beat click with an accented downbeat, a beat indicator, adjustable click level, BPM entry, and tap tempo shared with synced delays. The click is heard in the monitor mix and stays out of both saved WAVs. [User guide](USER_GUIDE.md#practice-with-the-metronome) · [Practice tests](../tests/practice/PracticeTests.cpp) |
| Count-in | Implemented | Recorder can lead in with one or two bars at the Practice tempo. Guitar capture and linked backing start on the same downbeat. Stop cancels the count and preserves the previous take. [Recorder tests](../tests/recorder/RecorderTests.cpp) · [Practice tests](../tests/practice/PracticeTests.cpp) |
| Backing-track playback speed | Implemented | Practice and Recorder share 50%–150% varispeed playback. The speed changes pitch and keeps seeking and A/B markers in original file time. [User guide](USER_GUIDE.md#practice-with-a-backing-track) · [Practice tests](../tests/practice/PracticeTests.cpp) |
| Pitch-preserving time stretch | Implemented | The shared Keep pitch toggle preserves backing-track pitch from 50% to 150% using a stereo overlap-add stage on the read-ahead thread. Seeking, A/B markers, and linked recording retain source timing. [User guide](USER_GUIDE.md#practice-with-a-backing-track) · [Practice tests](../tests/practice/PracticeTests.cpp) |
| Independent pitch transposition | Implemented | Practice and Recorder share a −12 to +12 semitone control that changes the backing pitch at the selected speed. Keep pitch makes the shift relative to the original key. Loops and linked takes follow the original file timeline. [User guide](USER_GUIDE.md#practice-with-a-backing-track) · [Practice tests](../tests/practice/PracticeTests.cpp) |
| Chromatic tuner | Implemented | Standalone Practice and Live read the dry input and show note, frequency, and cents at A4 = 440 Hz. The Live tuner works with the monitor muted. [User guide](USER_GUIDE.md#tune-your-guitar) · [Tuner tests](../tests/tuner/TunerTests.cpp) |
| Practice session recording | Implemented | Save practice mix records a stereo 24-bit WAV with the processed guitar and backing at the Practice monitor levels. Recorder can reopen and audition the aligned mix alongside the guitar stems. [User guide](USER_GUIDE.md#record-a-guitar-take) · [Practice tests](../tests/practice/PracticeTests.cpp) |
| Editable Practice sessions | Implemented | Save and reopen the backing track reference, cue, loop markers and state, speed, transposition, pitch mode, and monitor levels. The session opens paused and shares its settings with Recorder. [User guide](USER_GUIDE.md#save-and-reopen-a-practice-session) · [Practice tests](../tests/practice/PracticeTests.cpp) |
| Relink missing Practice audio | Implemented | Locate a moved backing track, restore the saved settings, and use Save session to persist the replacement path. Unreadable or incompatible choices leave the current playback available. [User guide](USER_GUIDE.md#save-and-reopen-a-practice-session) · [Practice tests](../tests/practice/PracticeTests.cpp) |
| Performance looper | Implemented | Standalone transport captures and replays up to 30 seconds of stereo rig output. Includes overdub, undo and redo, loop level, 4/4 bar quantization, tempo sync, stereo 24-bit WAV export, and opt-in MIDI footswitches. Looper MIDI Learn accepts CC or Note On and saves assignments on Linux. [User guide](USER_GUIDE.md#control-the-looper-with-a-midi-footswitch) · [Looper tests](../tests/looper/LooperTests.cpp) |
| Live workspace and MIDI mapping | Partial | Standalone Live provides large factory and MIDI-assigned preset selectors, effect footswitches, tap tempo, tuner, and monitor mute. MIDI Learn handles Looper, rig bypass, effect switches, and independent Cinder and Headland expression. Linux stores MIDI assignments across restarts. Setlists, song sections, scenes, preset asset preloading, and configurable switching remain pending. [User guide](USER_GUIDE.md#play-from-the-live-workspace) · [MIDI and monitor tests](../tests/looper/LooperTests.cpp) |
| General multitrack editing | Deferred | The current scope is a guitar take with one backing track. Independent track recording, a timeline, and arrangement editing are beyond this milestone. |

## Effects and amplifiers

The Gear catalog maps product names to modules. The detailed status records device-level verification. [§8 Complete effects library](IMPLEMENTATION_GUIDE.md#8-complete-effects-library) · [§9 High-quality amplifier simulation](IMPLEMENTATION_GUIDE.md#9-high-quality-amplifier-simulation) · [Gear catalog](../src/ui/hardware/StudioDevices.h) · [Detailed status](../IMPLEMENTATION_STATUS.md#current-studio)

| Category | Implemented | Pending or awaiting verification |
| --- | --- | --- |
| Dynamics | Hush, Relay, Phosphor, Latch, Longleaf, and Headland. Headland provides click-free stereo attenuation with independent, automatable treadles. [Volume DSP](../src/features/effects/dynamics/VolumePedal.cpp) · [User guide](USER_GUIDE.md#control-volume-with-headland) | Expander, limiter, and clean boost are pending. |
| Stillwire noise suppressor | DSP and hardware assets are registered in Gear. Version 82 rigs with Stillwire are covered by preset recall tests. [Noise suppressor DSP](../src/features/effects/dynamics/NoiseSuppressor.cpp) | Verification pending for 50 and 60 Hz hum rejection, hiss reduction, note preservation, and hardware controls and meter. |
| Drive and distortion | Ember, Lucent, Briar, Keystone, Redcrest, Rivet, Gravemark, Slagline, Quill, Patina, Halation, Filament, Oxide, and Daybreak | The guide's drive categories are represented. |
| Modulation | Tidelight, Slipstream, Sundrift, Lumenfall, Splitbeam, Parallax, Turntide, Aureole, and Meridian | Dedicated analog-style chorus, dimension chorus, through-zero flanger, and multi-stage phaser. |
| Delay | Afterimage covers digital stereo delay. Driftwood, Windlass, Crosswind, Undertow, Waypoint, Breakwater, Moonwake, and Starfall cover the other voices. Tempo sync, subdivisions, tap tempo, and spillover are available. | A separate digital delay voice beyond Afterimage and optional controlled self-oscillation. |
| Reverb | Stillroom, Atrium, Silverline, Twangline, Glasshouse, Highvault, Nightbloom, Prismveil, Backwash, and Stonefield. Stonefield can load a custom WAV IR. | The guide's ten reverb types are represented. |
| Filters and EQ | Vector, Terrace, Ridgeline, Airlock, Dusk, Cinder, Glint, Kestrel, Aperture, and Larkspur. Circuit amps provide tone-stack controls. | A separate three-band amp-style EQ module. |
| Pitch and special effects | Octave processing exists inside Halation and the shimmer effects. | Dedicated octaver, pitch shifter, detune, harmonizer, expression pitch, validated polyphonic pitch, freeze, swell, feedback simulator, and guitar synth. |
| Utility and routing modules | Standalone Practice tuner, input and output gain, routing split and blend, cabinet pan and polarity, and channel width within supported effects. | Dedicated spectrum analyzer, oscilloscope, width, polarity, mixer, clean blend, ABY, and balance modules. |
| Circuit amplifier library | Fifteen models with distinct voicings and working controls. The amp response suite covers dynamics, chords, bends, sustain, and stereo behavior. | Human listening and physical reference validation. [Amp response tests](../tests/dsp/AmpResponseTests.cpp) |

## Studio, presets, cabinets, and NAM

Requirements in [§10 Neural Amp Modeler integration](IMPLEMENTATION_GUIDE.md#10-neural-amp-modeler-integration), [§11 Cabinet and microphone simulation](IMPLEMENTATION_GUIDE.md#11-cabinet-and-microphone-simulation), [§13 Signal chain and routing](IMPLEMENTATION_GUIDE.md#13-signal-chain-and-routing), and [§§14–21 Studio, presets, and tone](IMPLEMENTATION_GUIDE.md#14-photorealistic-hardware-ui).

| Feature | Status | Scope, evidence, or remaining work |
| --- | --- | --- |
| Signal chain editor | Implemented | Insert, remove, replace, reorder, duplicate, bypass, copy/paste, per-effect presets, and routing undo/redo. One split with two latency-aligned stereo branches supports dual amps/cabs and dry branches. [Architecture](../ARCHITECTURE.md) |
| Expanded routing | Pending | Additional splits, module groups, global effects, and dedicated crossover or ABY routing. |
| Hardware controls and layouts | Implemented | Custom native editor, fullscreen, front-facing original hardware, interactive knobs and switches, numerical controls, and cable-free Gear thumbnails. The Blender pipeline generates images and control coordinates. [Hardware pipeline](../HARDWARE_ASSET_PIPELINE.md) |
| Gear browsing and accessibility | Partial | Gear categories, thumbnails, hints, focus indicators, and precise controls are available. Gear search, favorites, recent items, collapsible panels, guided Beginner mode, and broader accessibility validation remain open. |
| Preset library and recall | Partial | Searchable factory presets, user `.cyfrin` files, `.cyfrinfx` effect presets, version migration, and DAW recall. Sweet Child Lead includes Redcrest distortion and Silverline plate reverb. Saved presets can be assigned to MIDI programs in standalone. An organized user library, favorites, tags, recent presets, renaming and duplication tools, setlists, backups, and portable asset bundles remain pending. [Preset browser](../src/ui/components/PresetLibrary.cpp) · [Sweet Child Lead](USER_GUIDE.md#sweet-child-lead) |
| Cabinet convolution and microphone controls | Implemented | Eight cabinet models, custom WAV IRs, three convolution modes, dual modeled microphones per slot, draggable discrete positions, Coil D1 distance, blend, polarity, relative delay, level, pan, and cut filters. Imported WAVs use their embedded response. [User guide](USER_GUIDE.md) |
| Expanded cabinet acoustics | Pending | Licensed measured IR coverage, finer placement and angle control, and an independent room ambience mix. Current room response comes from modeled microphone selections. |
| NAM import, library, and calibration | Implemented | Supported mono LSTM captures, local metadata search and favorites, calibration and trim per amp slot, and automatic downstream cabinet handling with override. The device or host rate must match the capture. [NAM design](../DSP_DESIGN.md) |
| Expanded NAM compatibility and capture | Pending | Sample-rate conversion and broader architectures, plus capture, alignment checks, training, evaluation, and export. |
| Melodic lead workflow | Partial | Factory lead rigs and reference renders are available. Human listening and comparison against reference tones remain open. [Testing](../TESTING.md) |

## Engine, analysis, and release

Requirements in [§§3–7 Platform and engine](IMPLEMENTATION_GUIDE.md#3-technology-stack), [§12 Audio quality](IMPLEMENTATION_GUIDE.md#12-audio-quality-standards), and [§§22–31 Devices, analysis, and distribution](IMPLEMENTATION_GUIDE.md#22-audio-device-setup).

| Feature | Status | Scope, evidence, or remaining work |
| --- | --- | --- |
| Audio engine and plug-in integration | Implemented | Shared C++20 engine, JUCE standalone and plug-ins, mono/stereo processing, meters, output protection, latency-aligned bypass, host tempo, automation, session recall, and tail reporting. [Architecture](../ARCHITECTURE.md) |
| Audio device setup and diagnostics | Partial | Standalone device settings, input and output gain, virtual ALSA/JACK checks, and recorded latency evidence. Linux allows individual channel selection and fixes both the ALSA single-input crash and the duplex playback startup underrun. The physical UMC204HD playback queue was verified at 44.1 kHz and 512 samples. Guided input setup, live underrun and noise diagnostics, broader USB compatibility, and measured hardware round-trip latency remain open. [Device tests](../TESTING.md#linux-alsa-device-selection) · [Performance](../PERFORMANCE.md) |
| Offline render and analysis | Implemented | The CLI renders preset and cabinet WAVs, analyzes basic level and stereo metrics, and benchmarks blocks. [Renderer](../tools/audio-analysis/Render.cpp) |
| Intelligent tone matching | Pending | Reference-range analysis, calibration, candidate optimization, and loudness-matched comparisons. The guide's `--analyze-reference` and `--calibrate` commands remain pending in this checkout. [Renderer](../tools/audio-analysis/Render.cpp) |
| Natural-language tone suggestions | Partial | The core has a deterministic recommendation function with a test. An application workflow for generating and editing a rig from a text prompt remains pending. [Preset implementation](../src/core/parameters/Preset.cpp) |
| Automated verification | Partial | DSP, amp response, Recorder, Looper and MIDI, Practice, tuner, sanitizer, and asset checks are available. All six Linux desktop suites passed with Headland. The rack suite verifies both membership words and earlier rack layouts. [Rack test](../tests/dsp/DspTests.cpp) · [Verification](../TESTING.md) |
| Native builds and host validation | Verification pending | Linux standalone, VST3, and LV2 build locally. Earlier Linux VST3 builds passed pluginval level 5 and REAPER checks. Windows, macOS, and Audio Unit have build or CI definitions. Native host checks, packaging, signing, and release checks need evidence. [Desktop workflow](../.github/workflows/desktop.yml) · [Development](../DEVELOPMENT.md) |
| Licensing and distribution | Partial | Third-party inventory and package definitions are in place. Final redistribution review and release validation are open. [Third-party licenses](../THIRD_PARTY_LICENSES.md) |
| Community and cloud services | Deferred | Accounts, preset sync and backup, asset sharing, and marketplace remain optional. |

## Updating this tracker

When a task changes feature behavior, scope, verification, or a known blocker, update the affected row before closing the task. Record the verified scope and link to the relevant implementation, test, or user instructions. Keep remaining checks with the feature so the next task can resume from the same point.
