# Cyfrin Tone

Cyfrin Tone is a native guitar effects studio with a searchable preset library, a hardware workspace and a signal chain. Select **Ember**, a tube-style distortion pedal, or **Vesper 50**, a boutique valve amplifier, from Gear or the signal chain. Turn the hardware knobs directly, click Ember's footswitch, or open **Parameters** to enter precise values while keeping the hardware controls active.

Choose Vesper Lead, Vesper Clean or Ember Crunch to get started. The bottom panel shows live input and output levels and provides gain controls and output protection. Use **Options → Audio/MIDI Settings** in the standalone app to choose your audio interface. A DAW handles audio devices in plug-in mode.

The cabinet panel below the selected device shows the active impulse response and provides cabinet bypass and low and high cut controls.

In Studio, choose **Split → Load rig template** to try dual, triple or four amps, post-cabinet Wet-Dry-Wet and frequency-split bass. [Edit routes, mix paths and record stems](docs/SIGNAL_ROUTING.md)

Open **Recorder** in the standalone app to create a multitrack song, overdub guitar or bass, and export stereo mixes or stems. The same panel includes saved takes, backing playback, and performance video. Start from **Project → Session templates** or open an existing arrangement. With four outputs enabled, you can send a separate [headphone mix and click](docs/RECORDING_PROJECTS.md#independent-headphone-mix) to outputs 3 and 4. [Recording guide](docs/RECORDING_PROJECTS.md) · [V2 verification and remaining work](IMPLEMENTATION_STATUS.md#multitrack-v2-checkpoints)

The standalone Recorder saves dry and processed guitar WAVs with optional backing and microphone stems, a recording mixer, and non-destructive take edits. Webcam capture uses FFmpeg with Video4Linux2 on Linux, AVFoundation on macOS, or DirectShow on Windows. Recorder supports MP4 delivery presets and reamped soundtracks. [Recording guide](docs/USER_GUIDE.md#record-a-performance-video)

## Build

```sh
cmake --preset desktop
cmake --build --preset desktop --parallel 4
ctest --preset desktop
```

Linux outputs are in `build/desktop/CyfrinTone_artefacts/Release/`. Launch **Standalone/Cyfrin Tone** or install the VST3 or LV2 bundle. See [development setup](DEVELOPMENT.md) for dependencies and [the user guide](docs/USER_GUIDE.md) for controls.

See the [feature tracker](docs/FEATURE_STATUS.md) for implemented features and remaining work, and [implementation status](IMPLEMENTATION_STATUS.md) for detailed verification results.

For source navigation, see the [application entry points and signal path](ARCHITECTURE.md#entry-points-and-lifecycle), [DSP design](DSP_DESIGN.md), and [Studio components](UI_DESIGN_SYSTEM.md#source-layout).
