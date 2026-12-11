# Testing

Run `ctest --preset core` for the portable suite and `ctest --preset desktop` for the NAM-enabled build. The suite checks FFT partition boundaries, latency-aligned bypass, mono/stereo behavior, meters, delay timing, cabinet replacement, WAV limits, bounded parameters and a generated LSTM capture. The factory rigs render at 44.1, 48, 88.2 and 96 kHz under changing buffer sizes. The AudioProcessor wrapper is exercised by pluginval.

```sh
pluginval --strictness-level 5 --validate-in-process --validate \
  "build/desktop/CyfrinTone_artefacts/Release/VST3/Cyfrin Tone.vst3"
python3 tools/blender/validate_assets.py
```

Debug NAM builds enable Eigen's per-call allocation check during inference. The AddressSanitizer/UndefinedBehaviorSanitizer preset tests the portable build. On restricted environments where LeakSanitizer cannot inspect the process, run `ASAN_OPTIONS=detect_leaks=0 ctest --preset sanitized` and report that limitation.

Manual acceptance includes the hardware knob and footswitch hit areas, parameter entry, persistence, compact layout, keyboard operation, real guitar monitoring and loudness-matched listening. The Linux fullscreen check covers the toolbar button, F11, Esc and restoration of window size and position at 2560×1440 and 800×600. See [implementation status](IMPLEMENTATION_STATUS.md) for which gates ran here.

The stacked layout was exercised at default and compact window sizes and at 2560×1440 fullscreen. The standalone check covers preset search and navigation, exclusive Gear filters, device selection, Vesper Gain, Ember bypass, cabinet bypass and Low cut, and restoring the compact window with Esc.

## Standalone audio continuity

Use a named JACK dummy server at 48 kHz and an isolated standalone configuration with input monitoring enabled. Select Vesper Lead. Route a continuous 110 Hz test tone with harmonics to the guitar input and capture both app outputs with a separate JACK client. Run a 60-second idle baseline at 128 frames, then run three minutes at 128 frames and two minutes at 256 frames with repeated Vesper and Ember Gain sweeps. Allow about ten seconds of idle playback before and after the sweeps.

```sh
jackd -r -n cyfrin_sustain -d dummy -r 48000 -p 128
```

Set `JACK_DEFAULT_SERVER=cyfrin_sustain` for the app and test clients. Repeat with `-p 256` for the second buffer size. Count JACK xrun notifications and frame-position gaps, and look for streaks with both stereo channels below −140 dBFS. Check both channels for nonfinite and full-scale samples, and compare output RMS across the control sweeps to verify that they reach the audio engine. The local run saves per-second capture statistics, UI event times, and server logs under `out/reports/standalone-sustain/`. See [performance](PERFORMANCE.md) for the measured results.
