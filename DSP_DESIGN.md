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
| Afterimage | Filtered stereo cross-feedback delay, fractional taps, bounded feedback, tempo subdivisions |
| Atrium | Stereo pre-delay and diffusion feeding an eight-line damped feedback delay network |

The factory cabinet IR models a voiced speaker with filtered direct response and synthetic reflections. The FIR export is supplied for comparisons. Import accepts mono or stereo WAV and averages stereo channels for a common cabinet response. Windowed-sinc resampling and a gain bound precede convolution preparation.

Bypass, module reorder and replacement preserve the fixed 140-sample graph latency. Two 6-sample alignment paths pair with the nonlinear stages. Cabinet FFT computation adds 128 samples. A short dry crossfade surrounds a serial permutation. The hall and echo retain state while their stages are bypassed. Effect disable fades the complete stage output, including its tail.

The NAM adapter loads supported mono LSTM configurations at the capture sample rate. It sends each audio channel through an independent recurrent state. Capture input and output are external gain trims. A small build-time adaptation keeps recurrent Eigen calculations in preallocated storage. Models and IRs are prepared and freed outside processing.

The tone generator is a local deterministic keyword mapper with bounded values. It builds on the four factory presets.
