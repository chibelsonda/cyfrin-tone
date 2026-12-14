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

## Stonefield convolution

A DSP-only test on the Ryzen 9 9900X processed two enabled Stonefield instances with two-second stereo impulse responses. The benchmark used a synthetic stereo signal, a fully populated convolution history, and Decay at 65%.

| Sample rate | Buffer | p99 | p99.9 | Buffer deadline |
| --- | ---: | ---: | ---: | ---: |
| 48 kHz | 64 frames | 0.256 ms | 0.258 ms | 1.333 ms |
| 96 kHz | 64 frames | 0.271 ms | 0.424 ms | 0.667 ms |
| 192 kHz | 64 frames | 0.326 ms | 0.336 ms | 0.333 ms |
| 192 kHz | 128 frames | 0.509 ms | 0.534 ms | 0.667 ms |

At 192 kHz with two maximum-length responses, 128 frames provided more processing headroom in this test. Native driver scheduling and the other effects in a rig will affect the usable buffer size.

The Harbor Clean preset at 48 kHz processed 12,000 stereo blocks per run. The 64-frame run measured 126.4 µs at p99 against a 1,333.3 µs block deadline. The 256-frame run measured 404.0 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline on the Linux test machine.

The Sterling Clean preset ran 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 142.3 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 461.1 µs against a 5,333.3 µs deadline. Neither run exceeded its block deadline.

The Fieldnote Breakup preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 129.3 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 410.7 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

The Crownline Chime preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 141.3 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 486.1 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

The Rookwell Crunch preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 143.7 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 461.3 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

The Northwick Rock preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 156.9 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 500.9 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

## Noise-control callback timing

The Ryzen 9 9900X Linux x64 release build processed 12,000 stereo blocks per noise-control rig at 48 kHz and 128 frames. The eight runs included the corresponding amp, cabinet and any time effects in each rig. P99 ranged from 217 to 318 µs against a 2,667 µs deadline, with zero late blocks. Quiet Spectrum with its clean rig reached a 318 µs p99. The benchmark measures offline engine callbacks and excludes interface scheduling. The default zero-lookahead configuration adds no delay beyond the rest of the rack. The optional Precision Gate lookahead adds 3 ms per enabled lookahead setting, including while its effect is bypassed. [Verification](TESTING.md#noise-control-verification)
