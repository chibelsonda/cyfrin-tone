# Implementation status

## Current studio

The editor places the selected device, cabinet and signal chain between the preset library and Gear browser. The full-width footer shows input and output levels. The three studio presets use Ember distortion, Vesper 50 and the Foundry cabinet. Hardware knobs, numeric controls and cabinet filters use the same parameter state for standalone and plug-in builds.

| Area | State | Evidence or remaining gate |
| --- | --- | --- |
| Linux standalone, VST3 and LV2 | Built | GCC 13.3/JUCE 8.0.12 on Ubuntu 24.04 x64 |
| Studio hardware controls | Tested | All six pedals use straight-on Blender renders with input and output plugs and cables. The assets and projected control coordinates passed validation. |
| Serial chain editing | Tested | Eight built-in modules support insertion, removal, replacement, reordering and routing undo and redo. A new REAPER project restored an inserted delay. A version 1 project retained its original order and parameter values after migration. |
| Duplicate pedal instances | Tested | Each of the six pedals has one independent copy. REAPER saved and reopened Ember 2 with its own Gain automation. Version 1 and 2 test sessions migrated with their original routing and parameter values. |
| Parallel chain editing | Tested | Two stereo branches with dry paths, an automatable blend and a fixed 280-sample latency. Impulse tests cover unequal branch latencies, independent echoes and live routing edits. |
| Dual amps and cabinets | Tested | Both branches can contain an independent amp and cabinet. Tests verify separate IRs, cabinet replacement, the second amp's NAM capture and its output trim, and sample-aligned blending. |
| Individual effect presets | Tested | All eight types round-trip their settings. The Linux standalone copied and pasted Ember controls, rejected their use on Vesper 50, and saved and loaded `.cyfrinfx` files while preserving Ember bypass. |
| Shared real-time engine | Tested | 44.1/48/88.2/96 kHz, changing block sizes, latency-aligned bypass, finite stereo output and meters |
| Standalone virtual I/O | Tested | At 48 kHz, five minutes of playback with amp and pedal Gain sweeps across 128- and 256-frame buffers produced zero JACK xruns. A separate 60-second idle baseline at 128 frames recorded a single 128-frame gap. See [performance](PERFORMANCE.md). |
| VST3 | Validated | Tracktion pluginval strictness level 5 passed on Linux. |
| Physical audio and sound quality | Pending | USB interfaces, physical round-trip measurement and human listening |
| Windows/macOS | Configured | Native builds, packages, signing and DAW tests require their corresponding environments |

## Staged for later UI work

The studio exposes the eight built-in modules. The DSP library also provides the custom cabinet IR loader and bounded mono LSTM NAM loader. The offline CLI can render the full legacy reference rig.

Pending work includes expanded effects, additional routing options, measured cabinet and microphone data, recording, practice, live scenes, capture training, calibration, tone analysis and full release validation.
