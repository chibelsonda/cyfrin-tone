# Implementation status

## Current studio

The editor places the selected device, cabinet and signal chain between the preset library and Gear browser. The full-width footer shows input and output levels. The three studio presets use Ember distortion, Vesper 50 and the Foundry cabinet. Hardware knobs, numeric controls and cabinet filters use the same parameter state for standalone and plug-in builds.

| Area | State | Evidence or remaining gate |
| --- | --- | --- |
| Linux standalone, VST3 and LV2 | Built | GCC 13.3/JUCE 8.0.12 on Ubuntu 24.04 x64 |
| Two-device studio | Tested | Inspected front-facing hardware and parameter screenshots. Dragging Ember gain changed 36 to 50 and dragging Vesper gain changed 45 to 59. The footswitch bypassed Ember. |
| Shared real-time engine | Tested | 44.1/48/88.2/96 kHz, changing block sizes, latency-aligned bypass, finite stereo output and meters |
| Standalone virtual I/O | Tested | At 48 kHz, five minutes of playback with amp and pedal Gain sweeps across 128- and 256-frame buffers produced zero JACK xruns. A separate 60-second idle baseline at 128 frames recorded a single 128-frame gap. See [performance](PERFORMANCE.md). |
| VST3 | Validated | Tracktion pluginval strictness level 5 passed on Linux. |
| Physical audio and sound quality | Pending | USB interfaces, physical round-trip measurement and human listening |
| Windows/macOS | Configured | Native builds, packages, signing and DAW tests require their corresponding environments |

## Staged for later UI work

The DSP library retains the gate, compressor, eight-module serial rig, custom cabinet IR loader, EQ, stereo echo, hall reverb and bounded mono LSTM NAM loader. The offline CLI can render the full legacy reference rig. The current studio screen exposes the two-device workflow.

The remaining work includes expanded effects, module insertion and parallel routing, measured cabinet and microphone data, recording, practice, live scenes, capture training, calibration, tone analysis and full release validation.
