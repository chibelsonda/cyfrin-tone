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

For a retained effect ahead of a removed effect, standby voices are allocated at standalone device preparation or at the start of a reamp that replays Live spillover. A replacement Stonefield asset receives its spare history on the publisher. Its immutable impulse spectra are shared between the active and spare processors. At handoff the callback exchanges prepared storage and renders the voices used by the old and new routes. A Linux release benchmark of the original algorithmic reserve measured about 22 MiB more peak resident memory at 48 kHz and 88 MiB more at 192 kHz. These measurements cover preparation of one engine with standard cabinet convolution and exclude the current Stonefield reserve, the UI, and the audio device. [Voice storage](src/core/audio/TimeEffects.cpp) · [Handoff](src/core/audio/EngineSpillover.cpp)

## Serial Atrium preset switching

The release engine ran a stereo amp and cabinet into Atrium and Daymark on one Ryzen 9 9900X logical CPU. A recall kept Atrium and removed Daymark. Each measurement covered the first two seconds after recall in 128-frame blocks, with synthetic guitar-band input.

| Sample rate | Block deadline | Clear tails p99 | Keep matching tails p99 |
| --- | ---: | ---: | ---: |
| 48 kHz | 2,667 μs | 96 μs | 124 μs |
| 192 kHz | 667 μs | 98 μs | 128 μs |

