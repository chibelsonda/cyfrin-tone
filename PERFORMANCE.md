# Performance

The baseline run used a Ryzen 9 9900X Linux x64 environment and a GCC 13.3 release build. The standalone command-line benchmark processed 12,000 synthetic stereo blocks of 64 samples at 48 kHz with the Singing Lead factory preset. Timing includes the shared engine and excludes native device scheduling.

```sh
build/core/cyfrin-render --bench singing-lead
```

The initial run recorded approximately 74 µs p50, 81 µs p95 and 96 µs p99. The maximum was 259 µs. Zero blocks exceeded the 1,333 µs buffer deadline in that run. Re-run under representative workloads and audio driver settings to establish capacity and underrun behavior.

Engine latency is 280 samples, or approximately 5.83 ms at 48 kHz. It reserves 128 samples for each cabinet and six samples for each amplifier and Ember stage. The fixed budget keeps DAW compensation stable as slots move between serial and parallel routing. Earlier measurements used 140 or 146 samples. Hardware round-trip latency requires a physical loopback test. Host buffering, converters and drivers contribute additional delay.

After adding the duplicate slots, the Vesper Lead DSP-only benchmark processed 12,000 blocks at 48 kHz and 128 frames. Its p99 was 109 µs and its maximum was 190 µs, with zero blocks over the 2,667 µs deadline.

## Standalone playback under control changes

The Linux release standalone ran Vesper Lead at 48 kHz on JACK 1.9.21 with the dummy driver and non-realtime scheduling. The test fed a continuous harmonic signal into the guitar input and captured the two app outputs. The active runs covered 308 hardware Gain drags across Vesper 50 and Ember.

| Workload | Frames per buffer | Duration | JACK xrun notifications | Skipped frames |
| --- | ---: | ---: | ---: | ---: |
| Idle controls | 128 | 60 s | 3 | 128 |
| Amp and pedal Gain sweeps | 128 | 180 s | 0 | 0 |
| Amp and pedal Gain sweeps | 256 | 120 s | 0 | 0 |

All three idle-run notifications arrived in the same second, with one 128-frame gap in JACK's frame clock. The server reported the app and both test clients still pending on that cycle. None of the three runs contained a full buffer of near-silence in the captured audio, a nonfinite sample, or a full-scale sample. The active captures peaked at −10.03 dBFS and their per-second RMS varied by about 3.6 dB.

In a separate DSP-only run, `build/desktop/cyfrin-render --bench vesper-lead 128` processed 12,000 blocks at 48 kHz. The p99 was 111 µs and the maximum was 197 µs against a 2,667 µs deadline. The virtual playback runs leave the cause of the idle xrun and physical interface stability open.

## Live preset lookahead

Live prepares one upcoming cue on a lower-priority worker at up to 192 kHz. The speculative cache holds at most six unused instances, covering two slots each for cabinet, NAM, and convolution reverb. The existing asset limits still apply, including a 32,768-frame maximum cabinet IR, a 1 MiB NAM file limit, and a two-second convolution reverb response limit. Out-of-order cues and assets that changed on disk use the normal loader when no compatible instance is available. A cache hit skips decoding and DSP preparation for the claimed asset. Cabinet and NAM changes still use their asset fades. Stonefield changes can render one extra convolution response per slot during the bounded decay. [Preloader](src/features/presets/LivePresetPreload.cpp) · [Asset preparation](src/features/presets/RigAssetPreparation.cpp)

For a retained algorithmic effect ahead of a removed effect, the standby voices are allocated at standalone device preparation or at the start of a reamp that replays Live spillover. At handoff the callback exchanges prepared delay storage and renders only the voices used by the old and new routes. Separate Linux release processes preparing the same default rig showed about 22 MiB more peak resident memory at 48 kHz and 88 MiB more at 192 kHz with the reserve enabled. These measurements cover preparation of one engine with standard cabinet convolution and exclude the UI and audio device. [Voice storage](src/core/audio/TimeEffects.cpp) · [Handoff](src/core/audio/EngineSpillover.cpp)

## Stonefield convolution

A DSP-only test on the Ryzen 9 9900X processed two enabled Stonefield instances with two-second stereo impulse responses. The benchmark used a synthetic stereo signal, a fully populated convolution history, and Decay at 65%.

| Sample rate | Buffer | p99 | p99.9 | Buffer deadline |
| --- | ---: | ---: | ---: | ---: |
| 48 kHz | 64 frames | 0.256 ms | 0.258 ms | 1.333 ms |
| 96 kHz | 64 frames | 0.271 ms | 0.424 ms | 0.667 ms |
| 192 kHz | 64 frames | 0.326 ms | 0.336 ms | 0.333 ms |
| 192 kHz | 128 frames | 0.509 ms | 0.534 ms | 0.667 ms |

