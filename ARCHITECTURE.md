# Architecture

Cyfrin Tone uses C++20. A portable engine owns the stereo processing state. The JUCE AudioProcessor adapts that engine to native audio devices and plug-in hosts. The command-line renderer uses the same engine for repeatable audio examples and diagnostics. UI components attach to versioned host parameters and never process audio.

```text
Standalone devices / VST3 / AU / LV2
            ↓
 JUCE AudioProcessor + fixed host parameter map
            ↓
 input gain → serial rig → wet/dry → output gain → protection
            ↑
 offline WAV renderer and tests
```

The channel pair is initialized from mono or stereo input. The engine owns scratch and delay memory and allocates it in prepare. The host wrapper snapshots atomic parameters once per block. Smoothers, effect histories and meter accumulators are audio-thread-owned. The interface thread reads peak and RMS from lock-free atomics. Settings and disk operations run outside audio processing.

Initial host automation IDs track module identity. Serial reordering uses a bounded permutation of fixed effect instances, so reordering cannot retarget automation. Future duplicate modules require stable slot identities and a migration policy. Future prepared assets must use bounded handoff, crossfading and off-thread retirement.

See [implementation plan](docs/IMPLEMENTATION_PLAN.md) for phase gates and [implementation status](IMPLEMENTATION_STATUS.md) for evidence.
