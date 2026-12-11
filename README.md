# Cyfrin Tone

Cyfrin Tone is a native guitar effects studio. The current app puts **Ember**, a tube-style distortion pedal, and **Vesper 50**, a boutique valve amplifier, together on one screen. Turn the hardware knobs directly, click Ember's footswitch, or open **Parameters** to enter precise values while keeping the hardware controls active.

Choose Vesper Lead, Vesper Clean or Ember Crunch to get started. The bottom panel shows live input and output levels and provides gain controls and output protection. Use **Options → Audio/MIDI Settings** in the standalone app to choose your audio interface. A DAW handles audio devices in plug-in mode.

## Build

```sh
cmake --preset desktop
cmake --build --preset desktop --parallel 4
ctest --preset desktop
```

Linux outputs are in `build/desktop/CyfrinTone_artefacts/Release/`. Launch **Standalone/Cyfrin Tone** or install the VST3 or LV2 bundle. See [development setup](DEVELOPMENT.md) for dependencies and [the user guide](docs/USER_GUIDE.md) for controls.

The [implementation status](IMPLEMENTATION_STATUS.md) tracks the two-device studio separately from DSP components staged for later UI work.
