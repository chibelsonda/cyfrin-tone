# Implementation status

## Current studio

The editor places the selected device, cabinet and signal chain between the preset library and Gear browser. The full-width footer shows input and output levels. The three studio presets use Ember distortion, Vesper 50 and the Foundry cabinet. Hardware knobs, numeric controls and cabinet filters use the same parameter state for standalone and plug-in builds.

| Area | State | Evidence or remaining gate |
| --- | --- | --- |
| Linux standalone, VST3 and LV2 | Built | GCC 13.3/JUCE 8.0.12 on Ubuntu 24.04 x64 |
| Studio hardware controls | Tested | All eighteen pedals use straight-on Blender renders with cables in the main hardware view and cable-free thumbnails in Gear. The assets and projected control coordinates passed validation. |
| Serial chain editing | Tested | Twenty built-in modules support insertion, removal, replacement, reordering and routing undo and redo. The Gear browser and the insert and replace menus group modules by type. |
| Duplicate pedal instances | Tested | Each of the eighteen pedals has one independent copy. REAPER saved and reopened Ember 2 with its own Gain automation. Version 1 and 2 test sessions migrated with their original routing and parameter values. |
| Parallel chain editing | Tested | Two stereo branches with dry paths, an automatable blend and a fixed 280-sample latency. Impulse tests cover unequal branch latencies, independent echoes and live routing edits. |
| Dual amps and cabinets | Tested | Both branches can contain an independent amp and cabinet. Tests verify separate IRs, cabinet replacement, the second amp's NAM capture and its output trim, and sample-aligned blending. |
| Stereo chorus | Tested | Tidelight exposes Rate, Depth, Width and Mix. Tests cover its fixed tap, stereo phase, smoothed automation and independent instances from 22.05 to 192 kHz. |
| Stereo flanger | Tested | Slipstream exposes Rate, Depth, signed Feedback, Width and Mix. Tests cover comb filtering, channel isolation and bounded feedback during live changes. |
| Four-stage phaser | Tested | Sundrift exposes Rate, Depth, signed Feedback, Width and Mix. Tests cover both notches, wet-only levels, stereo separation and feedback decay during live changes. |
| Stereo tremolo | Tested | Lumenfall exposes Rate, Depth, Shape and Width. Tests cover the pulse timing, waveforms, stereo phase and live automation. |
| Harmonic tremolo | Tested | Splitbeam exposes Rate, Depth, Crossover and Width. Tests cover alternating bands, crossover accuracy, stereo recombination and parameter smoothing. |
| Stereo vibrato | Tested | Parallax exposes Rate, Depth and Width. Tests cover measured pitch excursion, three tap positions, channel isolation and smoothed automation. |
| Rotary speaker | Tested | Turntide exposes Rate, Depth, Width and Mix. Tests measure separate horn and drum speeds, stereo movement, and smoothed speed and width changes. |
| Optical vibe | Tested | Aureole exposes Rate, Depth, Width and a Chorus/Vibrato selector. Tests cover uneven notch spacing, stereo motion, and smooth mode changes. |
| Stereo auto-pan | Tested | Meridian exposes Rate, Depth and Shape. Tests cover equal-power gain, three shape landmarks, fixed rack latency and smoothed control changes. |
| Bucket-brigade delay | Tested | Driftwood exposes Time, Feedback, Mod, Mix, and tempo sync. Tests cover all subdivisions, progressive darkening, bounded feedback, and crossfaded time changes. |
| Tape echo | Tested | Windlass exposes Time, Feedback, Wow, Flutter, Drive, Mix, and tempo sync. Tests cover playback filtering, saturation, independent modulation, smooth time changes, and per-slot timing. |
| Ping-pong delay | Tested | Crosswind exposes Time, Feedback, Start, Mix, and tempo sync. Tests cover alternating repeats, both starting sides, and independent timing and starting sides on two branches. |
| Individual effect presets | Tested | All twenty types round-trip their settings. The Linux standalone copied and pasted Ember controls, rejected their use on Vesper 50, and saved and loaded `.cyfrinfx` files while preserving Ember bypass. |
| Shared real-time engine | Tested | 44.1/48/88.2/96 kHz, changing block sizes, latency-aligned bypass, finite stereo output and meters |
| Standalone virtual I/O | Tested | At 48 kHz, five minutes of playback with amp and pedal Gain sweeps across 128- and 256-frame buffers produced zero JACK xruns. A separate 60-second idle baseline at 128 frames recorded a single 128-frame gap. See [performance](PERFORMANCE.md). |
| VST3 | Validated | Tracktion pluginval strictness level 5 passed on Linux. |
| Physical audio and sound quality | Pending | USB interfaces, physical round-trip measurement and human listening |
| Windows/macOS | Configured | Native builds, packages, signing and DAW tests require their corresponding environments |

## Staged for later UI work

The DSP library provides the custom cabinet IR loader and bounded mono LSTM NAM loader. The offline CLI can render the full legacy reference rig.

Pending work includes expanded effects, additional routing options, measured cabinet and microphone data, recording, practice, live scenes, capture training, calibration, tone analysis and full release validation.
