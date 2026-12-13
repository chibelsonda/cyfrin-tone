# Implementation plan

See the [feature tracker](FEATURE_STATUS.md) for current implementation status, outstanding work, and verification evidence.

See the [Guitar Performance and Recording Studio proposal](PERFORMANCE_RECORDING_STUDIO.md) for the standalone Recorder brief and review against the existing implementation.

| Phase | Deliverable | Acceptance gate |
| --- | --- | --- |
| 1 | Shared C++20 engine, JUCE wrappers, native device setup, gain, meters and host state | Build available formats. Verify pass-through, variable blocks, mono-to-stereo and state round-trip. Confirm a real device path when available. |
| 2 | Gate, compression, tube drive, boutique lead, cabinet convolution, EQ, delay, reverb and NAM | Validate impulse timing, finite output and gain staging at 44.1–96 kHz. Render original examples. Require human listening and licensed guitar DI before accepting reference tone quality. |
| 3 | Original 3D hardware, manifest, sprites and native studio | Render assets with Blender, inspect them and test control alignment, accessibility and multiple window sizes. |
| 4 | Chain editing, presets, MIDI, parallel branches and latency alignment | Test ordering, undo, state migration, bounded graph transitions, automation and impulse alignment. |
| 5 | Expanded effects, amplifiers and cabinet library | Gate each effect on response, stability, aliasing where applicable, performance and listening. |
| 6 | Recording, practice and live workflows | Validate file failure recovery, bounded recordings and loops, device reconnect and repeated live scene changes. |
| 7 | Matching, tone suggestions and capture | Validate on a licensed corpus, exercise cancellation and local operation and compare loudness-matched results. |
| 8 | Production packaging and host validation | Verify native builds, installers, host sessions, licensing, long-run and loopback metrics on each supported platform. |
| 9 | Optional online services | Proceed after local application gates pass and with explicit product scope. |
