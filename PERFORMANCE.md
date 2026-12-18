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

## UMC204HD duplex timing

On December 18, 2026 the Linux Release [duplex check](TESTING.md#silent-umc204hd-duplex-check) used the physical UMC204HD USB interface with two inputs, four silent outputs and 24-bit WAV capture. Each row combines a controlled close after about one second with a second recording after reopen. The peak is the longer callback time observed in the pair, including the reference copy and internal output measurements.

| Rate | Period | Callback budget | Peak observed | Interrupted raw frames | Interrupted wet clip frames | Reopened frames per stem |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 44.1 kHz | 512 | 11.610 ms | 0.981 ms | 44,544 | 44,264 | 88,337 |
| 48 kHz | 256 | 5.333 ms | 0.631 ms | 48,128 | 47,848 | 96,137 |
| 48 kHz | 128 | 2.667 ms | 1.594 ms | 48,000 | 47,720 | 96,137 |
| 48 kHz | 64 | 1.333 ms | 0.243 ms | 48,000 | 47,720 | 96,137 |
| 96 kHz | 256 | 2.667 ms | 0.491 ms | 96,000 | 95,720 | 192,137 |
| 96 kHz | 128 | 1.333 ms | 0.289 ms | 96,000 | 95,720 | 192,137 |

All twelve captures reported zero driver xruns. The two raw WAVs in every take matched their JUCE input buffers exactly. The interrupted wet clip excluded the 280-frame undrained suffix in each run. The normal stop preserved all frames through the requested endpoint. The project reloaded and the journal recovery path matched each wet boundary. These short observations use a private memory-backed directory. They do not establish sustained disk performance, analog round-trip latency, signal quality or a worst-case callback bound.

The [revised checkpoint worker](TESTING.md#interrupted-capture-and-metadata-replacement) was retested at 48 kHz and 128 frames. Maximum observed callback times were 0.280 ms during the controlled interruption and 0.330 ms after reopen. Both runs reported zero xruns. Raw lengths were 48,000 and 96,137 frames, with 47,720 and 96,137 rendered wet frames respectively. This short follow-up used the same silent hardware output and temporary memory-backed storage.

## Live rig loop timing

The [seek regression](TESTING.md#live-rig-seek-and-invalidation) used a 48 kHz mono tone, NAM 0.5.4 example LSTM and Kindling 1×8 impulse. The reader started 103 frames into a 6,007-frame loop near the phrase end. Times are single Linux Release observations. Frozen seek includes validating the cache and reading the loop. Loop prime includes processing the live history before playback starts.

| Source | Freeze | Frozen seek | Live loop prime | Rig preparations | Peak difference from frozen |
| --- | ---: | ---: | ---: | ---: | ---: |
| 20 s before reuse | 1,205.66 ms | 56.81 ms | 2,504.73 ms | 4 observed | 0 |
| 20 s with reuse | 1,203.07 ms | 56.45 ms | 836.98 ms | 1 | 0 |
| 120 s with reuse | 6,114.85 ms | 305.22 ms | 4,855.20 ms | 1 | 0 |

The old reader rebuilt the rig at each wrap and failed the preparation count check. The worker now retains up to 2,097,152 stereo float frames (16 MiB) before faders for the overlap between one loop and the live phrase plus decay. Reuse avoids repeated warmup. A cold seek still scales with earlier audio, and longer overlaps can exhaust read-ahead on each wrap. Freeze long phrases before latency-sensitive work. These timings do not measure audio callback latency or establish a deadline guarantee.

## Writer stalls on an ALSA playback clock

The December 18, 2026 Linux Release run used the direct USB playback endpoint `0xdb0:0x422d`, 48 kHz, 256 frames per callback and a 5,333 µs period. [WriterStallTests](tests/recorder/WriterStallTests.cpp) measured generated input, the Recorder taps, a known 337-frame stereo delay and project playback. Timing excludes the live amp, device I/O and hardware buffer clearing. The output was silent. No device inputs were opened.

| Held writer | Result | Frames verified per WAV | Maximum render time | Over budget | Driver xruns | Release to saved |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 637.684 ms | Reached recording boundary | 120,064 | 6.92 µs | 0 | 0 | 2,307.15 ms |
| 2,239.73 ms | Queue full, saved early | 99,840 | 5.84 µs | 0 | 0 | 1,076.95 ms |

Release to saved includes any remaining capture, queue drain, file synchronization, verification, publication and polling. In the first case recording continued after release. In the second case the transport had already stopped. These single-run results measure a controlled writer delay. Physical media outages and analog round-trip latency still require separate tests. [Reproduction](TESTING.md#writer-stall-and-device-clock)

## Project writer queue under storage pressure

The [paced writer test](TESTING.md#writer-stall-and-device-clock) uses a silent software clock, 48 kHz, 256 frames per callback and 337 frames of rig delay. The previous queue stopped early during the new 495-callback hold. The revised layout reserves four seconds for this input configuration. The earlier ALSA results above used the original two-second queue.

| Held writer | Result | Frames checked on each of three WAVs | Maximum render time | Over budget |
| --- | --- | ---: | ---: | ---: |
| 2,638.85 ms | Reached the requested boundary | 216,064 | 16.21 µs | 0 |
| 4,238.65 ms | Stopped on queue exhaustion | 192,000 | 7.83 µs | 0 |

The hold starts after the writer reaches a real file write. The number of frames accepted before exhaustion depends on how much audio had already drained. Timings exclude the wait between callbacks. The test compares input, processed samples and playback position. No physical device was opened.

## Monitored overdub with concurrent export

On December 18, 2026 the Linux Release [overdub load check](TESTING.md#overdub-load-check) ran the standalone processor with a software clock at 48 kHz and 128 frames. For each row it streamed distinct stereo WAV files while monitoring one factory rig, capturing mono DI and stereo float WAVs, collecting active waveform peaks and rendering the original backing snapshot on a second worker. Each source contained two seconds of generated audio. The rig reported 280 samples of latency.

| Playback tracks | Load to read-ahead ready | DSP p99 | DSP max | Largest sampled writer backlog | Blocks during export |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 4 | 1.274 ms | 272.115 μs | 326.106 μs | 256 frames | 4 |
| 8 | 1.385 ms | 276.505 μs | 355.207 μs | 256 frames | 6 |
| 16 | 2.624 ms | 302.746 μs | 359.087 μs | 256 frames | 4 |

No timed processor call exceeded 2.667 ms across 750 blocks per row. All three runs observed 62 advances of the writer preview. Input generation, sleep, peak copies and queue sampling were outside the timed call. The queue sample excludes unpublished rig latency. An earlier run sampled up to 2,304 frames, so a larger backlog is possible. Export overlap counts calls sampled after the first progress notification and before job completion. The bounce occupied only a small part of each take.

GNU time reported 7.20 s elapsed, 0.60 s user, 0.12 s system, 10% CPU and 126,644 KiB peak RSS for the complete process including preparation and verification. These measurements cover a warm filesystem cache, an editor-closed processor and a short generated workload. They do not establish physical device deadlines, storage saturation, prolonged concurrent export performance or long-session stability.

## Sustained recording and export

The December 18, 2026 Linux Release [minute-long test](TESTING.md#sustained-overdub-and-export) streamed 16 separate 48 kHz stereo 24-bit WAVs and ran the monitored factory rig at 128 frames per block. It recorded one mono DI and a stereo processed WAV in float format. Payload rates were 4.608 MB/s of playback and 0.576 MB/s of capture, excluding exports. These are logical stream rates. The source files were recently generated and could be cached.

| Run | Result | Export worker | Finalization |
| --- | --- | --- | --- |
| Initial | Failed the writer deadline. Both WAVs later had 2,880,000 frames. All DI samples matched. | Export comparison did not finish verification | Over 4 s |
| File sync tracing, before the header fix | Passed | 59 matching renders | 32.87 ms |
| Checked final header sync | Passed | 64 matching renders. Worker active for 11,437 of 22,500 blocks | 344.82 ms |
| Save stage polling | Passed | 64 matching renders. Worker active for 10,258 of 22,500 blocks | 23.17 ms |
| Stop checkpoint with the earlier queue | Failed after 1,858,688 frames (38.72 s) | Full export check did not run | Writer already finished by the last callback |
| Revised project queue | Passed | 64 matching renders. Worker active for 11,947 of 22,500 blocks | 2,230.20 ms |

On the revised build, peak sampled backlog reached **101,888 frames** (2.12 seconds at 48 kHz), above the previous 96,000-frame capacity. The new queue held 192,000 frames. All 2,880,000 DI samples matched the reference and both recorded files had the expected length. The waveform advanced on 1,750 polls. The 99th percentile processing time was 276.33 μs, maximum 413.11 μs and zero of 22,500 timed calls exceeded 2,666.67 μs. At the first save poll 536 frames remained queued. Synchronization was visible after 1.07 ms with zero frames queued. The four-second deadline passed. Total wall time was 66.48 seconds with 25% CPU and 168,944 KiB peak RSS.

Both stems from the early stop contained 1,858,688 frames. An independent comparison of every DI sample to the reference sine found absolute error below 5 × 10⁻⁹. The failure message omitted the stop reason. The load test now logs the recorder notice, playback position, peak queue sample and export overlap if a take ends early. A controlled stall reproduced buffer exhaustion separately. The reason for this specific stop is unknown.

The first instrumented run observed WAV synchronization after 1.07 ms with an empty writer queue. The initial poll saw 536 queued frames. The 99th percentile callback took 274.99 μs and the maximum took 380.00 μs. All 22,500 timed calls finished within budget. Separate 4, 8 and 16 lane runs reached sync after 2.12, 1.07 and 3.17 ms and finished saving after 91.53, 61.05 and 86.28 ms. Polls can miss brief stages. These elapsed times include scheduling and give no breakdown by system call.

On the preceding checked-header run, opening the manifest through read-ahead readiness took 2.60 ms. The processor reported 280 frames of latency. The 99th percentile was 276.86 μs and the maximum was 2,220.94 μs against 2,666.67 μs available. None of the 22,500 timed calls exceeded that interval. The largest sampled writer backlog was 8,704 frames and the waveform advanced on 1,862 polls. GNU time reported 24% CPU, 177,548 KiB peak RSS and 64.94 s wall time including setup and verification. No device was opened. The check excludes scheduler wakeup delay and cannot measure driver xruns. The storage deadline miss has not been reproduced reliably or attributed to the header ordering issue.

## Multitrack project renderer

On December 18, 2026 the Linux Release V2 fixture measured the following times at 48 kHz with 512-frame blocks. These are prebuffered mixer timings without active Hall, NAM or hardware I/O. They cannot establish driver latency or a worst-case callback bound.

| Tracks | Mean callback µs | Maximum µs | Offline 16 s mix, ms |
| --- | ---: | ---: | ---: |
| 4 | 5.22 | 8.06 | 7.29 |
| 8 | 9.94 | 13.27 | 14.53 |
| 16 | 19.72 | 22.51 | 29.03 |
| 32 | 38.39 | 43.17 | 58.29 |

An accelerated 96 kHz, 30-minute run verified all 172,800,000 frames of mono DI, stereo processed and stereo input WAVs. The earlier final synchronization and publication took 67.6293 seconds. In a separate run with [save progress polling](TESTING.md#arrangement-boundary-and-save-progress), publication took 82.53 seconds. Every busy poll during that wait reported WAV synchronization, starting with zero queued frames. The run took 133.11 seconds overall. The fixture wrote 3.456 GB of payload much faster than a real-time recording. It predates the additional header checkpoint at stop. With the final checkpoint and revised queue, the same test passed all three WAVs in 154.34 seconds total, including 101.843 seconds waiting for publication. The first poll showed zero queued frames and all busy samples showed file sync. See `build/v2-verification/queue-long.log`. The two runs had different storage conditions and cannot isolate the cost of the changes. These observations cannot establish the cause of the earlier one-minute timeout. Concurrent disk-intensive testing caused timeouts and a preview cadence failure. Run the [long fixture separately](TESTING.md#multitrack-v2-regression).

The Ubuntu 24.04 Release build rendered 16 seconds of a short generated fixture in approximately 9 ms with four tracks, 16 ms with eight, 31 ms with sixteen, and 61 ms with thirty-two. Each lane used the same cached WAV source and the renderer ran in 512-sample blocks at 48 kHz. The measurement covers the float decoder and mixer in a warm-cache offline test. See the separate [monitored overdub](#monitored-overdub-with-concurrent-export), [NAM and cabinet loop](#live-rig-loop-timing) and [UMC204HD timing](#umc204hd-duplex-timing) measurements. Their workloads differ from this cached renderer test. Reproduce it with the project test binary. [Reproducible test](TESTING.md#multitrack-project-verification)

The live mixer benchmark on Ubuntu timed 24 prebuffered callbacks at 48 kHz with 512 frames per callback. Average mix times for 4, 8, 16, and 32 tracks were approximately 5, 10, 20, and 40 µs. The longest 32-track mix was 52 µs. The measurement includes gain, stereo summing, metering, and FIFO consumption on generated mono-heavy tracks. It excludes disk decoding, the guitar rig, and the audio driver. A full 32-track pre-fader queue holds 24 MiB of float samples. [Project tests](TESTING.md#multitrack-project-verification)

The Recorder expansion rerun averaged 5.4, 10.7, 19.1, and 39.3 µs per prebuffered 512-frame mix at 4, 8, 16, and 32 tracks. The longest 32-track callback in this fixture took 48.2 µs, and offline rendering of the 16-second 32-track fixture took 51.7 ms. These measurements isolate the mixer and renderer under the generated fixture. The backing playback regression runs a 185-second asset and tests sample-exact recovery after a separate simulated reader stall. [Reproduce the Recorder verification](TESTING.md#recorder-playback-and-mixdown-verification)

## Independent rig callback budget

`build/desktop/cyfrin-render --bench strata-rhythm 64 4` times four independent Strata Rhythm DSP instances on one callback thread. On the Ryzen 9 9900X Linux Release build, p99 was 169 µs for one rig, 301 µs for two rigs, and 604 µs for four rigs at 48 kHz with 64-frame blocks. None of those 12,000-block runs missed the 1,333 µs block budget. At 32 frames, four rigs missed the 667 µs budget twice. The fixture uses generated audio and the factory amp and cabinet. Recorder now supports two live rigs. A separate two-rig run at 32 and 64 frames stayed inside both block budgets for all 12,000 blocks at each size. These runs exclude hardware scheduling, disk writes, and custom NAM or long-IR workloads. Physical interface benchmarks remain open. [Benchmark command](tools/audio-analysis/Render.cpp)

## Studio hardware rendering

The Linux x64 Release [hardware review](TESTING.md#studio-hardware-review) times 2,000 successive paints of the Hush rotary on a JUCE software surface after one warmup paint. The indicator sweeps 201 normalized positions. The table reports mean paint time and the peak resident set of the complete capture process from GNU time.

| Capture | 54 px | 108 px | Peak RSS |
| --- | ---: | ---: | ---: |
| Original panels, 107 devices and 642 snapshots | 20.22 µs | 70.39 µs | 492,608 KiB |
| Portrait panels, 116 devices and 787 snapshots | 26.97 µs | 76.41 µs | 505,444 KiB |

The redesigned dial cost about 6–7 µs more per paint in these runs. The process includes the processor, decoded images, UI components and PNG encoding. The second pass includes nine cabinets and 91 bypass snapshots, and part of that run overlapped compilation. Use these observations as a local reference only. They cannot isolate memory per pedal, predict host frame rates or establish audio latency.

The UI caches fixed dial artwork at 64, 128 and 256 pixels. Rotation updates the marker over the fixed lighting. Selecting a different device releases the previous pedal's composed stage image while keeping its parameter attachments alive. The Gear browser and chain use smaller, cable-free sources.

A separate muted standalone run on Xvfb at 2880 × 1760 and 200% UI scale reported 275,032 KiB resident in Linux `/proc/<pid>/status` with Ember selected and the Gear grid visible. This is a single point in a fresh session.

The complete overhead collection uses one source faceplate per amp for the live controls and reduced Gear image. The build no longer embeds the 16 redundant amp assemblies. The inventory cleanup removed 28 old PNGs totalling 52,610,371 bytes from the source tree. The isolated Linux run against `f1839c1` measured 25.11 µs and 82.52 µs per Hush dial at 54 and 108 pixels, with peak capture-process RSS of 394,100 KiB. Compilation overlapped the run. The separate muted 200% Ember standalone check reported 275,732 KiB resident.

## Multi-path routing

Linux Release on AMD Ryzen 9 9900X, GCC 13.3, `-O2`, JUCE 8.0.12 and NAM Core 0.5.4. On December 18, 2026 each rig ran at 44.1, 48, 88.2 and 96 kHz with 32, 64, 128, 256, 512, 1,024 and 2,048 frame blocks. Each cell measures 32,768 frames. The budget is elapsed producer time divided by the nominal audio duration. The table gives the largest **mean** budget fraction across the 28 cells per rig. See the [308 render rows](docs/routing/render.csv) and [28 recording rows](docs/routing/recording.csv) for block maxima in microseconds and per-cell results.

| Rig | Highest mean budget | Reported samples, maximum |
| --- | ---: | ---: |
| Serial amp and cabinet | 6.31% | 280 |
| Two circuit rigs | 12.02% | 134 |
| Three circuit rigs | 17.89% | 134 |
| Four circuit rigs | 23.41% | 134 |
| Four rigs with five memory taps | 23.83% | 134 |
| Wet-Dry-Wet | 9.62% | 134 |
| Nested pair | 12.76% | 134 |
| Post-amp loop | 6.98% | 134 |
| Two example LSTM instances | 15.08% | 234 |
| Four example LSTM instances | 29.41% | 234 |
| 24 processors across 16 successive ports | 44.47% | 6,662 |
| Four rigs with seven WAVs | 24.06% | 134 |

[Render harness](tests/dsp/core/RoutingBenchmark.cpp) times processRack after four warm-up blocks. The longest measured block took 9.92 ms at the processor limit. The highest process RSS was 86,368 KiB across the run. The first one-frame render of a prepared graph took up to 109.04 µs. This includes initial activation and excludes graph editing, asset preparation and live fade duration. The stress rig includes two banks of pitch, spectral, delay and convolution processing. Its algorithmic delay alone can make live monitoring impractical. The [earlier unrestricted test](docs/routing/unrestricted.csv) with the whole slot registry consumed 120.78–123.98% at 48 kHz. That result motivated the advanced graph cap of 24 stages. Cost varies with models and settings.

The [recording harness](tests/ui/RoutingReview.cpp) runs the producer faster than real time with the WAV worker active. It measures beginBlock, rack processing and endBlock. CPU time for the process during production reached 24.56% of nominal audio duration. Observed queue depth peaked at 2,048 frames. All 28 takes finalized at 32,768 frames with DI, processed, four paths and the merge armed. Final draining is outside the timer.

No timed blocks exceeded their nominal period in the final bounded runs. An earlier four-rig memory-tap pass at 96 kHz and 32 frames reached 364.76 µs against a 333.33 µs period. Short offline runs cannot establish device underrun rates, long-session stability or safe settings on another machine. The NAM cases use independent instances of the same Core example LSTM. Other models can require substantially more time.

```sh
cmake --build build/routing --target cyfrin-routing-benchmark cyfrin-routing-review
build/routing/cyfrin-routing-benchmark build/dependencies/NeuralAmpModelerCore-0.5.4/example_models/lstm.nam
HOME="$(mktemp -d)" build/routing/cyfrin-routing-review --benchmark
```
