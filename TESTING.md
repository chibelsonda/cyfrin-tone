# Testing

Run `ctest --preset core` for the portable suite and `ctest --preset desktop` for the NAM-enabled build. The suite checks FFT partition boundaries, latency-aligned bypass, mono/stereo behavior, meters, delay timing, cabinet replacement, WAV limits, bounded parameters and a generated LSTM capture. The factory rigs render at 44.1, 48, 88.2 and 96 kHz under changing buffer sizes. The AudioProcessor wrapper is exercised by pluginval.

```sh
pluginval --strictness-level 5 --validate-in-process --validate \
  "build/desktop/CyfrinTone_artefacts/Release/VST3/Cyfrin Tone.vst3"
python3 tools/blender/validate_assets.py
```

Debug NAM builds enable Eigen's per-call allocation check during inference. The AddressSanitizer/UndefinedBehaviorSanitizer preset tests the portable build. On restricted environments where LeakSanitizer cannot inspect the process, run `ASAN_OPTIONS=detect_leaks=0 ctest --preset sanitized` and report that limitation.

Manual acceptance includes the hardware knob and footswitch hit areas, parameter entry, persistence, compact layout, keyboard operation, real guitar monitoring and loudness-matched listening. The Linux fullscreen check covers the toolbar button, F11, Esc and restoration of window size and position at 2560×1440 and 800×600. See [implementation status](IMPLEMENTATION_STATUS.md) for which gates ran here.
