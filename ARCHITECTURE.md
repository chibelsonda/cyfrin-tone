# Architecture

Cyfrin Tone uses C++20. A portable engine owns the stereo processing state. The JUCE AudioProcessor adapts that engine to native audio devices and plug-in hosts. The command-line renderer uses the same engine for repeatable audio examples and diagnostics. UI components attach to versioned host parameters and never process audio.

```text
Standalone devices / VST3 / AU / LV2
            ↓
 JUCE AudioProcessor + fixed host parameter map
            ↓
 input gain → signal chain → wet/dry → output gain → protection
            ↑
 offline WAV renderer and tests
```

The channel pair is initialized from mono or stereo input. The engine owns scratch and delay memory and allocates it in prepare. The host wrapper snapshots atomic parameters once per block. Smoothers, effect histories and meter accumulators are audio-thread-owned. The interface thread reads peak and RMS from lock-free atomics. Settings and disk operations run outside audio processing.

Host automation IDs track stable slots. Every module has a second slot with separate DSP history and host parameter IDs ending in `_2`. A lock-free three-buffer handoff passes complete routing snapshots from the editor and host state loader to the audio thread. Removing a slot masks its enable parameter and preserves its controls. Version 40 adds two acoustic-simulator slots for a total of 86. Presets store the rack order as two hexadecimal digits per slot and membership as colon-separated unsigned decimal words, lowest word first. The loader accepts the earlier order encodings and single-word masks. Seven-bit split fields introduced in version 29 let either branch hold the full current rack. Versions 4–28 retain their split and blend on import using their original field widths, and versions 1–3 open as serial rigs.

The rack supports one split with two stereo branches and a linear blend at their join. Either branch can contain a full amp and cabinet. Each slot runs once per sample. The engine delays the shorter branch to meet the longer one and adds the remaining delay at the join to maintain 280 samples through the whole rig. Structural edits fade through the latency-aligned dry path and give the compensation buffers time to fill before fading back in. IR and capture replacements prepare off the audio thread and crossfade within their own slot.

The routing snapshot carries per-slot removal counters alongside membership and order. The audio thread uses them to discard removed delay and reverb tails at the silent point of the routing crossfade, even when an immediate Undo skips the intermediate snapshot. Delay-line reset invalidates old samples in constant time.

Individual effect presets use a separate text format shared by the system clipboard and `.cyfrinfx` files. Version 1 starts with `CyfrinEffect 1`, followed by the stable effect ID and one `parameter_id=value` line per setting. The loader validates the complete parameter set before sending automation notifications to the target effect. Presets include delay sync and subdivision and amp capture trims. Bypass, routing, tempo and external asset paths stay in the full rig state.

Host entry points live under `apps/standalone` and `apps/plugin`. The portable engine, DSP infrastructure, graph, parameters, serialization and real-time handoff live under `src/core`. Each pedal has its own source and header under `src/features/effects`, grouped into `dynamics`, `drive`, `filters`, `delay` and `reverb`. Shared DSP such as oversampling and delay lines lives under `src/core/dsp`. Amplifiers, cabinets, neural modeling and effect presets have separate folders under `src/features`. Studio screens, hardware, controls, reusable components and the theme live under `src/ui`. Portable DSP tests live in `tests/dsp`.

See [implementation plan](docs/IMPLEMENTATION_PLAN.md) for phase gates and [implementation status](IMPLEMENTATION_STATUS.md) for evidence.