At 192 kHz with two maximum-length responses, 128 frames provided more processing headroom in this test. Native driver scheduling and the other effects in a rig will affect the usable buffer size.

A separate Linux DSP run on the same CPU switched both Stonefield slots after three seconds of continuous signal. Each of the four incoming and outgoing stereo IRs was two seconds long, with Decay at 100%. With a 128-frame buffer, the four-second transition measured 0.76 ms at p99 at 48 kHz, with all 1,500 blocks within the 2.67 ms deadline. At 192 kHz, p99 was 1.39 ms and 5,304 of 6,000 blocks exceeded the 0.67 ms deadline. The run was pinned to one logical CPU with denormals flushed as in the plug-in callback. Simultaneous maximum-length swaps at 192 kHz need more DSP headroom. [Transition renderer](src/core/audio/EngineConvolution.cpp)

The Harbor Clean preset at 48 kHz processed 12,000 stereo blocks per run. The 64-frame run measured 126.4 µs at p99 against a 1,333.3 µs block deadline. The 256-frame run measured 404.0 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline on the Linux test machine.

The Sterling Clean preset ran 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 142.3 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 461.1 µs against a 5,333.3 µs deadline. Neither run exceeded its block deadline.

The Fieldnote Breakup preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 129.3 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 410.7 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

The Crownline Chime preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 141.3 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 486.1 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

The Rookwell Crunch preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 143.7 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 461.3 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

The Northwick Rock preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 156.9 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 500.9 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

## Noise-control callback timing

The Ryzen 9 9900X Linux x64 release build processed 12,000 stereo blocks per noise-control rig at 48 kHz and 128 frames. The eight runs included the corresponding amp, cabinet and any time effects in each rig. P99 ranged from 217 to 318 µs against a 2,667 µs deadline, with zero late blocks. Quiet Spectrum with its clean rig reached a 318 µs p99. The benchmark measures offline engine callbacks and excludes interface scheduling. The default zero-lookahead configuration adds no delay beyond the rest of the rack. The optional Precision Gate lookahead adds 3 ms per enabled lookahead setting, including while its effect is bypassed. [Verification](TESTING.md#noise-control-verification)

## Multitrack project renderer

The Ubuntu 24.04 Release build rendered 16 seconds of a short generated fixture in approximately 9 ms with four tracks, 16 ms with eight, 31 ms with sixteen, and 61 ms with thirty-two. Each lane used the same cached WAV source and the renderer ran in 512-sample blocks at 48 kHz. The measurement covers the float decoder and mixer in a warm-cache offline test. Measurements for callback deadlines, unique files on disk, live NAM and convolution load, and device synchronization remain pending. Reproduce it with the project test binary. [Reproducible test](TESTING.md#multitrack-project-verification)

The live mixer benchmark on Ubuntu timed 24 prebuffered callbacks at 48 kHz with 512 frames per callback. Average mix times for 4, 8, 16, and 32 tracks were approximately 5, 10, 20, and 40 µs. The longest 32-track mix was 52 µs. The measurement includes gain, stereo summing, metering, and FIFO consumption on generated mono-heavy tracks. It excludes disk decoding, the guitar rig, and the audio driver. A full 32-track pre-fader queue holds 24 MiB of float samples. [Project tests](TESTING.md#multitrack-project-verification)

The Recorder expansion rerun averaged 5.4, 10.7, 19.1, and 39.3 µs per prebuffered 512-frame mix at 4, 8, 16, and 32 tracks. The longest 32-track callback in this fixture took 48.2 µs, and offline rendering of the 16-second 32-track fixture took 51.7 ms. These measurements isolate the mixer and renderer under the generated fixture. The backing playback regression runs a 185-second asset and tests sample-exact recovery after a separate simulated reader stall. [Reproduce the Recorder verification](TESTING.md#recorder-playback-and-mixdown-verification)

## Independent rig callback budget

`build/desktop/cyfrin-render --bench strata-rhythm 64 4` times four independent Strata Rhythm DSP instances on one callback thread. On the Ryzen 9 9900X Linux Release build, p99 was 169 µs for one rig, 301 µs for two rigs, and 604 µs for four rigs at 48 kHz with 64-frame blocks. None of those 12,000-block runs missed the 1,333 µs block budget. At 32 frames, four rigs missed the 667 µs budget twice. The fixture uses generated audio and the factory amp and cabinet. Driver scheduling, disk writes, and custom NAM or IR workloads still need measurement before concurrent live rigs can be enabled. The standalone currently runs one live rig. [Benchmark command](tools/audio-analysis/Render.cpp)
