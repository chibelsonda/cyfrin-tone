# DSP design

The stereo processor uses single-precision samples and limits imported data before preparation. Mono input is expanded to independent stereo processing channels. Gains, blends and effect bypasses are smoothed. Invalid buffer samples are zeroed. Output protection uses a zero-lookahead soft ceiling.

| Module | Implementation |
| --- | --- |
| Hush | Stereo peak detector with an envelope, smooth threshold and release-controlled gain |
| Relay | Stereo-linked VCA compressor with configurable threshold, ratio, attack, release and makeup |
| Ember | Frequency-dependent asymmetric saturation with fixed 4× interpolation and decimation |
| Vesper 50 | Two nonlinear stages with dynamic sag, voicing bands, independent presence and a master trim |
| Foundry 4×12 | 128-sample uniform partitions, 256-point FFT, overlap-add and adjustable post-convolution cuts |
| Vector | Peaking biquad with smoothed normalized coefficients |
| Tidelight | Two independently filtered cubic delay taps with sine modulation, stereo phase control and a dry blend |
| Slipstream | Two short cubic delay taps with stereo sine modulation, signed low-pass feedback and a wet low cut |
| Sundrift | Four first-order all-pass lattice stages per channel with a logarithmic stereo sweep and signed feedback |
| Lumenfall | Stereo gain modulation with a continuous sine, triangle and softened-square shape control |
| Splitbeam | Complementary first-order crossover with opposite tremolo phases on its bass and treble bands |
| Parallax | Stereo pitch modulation through two cubic delay taps with phase-offset sine sweeps |
| Turntide | Two-band rotary speaker with separate horn and drum speed ramps, amplitude modulation and cubic Doppler taps |
| Afterimage | Filtered stereo cross-feedback delay, fractional taps, bounded feedback, tempo subdivisions |
| Atrium | Stereo pre-delay and diffusion feeding an eight-line damped feedback delay network |

The factory cabinet IR models a voiced speaker with filtered direct response and synthetic reflections. The FIR export is supplied for comparisons. Import accepts mono or stereo WAV and averages stereo channels for a common cabinet response. Windowed-sinc resampling and a gain bound precede convolution preparation.

The rack reports 280 samples, which covers two 128-sample cabinets and four 6-sample amplifier and Ember stages. Parallel branches align to the longer path and pad the join to preserve that total. Tidelight has a 14 ms center delay with up to 8 ms of sweep in its wet path. Its blend leaves the dry timing and reported latency unchanged. Routing changes fade through the aligned dry path. Effect disable fades the stage output, including its tail, while the effect state stays warm.

Slipstream sweeps its wet delay between 0.5 and 5.5 ms at full depth. Cubic interpolation has an absolute weight sum of at most 1.25. The low-pass filter and ±70% feedback keep the loop gain below one. Sundrift sweeps the cutoff of its four all-pass stages around 620 Hz by up to two octaves in either direction. The normalized lattice limits energy gain as the coefficients move, and a one-sample return carries the ±65% feedback. The modulation pedals use the same smoothed stereo oscillator implementation with separate state per instance.

At full Depth, Lumenfall's gain spans zero to unity. Its Shape control blends continuously between three envelopes, and Width offsets the modulation phases by up to 180° across the two channels. At zero Depth the stage passes audio at unity gain.

Splitbeam uses a prewarped, topology-preserving low-pass filter. Subtracting its low-band output from the input produces the complementary high band. The two gain envelopes move in opposite phases, with a smoothed crossover adjustable from 180 Hz to 1.8 kHz.

Parallax outputs the modulated taps at full wet. At full Depth it sweeps between 1.5 and 6.5 ms, and a faster sweep produces a larger pitch deviation. The moving tap time is part of the effect. The rack still reports 280 samples.

Turntide splits the signal at 800 Hz for the horn and drum. The drum rotates at 78% of the horn speed and ramps more slowly. Separate stereo taps model changes in the distance to the virtual microphones. As a rotor approaches a microphone, the tap gets shorter and the gain increases. At 0% Depth the two bands recombine through a common 2 ms tap.

The NAM adapter loads supported mono LSTM configurations at the capture sample rate. It sends each audio channel through an independent recurrent state. Capture input and output are external gain trims. A small build-time adaptation keeps recurrent Eigen calculations in preallocated storage. Models and IRs are prepared and freed outside processing.

The tone generator is a local deterministic keyword mapper with bounded values. It builds on the four factory presets.
