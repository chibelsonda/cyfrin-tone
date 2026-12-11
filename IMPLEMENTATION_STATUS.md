# Implementation status

## Current studio

The focused editor displays Ember distortion and Vesper 50 simultaneously. The three studio presets use these devices and the amplifier's fixed cabinet voicing. Hardware and numeric controls edit the same DSP parameters. The monitor, device settings, program state, individual bypass and global bypass work through the shared audio processor.

| Area | State | Evidence or remaining gate |
| --- | --- | --- |
| Linux standalone, VST3 and LV2 | Built | GCC 13.3/JUCE 8.0.12 on Ubuntu 24.04 x64 |
| Two-device studio | Tested | Inspected front-facing hardware and parameter screenshots. Dragging Ember gain changed 36 to 50 and dragging Vesper gain changed 45 to 59. The footswitch bypassed Ember. |
| Shared real-time engine | Tested | 44.1/48/88.2/96 kHz, changing block sizes, latency-aligned bypass, finite stereo output and meters |
| Standalone virtual I/O | Tested | Routed a mono test signal through the app at 48 kHz/128 frames with JACK dummy input and captured both outputs. The non-realtime JACK server reported xruns during the broader smoke session. |
| VST3 | Validated | Tracktion pluginval strictness level 5 passed on Linux. |
| Physical audio and sound quality | Pending | USB interfaces, physical round-trip measurement and human listening |
| Windows/macOS | Configured | Native builds, packages, signing and DAW tests require their corresponding environments |

## Staged for later UI work

The DSP library retains the gate, compressor, eight-module serial rig, custom cabinet IR loader, EQ, stereo echo, hall reverb and bounded mono LSTM NAM loader. The offline CLI can render the full legacy reference rig. The current studio screen exposes the two-device workflow.

The remaining work includes expanded effects, module insertion and parallel routing, measured cabinet and microphone data, recording, practice, live scenes, capture training, calibration, tone analysis and full release validation.