At 192 kHz, the first carry run had one elapsed block above the deadline out of 3,000. In the repeat run shown here, all blocks met the deadline and the slowest carry block took 181 μs. These timings cover DSP callbacks outside the native audio driver. [Verification](TESTING.md#live-preset-tail-policy)

## Stonefield convolution

A DSP-only test on the Ryzen 9 9900X processed two enabled Stonefield instances with two-second stereo impulse responses. The benchmark used a synthetic stereo signal, a fully populated convolution history, and Decay at 65%.

| Sample rate | Buffer | p99 | p99.9 | Buffer deadline |
| --- | ---: | ---: | ---: | ---: |
| 48 kHz | 64 frames | 0.256 ms | 0.258 ms | 1.333 ms |
| 96 kHz | 64 frames | 0.271 ms | 0.424 ms | 0.667 ms |
| 192 kHz | 64 frames | 0.326 ms | 0.336 ms | 0.333 ms |
| 192 kHz | 128 frames | 0.509 ms | 0.534 ms | 0.667 ms |

At 192 kHz with two maximum-length responses, 128 frames provided more processing headroom in this test. Native driver scheduling and the other effects in a rig will affect the usable buffer size.

A paired Linux DSP benchmark on the same CPU switched both Stonefield slots after three seconds of continuous signal. Each incoming and outgoing stereo IR was two seconds long, with Decay at 100%. Each run measured four seconds of 128-frame callbacks on one logical CPU with denormals flushed. The optimized late convolver uses a real FFT, skips products involving exactly silent partitions, and selects an AVX2 frequency-bin loop when the Linux x86-64 build and CPU support it. [Convolver](src/core/dsp/Convolver.cpp) · [Transition renderer](src/core/audio/EngineConvolution.cpp)

| Rate | p99 before | p99 after | Callback deadline | Late blocks before | Late blocks after |
| --- | ---: | ---: | ---: | ---: | ---: |
| 48 kHz | 0.531 ms | 0.376 ms | 2.667 ms | 0 / 1,500 | 0 / 1,500 |
| 192 kHz | 1.037 ms | 0.538 ms | 0.667 ms | 4,791 / 6,000 | 0 / 6,000 |

At 192 kHz the optimized run measured 0.563 ms at p99.9 and a 0.599 ms maximum. An earlier optimized run measured 0.522 ms at p99 with one late block. This benchmark isolates the DSP transition during IR replacement.

The mixed Live benchmark used two Stonefield instances with two-second stereo IRs. Both stayed in the incoming preset while the two delays they fed were removed. The old route drained alongside the new one for four seconds. The real FFT for Stonefield's 128-sample partitions preserves the first reflection's timing and cuts the cost of the early response. In a paired 192 kHz run at 100% Decay, p99 dropped from 0.620 ms to 0.439 ms, and late callbacks fell from 9 to 3 out of 6,000. The 128-frame deadline was 0.667 ms. [Early convolver](src/features/effects/reverb/ConvolutionReverb.cpp) · [Live spillover renderer](src/core/audio/EngineSpillover.cpp)

Separate runs with the rebuilt engine measured elapsed time and DSP-thread CPU time on the same Ryzen 9 9900X logical CPU. All callbacks met the deadline in those runs. [Full-rig ALSA verification](#native-alsa-live-verification)

| Rate | Decay | Elapsed p99 | Maximum elapsed | Maximum CPU time | Late callbacks |
| --- | ---: | ---: | ---: | ---: | ---: |
| 48 kHz | 100% | 0.261 ms | 0.295 ms | 0.294 ms | 0 / 1,500 |
| 48 kHz | 65% | 0.260 ms | 0.314 ms | 0.281 ms | 0 / 1,500 |
| 192 kHz | 100% | 0.490 ms | 0.557 ms | 0.557 ms | 0 / 6,000 |
| 192 kHz | 65% | 0.432 ms | 0.552 ms | 0.484 ms | 0 / 6,000 |

The Harbor Clean preset at 48 kHz processed 12,000 stereo blocks per run. The 64-frame run measured 126.4 µs at p99 against a 1,333.3 µs block deadline. The 256-frame run measured 404.0 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline on the Linux test machine.

The Sterling Clean preset ran 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 142.3 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 461.1 µs against a 5,333.3 µs deadline. Neither run exceeded its block deadline.

The Fieldnote Breakup preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 129.3 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 410.7 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

The Crownline Chime preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 141.3 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 486.1 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

The Rookwell Crunch preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 143.7 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 461.3 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

The Northwick Rock preset processed 12,000 stereo blocks at 48 kHz for each buffer size. The 64-frame run measured 156.9 µs at p99 against a 1,333.3 µs deadline. The 256-frame run measured 500.9 µs at p99 against a 5,333.3 µs deadline. Both runs had zero blocks over the deadline.

## Native ALSA Live verification

JUCE's ALSA callback clocked the standalone processor through the host's USB Audio device `0db0:422d` at 192 kHz. The full rig used Ironwake Rhythm's gate, drive, amp and cabinet, then split through an EQ and boost. Two Stonefield instances with two-second stereo IRs and 100% Decay stayed in both saved rigs. Live recall removed the digital delay after each Stonefield. A synthetic input drove the rig and the physical playback endpoint received digital silence. ALSA negotiated stereo `S32_LE`, with a hardware buffer of four periods in each run.

| ALSA period | Hardware buffer | Callback deadline | p99 | Maximum | Callbacks over one period | Driver underruns |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 128 frames | 512 frames | 0.667 ms | 0.581 ms | 0.958 ms | 21 / 6,000 | 0 |
| 128 frames, repeat | 512 frames | 0.667 ms | 0.688 ms | 0.930 ms | 69 / 6,000 | 0 |
| 256 frames | 1,024 frames | 1.333 ms | 1.229 ms | 1.768 ms | 15 / 3,000 | 0 |
| 512 frames | 2,048 frames | 2.667 ms | 2.489 ms | 3.139 ms | 8 / 1,500 | 0 |

Callback timings include entering the processor lock and rendering the block. The four-second windows begin with Live recall after three seconds of warmup. Driver underruns are counted separately, so a block exceeding one period can be absorbed by the playback queue. The UMC204HD and a physical guitar input remain to be checked. [Tail verification](TESTING.md#live-preset-tail-policy)

### Recorded guitar callback comparison

The same full-rig Live recall ran on the USB device at 192 kHz and 128 frames with the repository's recorded 48 kHz guitar DI resampled to 192 kHz. The callback ran on one logical CPU for each paired comparison. The render-order optimization builds a list of warmed and latency-bearing stages each block, so dormant slots do not require a per-sample dispatch. Each pair used the same rig, IRs, driver, and input. The second pair ran in reverse build order. [Render order](src/core/audio/Engine.cpp) · [Guitar input fixture](tests/fixtures/audio/reference-di.wav)

| Pair | p99 before | p99 after | Callbacks over 0.667 ms before | After |
| --- | ---: | ---: | ---: | ---: |
| 1 | 0.833 ms | 0.473 ms | 2,439 / 6,000 | 3 / 6,000 |
| 2 | 0.585 ms | 0.454 ms | 14 / 6,000 | 0 / 6,000 |

ALSA reported zero playback underruns in all four runs. Hardware playback received digital silence and the recorded DI drove the rig inside the callback. The separate offline comparison with fixed 128-frame blocks measured a p99 reduction from 0.421 ms to 0.287 ms. [PCM comparison](TESTING.md#live-preset-tail-policy)

## Ember oversampling modes

An isolated stereo Ember instance processed 12,000 blocks of 128 input frames per mode on one Ryzen 9 9900X logical CPU. The separate aliasing probe used maximum Drive and a 7,001 Hz sine. Residue is the energy outside DC and the in-band harmonics, relative to the total output power. All ratios place the decimator's impulse peak at six input frames.

| Mode | Median time at 48 kHz | 48 kHz residue | Median time at 192 kHz | 192 kHz residue |
| --- | ---: | ---: | ---: | ---: |
| Eco (2×) | 7.33 μs | −44.83 dBr | 7.30 μs | −73.55 dBr |
| Standard (4×) | 16.63 μs | −51.04 dBr | 16.46 μs | −83.00 dBr |
| High (8×) | 26.72 μs | −52.16 dBr | 26.62 μs | −90.93 dBr |

Standard produced the same sample hashes as the previous 4× implementation at both rates. During a mode change, more than one voice can render until the fade settles. These measurements cover settled modes. [Verification](TESTING.md#ember-oversampling-verification)

## Circuit amp oversampling modes

On one Ryzen 9 9900X logical CPU, an isolated stereo amp processed 12,000 blocks of 128 frames per settled mode. The alias probe used a 7,001 Hz sine at 0.25 peak, 85% Gain and −6 dB Master. Residue is relative to total output power and excludes DC and in-band harmonics.

| Amp at 48 kHz | Eco 2× median and residue | Standard 4× median and residue | High 8× median and residue |
| --- | ---: | ---: | ---: |
| Vesper 50 | 15.5 μs, −50.22 dBr | 29.4 μs, −53.74 dBr | 50.4 μs, −54.74 dBr |
| Ironwake 100 | 24.2 μs, −39.71 dBr | 41.8 μs, −53.81 dBr | 78.4 μs, −54.55 dBr |
| Orison 55 | 24.8 μs, −42.95 dBr | 44.4 μs, −45.29 dBr | 82.1 μs, −46.00 dBr |

At 192 kHz the improvement from Eco to High was under 0.4 dB for the three amps in this probe. The highest isolated median was 110.4 μs in Ironwake High. These timings exclude fades, the rest of the rack, and driver scheduling. [Verification](TESTING.md#circuit-amp-oversampling-verification)

## High-gain and fuzz oversampling

The initial stock probe covered the 14 drives available at the time. [Updated measurements for the two Redvale drives](TESTING.md#recording-alignment-and-hardware-quality-verification) A 4× and 8× trial on the nine drives using the causal oversampler found clear improvements on six at 48 kHz. Filament improved 0.24 dB in that comparison, while Oxide and Daybreak measured slightly higher residue at 8×. Their stock ratios and the antiderivative designs were retained.

An isolated release build processed 3,000 stereo 128-frame blocks per mode on one Ryzen 9 9900X logical CPU. The separate 7,001 Hz probe used maximum Drive and a 0.25 input peak at 48 kHz. Residue is output power outside DC and the in-band harmonics.

| Pedal | Standard 4× median and residue | High 8× median and residue | Residue reduction |
| --- | ---: | ---: | ---: |
| Redcrest | 18.4 μs, −24.12 dBr | 37.4 μs, −32.74 dBr | 8.62 dB |
| Gravemark | 26.3 μs, −24.26 dBr | 51.3 μs, −30.63 dBr | 6.36 dB |
| Slagline | 28.0 μs, −18.51 dBr | 54.7 μs, −29.84 dBr | 11.33 dB |
| Quill | 16.9 μs, −22.74 dBr | 33.7 μs, −28.64 dBr | 5.89 dB |
| Patina | 27.7 μs, −29.65 dBr | 54.6 μs, −35.04 dBr | 5.39 dB |
| Halation | 21.8 μs, −28.86 dBr | 44.5 μs, −33.69 dBr | 4.83 dB |

The same probe at 96 kHz found a reduction of about 1.1 to 10.0 dB, depending on the pedal. Timing measures settled modes, without the 12 ms crossfade, other stages, or audio driver scheduling. [Verification](TESTING.md#selectable-drive-oversampling-verification)

## Cabinet room return

A Linux release benchmark timed 4,000 stereo blocks of 128 frames on one Ryzen 9 9900X logical CPU. Two cabinet slots each processed a pair of close microphones. With Room enabled, packed real FFTs share prepared response spectra and stagger the two channel boundaries. At 0%, the room FFTs are idle.

| Sample rate and mode | P99 with Room at 0% | P99 with Room at 40% |
| --- | ---: | ---: |
| 48 kHz, Standard | 167 μs | 174 μs |
| 48 kHz, Low Latency | 164 μs | 174 μs |
| 192 kHz, Standard | 212 μs | 236 μs |
| 192 kHz, Low Latency | 223 μs | 245 μs |

The timings isolate cabinet processing and exclude the rest of the rig, asset crossfades, and audio driver scheduling. [Verification](TESTING.md#cabinet-room-ambience-verification)

## Noise-control callback timing

The Ryzen 9 9900X Linux x64 release build processed 12,000 stereo blocks per noise-control rig at 48 kHz and 128 frames. The eight runs included the corresponding amp, cabinet and any time effects in each rig. P99 ranged from 217 to 318 µs against a 2,667 µs deadline, with zero late blocks. Quiet Spectrum with its clean rig reached a 318 µs p99. The benchmark measures offline engine callbacks and excludes interface scheduling. The default zero-lookahead configuration adds no delay beyond the rest of the rack. The optional Precision Gate lookahead adds 3 ms per enabled lookahead setting, including while its effect is bypassed. [Verification](TESTING.md#noise-control-verification)

## Multitrack project renderer

The Ubuntu 24.04 Release build rendered 16 seconds of a short generated fixture in approximately 9 ms with four tracks, 16 ms with eight, 31 ms with sixteen, and 61 ms with thirty-two. Each lane used the same cached WAV source and the renderer ran in 512-sample blocks at 48 kHz. The measurement covers the float decoder and mixer in a warm-cache offline test. Measurements for callback deadlines, unique files on disk, live NAM and convolution load, and device synchronization remain pending. Reproduce it with the project test binary. [Reproducible test](TESTING.md#multitrack-project-verification)

The live mixer benchmark on Ubuntu timed 24 prebuffered callbacks at 48 kHz with 512 frames per callback. Average mix times for 4, 8, 16, and 32 tracks were approximately 5, 10, 20, and 40 µs. The longest 32-track mix was 52 µs. The measurement includes gain, stereo summing, metering, and FIFO consumption on generated mono-heavy tracks. It excludes disk decoding, the guitar rig, and the audio driver. A full 32-track pre-fader queue holds 24 MiB of float samples. [Project tests](TESTING.md#multitrack-project-verification)

The Recorder expansion rerun averaged 5.4, 10.7, 19.1, and 39.3 µs per prebuffered 512-frame mix at 4, 8, 16, and 32 tracks. The longest 32-track callback in this fixture took 48.2 µs, and offline rendering of the 16-second 32-track fixture took 51.7 ms. These measurements isolate the mixer and renderer under the generated fixture. The backing playback regression runs a 185-second asset and tests sample-exact recovery after a separate simulated reader stall. [Reproduce the Recorder verification](TESTING.md#recorder-playback-and-mixdown-verification)

## Independent rig callback budget

`build/desktop/cyfrin-render --bench strata-rhythm 64 4` times four independent Strata Rhythm DSP instances on one callback thread. On the Ryzen 9 9900X Linux Release build, p99 was 169 µs for one rig, 301 µs for two rigs, and 604 µs for four rigs at 48 kHz with 64-frame blocks. None of those 12,000-block runs missed the 1,333 µs block budget. At 32 frames, four rigs missed the 667 µs budget twice. The fixture uses generated audio and the factory amp and cabinet. Recorder now supports two live rigs. A separate two-rig run at 32 and 64 frames stayed inside both block budgets for all 12,000 blocks at each size. These runs exclude hardware scheduling, disk writes, and custom NAM or long-IR workloads. Physical interface benchmarks remain open. [Benchmark command](tools/audio-analysis/Render.cpp)
