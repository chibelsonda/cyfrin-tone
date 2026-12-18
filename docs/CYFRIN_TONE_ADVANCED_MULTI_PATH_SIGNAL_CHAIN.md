# CYFRIN TONE — ADVANCED MULTI-PATH SIGNAL CHAIN
# PARALLEL ROUTING, MULTIPLE SPLITS AND FX LOOPS

Act as a principal C++20 software architect, senior JUCE
developer, real-time DSP engineer, professional guitar tone
engineer and audio software UI/UX designer.

Extend the existing Cyfrin Tone signal-chain architecture
to support professional multi-path signal routing, multiple
signal splits, independent parallel guitar rigs, FX loops,
multiple merge points and advanced signal mixing.

Use the attached AmpliTube 5 screenshot as a functional
reference for understanding parallel signal paths and
amplifier routing.

Maintain the original Cyfrin Tone visual identity, hardware
assets, application layout and interaction conventions.

The objective is to allow guitarists to construct complex
professional guitar rigs using multiple signal paths from
a single guitar input.

Implement actual audio routing and processing throughout
the existing C++20/JUCE audio engine.

Do not implement visual-only signal branches.

## 1. Inspect the existing codebase

Before implementation:

- Read AGENTS.md.
- Read IMPLEMENTATION_GUIDE.md.
- Read DSP_DESIGN.md.
- Read ARCHITECTURE.md.
- Read the multitrack recording V2 specification where present.
- Inspect the existing audio processing graph.
- Inspect the current Split functionality.
- Inspect the existing signal-chain editor.
- Inspect effect registration and initialization.
- Inspect amplifier and cabinet processing.
- Inspect parameter synchronization.
- Inspect preset serialization.
- Inspect undo and redo functionality.
- Inspect recording and reamping integration.
- Inspect existing plugin and standalone architectures.

Identify existing routing limitations.

Determine whether the current implementation uses a linear
processor chain, an audio processing graph or a combination
of both.

Reuse existing components wherever appropriate.

Do not create a second incompatible audio engine.

Preserve all existing working functionality.

## 2. Primary objectives

Implement a flexible signal routing system supporting:

- Traditional serial signal chains.
- Multiple parallel signal paths.
- Multiple split points.
- Multiple merge points.
- Independent amplifier processing.
- Independent cabinet processing.
- Independent effects processing.
- Per-amplifier effects loops.
- Shared effects before splitting.
- Shared effects after merging.
- Nested parallel branches.
- Individual path mixing.
- Wet-Dry-Wet routing.
- Stereo processing.
- Drag-and-drop routing.
- Recording and reamping integration.

Initially support up to four simultaneously active signal
paths across the graph.

Keep the architecture extensible without hardcoding the
entire processing engine around four paths.

Define and enforce practical resource limits.

The number of supported routing nodes and concurrent
processors must be validated through performance testing.

## 3. Signal processing graph architecture

Implement or extend the existing directed audio processing
graph architecture.

Use a Directed Acyclic Graph (DAG) for external audio routing.

Support logical processing nodes such as:

- InputNode
- OutputNode
- EffectNode
- AmplifierNode
- CabinetNode
- NeuralAmpNode
- SplitterNode
- MergerNode
- FXLoopSendNode
- FXLoopReturnNode
- GainNode
- PanNode
- MixerNode
- MeterNode
- RecordingTapNode

Adapt these responsibilities to the existing architecture.

Do not create unnecessary classes or abstractions.

Each processing node must have:

- Stable unique identifier.
- Processor type.
- Input ports.
- Output ports.
- Channel configuration.
- Parameter state.
- Processing latency information.
- Bypass state.
- Resource ownership.
- Serialization support.

Represent signal connections explicitly.

Each connection should identify:

- Source node.
- Source port.
- Destination node.
- Destination port.
- Channel mapping.
- Connection state.

Use deterministic processing order.

Validate graph topology before activating changes.

Prevent:

- Unsupported feedback cycles.
- Invalid connections.
- Duplicate unintended connections.
- Invalid channel configurations.
- Unsupported processor placement.
- Resource-limit violations.
- Dangling connections after node removal.

Internal DSP feedback inside delay, reverb and other effects
must remain supported where already implemented safely.

Do not introduce unrestricted external feedback routing.

## 4. Multiple signal splits

Extend the existing Split button to support multiple splits.

Allow users to insert a split at any compatible position
within the signal chain.

Examples:

Input → Split

Input → Noise Gate → Split

Input → Compressor → Overdrive → Split

Input → Amplifier → Split

Input → Amplifier → Cabinet → Split

Input → Existing Parallel Paths → Merge → Split

Support:

- Two-way splitting.
- Three-way splitting.
- Four-way splitting.
- Adding another branch to an existing split.
- Removing individual branches.
- Reordering branches.
- Duplicating branches.
- Renaming branches.
- Collapsing and expanding branches.

A standard splitter must distribute the incoming audio
to each downstream branch while preserving its signal
level and channel configuration.

Each branch must process its own independent audio state.

Do not unintentionally divide input gain simply because
a signal has been split.

Control summing gain at the merge stage.

## 5. Multiple merge points

Allow independent signal paths to be combined at compatible
locations throughout the processing graph.

Support:

- Two-path merging.
- Three-path merging.
- Four-path merging.
- Independent branch gain.
- Independent branch panning.
- Independent branch mute.
- Independent branch solo.
- Independent branch polarity inversion.
- Stereo mixing.
- Merge output trim.
- Latency compensation.

Merged audio must be available for additional effects,
amplifiers, cabinets or subsequent signal splits.

Example:

Input
→ Split
    Path A → Overdrive
    Path B → Distortion
→ Merge
→ Amplifier
→ Cabinet
→ Delay
→ Reverb
→ Output

Do not force every split to merge only at the final output.

## 6. Independent parallel guitar rigs

Allow each signal path to contain its own complete guitar rig.

Example:

Path A:
Noise Gate → Overdrive → British Amplifier
→ Cabinet → EQ

Path B:
Compressor → American Clean Amplifier
→ Cabinet → Chorus → Delay

Path C:
Boost → High-Gain Amplifier
→ Cabinet → Reverb

Path D:
Clean DI → Compressor → EQ

Every path must maintain independent:

- DSP processor instances.
- Effect parameters.
- Amplifier settings.
- Cabinet settings.
- Microphone settings.
- Neural model states.
- Impulse response processing.
- Delay buffers.
- Reverb states.
- Compressor envelopes.
- Noise gate states.
- Gain and pan settings.

Duplicating a rig must create independent mutable processing
state while allowing safe sharing of immutable resources.

Changing parameters on one branch must not unexpectedly
modify another branch.

## 7. Amplifier effects loops

Implement per-amplifier effects loop support where the
amplifier architecture permits.

Support:

- FX Send.
- FX Return.
- Serial FX Loop.
- Parallel FX Loop.
- Send level.
- Return level.
- Wet/dry blend for parallel loops.
- Loop bypass.

A genuine amplifier effects loop should use the appropriate
processing location between preamp and power amplifier
stages.

Example:

Guitar
→ Noise Gate
→ Overdrive
→ Amplifier Preamp
→ FX Send
→ Chorus
→ Delay
→ Reverb
→ FX Return
→ Power Amplifier
→ Cabinet
→ Output

Allow each amplifier in a parallel setup to have its own
independent effects loop.

Important:

Do not claim authentic internal amplifier FX loop placement
when the amplifier implementation does not expose separate
preamp and power amplifier stages.

For monolithic amplifier models and NAM captures, provide
appropriately labeled pre-amplifier or post-amplifier routing
where supported.

Do not expose unsupported internal insertion points.

Represent FX loop connections visually through dedicated
routing cables or paths.

## 8. Wet-Dry-Wet routing

Implement a dedicated Wet-Dry-Wet routing configuration.

Example:

Guitar
→ Compressor
→ Overdrive
→ Amplifier
→ Cabinet
→ Three-way Split

Path A:
Wet-only Delay → Reverb → Left

Path B:
Direct processed guitar → Center

Path C:
Wet-only Modulation → Delay → Right

→ Stereo Mixer
→ Output

Requirements:

- Preserve the central direct guitar tone.
- Support independent left and right wet processing.
- Support adjustable wet return levels.
- Support independent path panning.
- Prevent unnecessary duplication of the direct signal.
- Support wet-only effect operation where available.
- Maintain mono compatibility.
- Preserve natural effect tails.

Clearly distinguish the direct processed guitar path from
an unprocessed DI signal.

Provide a stereo mixdown for standard two-channel audio
interfaces.

Allow discrete physical outputs where supported by the
audio interface and audio engine.

## 9. Advanced split modes

Implement the following routing modes in stages.

### A. Parallel Split

Duplicates the complete input signal into multiple paths.

### B. Stereo Channel Split

Routes the left and right input channels independently.

Support mono-compatible behavior where appropriate.

### C. Frequency Split

Separates low and high frequency content using appropriate
complementary crossover filters.

Support configurable crossover frequency.

Investigate a suitable Linkwitz-Riley crossover design.

Verify frequency response and phase behavior when paths
are recombined.

### D. A/B Routing

Allows switching between two separate rigs.

Support smooth, click-free transitions.

### E. A/B Blend

Allows continuous blending between two signal paths.

Support suitable linear and equal-power crossfade behavior.

Permit MIDI expression pedal control.

Prioritize standard parallel routing and reliable merging
before advanced splitting modes.

## 10. Individual path mixer

Implement a compact mixer for every parallel path.

Each path should provide:

- Path name.
- Path identifier.
- Input level meter.
- Output level meter.
- Volume.
- Pan or stereo balance.
- Mute.
- Solo.
- Polarity inversion.
- Bypass.
- Optional stereo width.
- Output routing.
- Clipping indicator.

Suggested volume range:

- Negative infinity to +12 dB.

Suggested pan range:

- 100% left to 100% right.

Provide a master merge output level.

Implement suitable gain smoothing to avoid clicks.

Distinguish clearly between:

- Path mute, which removes the path's contribution.
- Path bypass, which passes an appropriately aligned
  unprocessed branch signal.
- Individual effect bypass.
- Solo, which isolates selected branches.

Provide an optional path mixing panel that does not
overcrowd the signal-chain editor.

## 11. Gain staging and summing

Multiple parallel paths can substantially increase output
levels when recombined.

Implement controlled gain staging.

Support:

- Independent branch trims.
- Merge output trim.
- Optional automatic gain compensation.
- Individual peak monitoring.
- Master clipping indication.
- Floating-point internal headroom.

For newly created identical parallel branches, initialize
safe merge gains to avoid an immediate loudness increase.

For example, when summing identical in-phase copies:

Two branches:
Approximately -6.02 dB per branch.

Three branches:
Approximately -9.54 dB per branch.

Four branches:
Approximately -12.04 dB per branch.

These values apply to coherent identical signals.

Do not assume that different amplifier and effect chains
will sum identically.

Preserve user-adjusted gains.

Do not introduce automatic compression or limiting that
changes the intended guitar tone.

## 12. Latency and phase alignment

This is a critical requirement.

Different signal paths may introduce different processing
latencies.

Account for:

- Oversampling filters.
- Neural amplifier processing.
- Convolution processing.
- Lookahead effects.
- Spectral processing.
- Resampling.
- Other reported algorithmic delays.

Calculate cumulative processing latency for each path.

At each merge point, align shorter paths with the longest
relevant processing path using preallocated delay buffers.

Support nested splits and merges.

Calculate and report the complete graph latency accurately.

Do not compensate away intentional musical delay times,
reverb pre-delay or modulation effects.

Distinguish between:

- Algorithmic latency.
- Intentional musical delay.
- Frequency-dependent phase response.
- Polarity inversion.

Provide manual sample offset adjustment where appropriate.

Use impulse tests to verify path alignment.

Do not claim that automatic latency compensation eliminates
all phase differences between distinct amplifier and
cabinet models.

Handle latency changes safely during playback and recording.

## 13. Visual signal-chain editor

Extend the existing native JUCE signal-chain editor.

Use the attached screenshot as a functional reference for
multiple parallel branches.

Maintain Cyfrin Tone's existing dark charcoal theme,
warm brass accents and original hardware identity.

Create a professional routing interface supporting:

- Multiple horizontal processing lanes.
- Clearly visible split nodes.
- Clearly visible merge nodes.
- Independent horizontal paths.
- Curved or rounded signal cables.
- Color-coded routing paths.
- Consistent signal flow direction.
- Accurate input and output anchors.
- Independent FX loop connections.
- Drag-and-drop insertion.
- Visual connection previews.
- Selected-path highlighting.
- Bypassed hardware indication.
- Muted-path indication.

Use restrained colors such as:

- Amber.
- Gold.
- Muted teal.
- Warm copper.

Avoid excessive neon colors and unnecessary decorations.

Keep hardware recognizable at smaller sizes.

Maintain matching hardware assets between:

- Main equipment editor.
- Equipment browser.
- Signal chain.
- Preset previews.

Do not redesign the existing hardware assets during
this task.

Do not use Blender.

## 14. Responsive routing layout

The signal-chain workspace should automatically adapt to
the number of active paths.

Single path:

Display the existing compact horizontal signal chain.

Two paths:

Display two clearly separated processing lanes.

Three paths:

Display three aligned processing lanes.

Four paths:

Display four lanes with appropriate scrolling and scaling.

Implement:

- Adjustable signal-chain panel height.
- Expand and collapse.
- Full routing workspace mode.
- Horizontal scrolling.
- Vertical scrolling.
- Zoom in and out.
- Fit entire rig.
- Fit selected path.
- Automatic node alignment.
- Intelligent spacing.
- Cable overlap reduction.

Prevent the main hardware editor from becoming unusably
small when several branches are present.

Provide a dedicated expanded routing view for complex rigs.

Keep the normal application workspace simple for users
who only need a traditional signal chain.

## 15. Drag-and-drop interactions

Support:

- Dragging equipment from the browser into any compatible path.
- Moving effects within a path.
- Moving effects between paths.
- Duplicating effects between paths.
- Inserting equipment before or after a split.
- Inserting equipment before or after a merge.
- Adding effects inside supported FX loops.
- Replacing an amplifier.
- Replacing a cabinet.
- Duplicating entire parallel rigs.
- Removing a branch.
- Reordering branches.

Display valid drop targets.

Reject invalid operations before changing the active graph.

Provide visual feedback for failed connections.

Support undo and redo for all topology changes.

Preserve existing effect parameter values when moving
equipment between paths.

## 16. Split and merge controls

Extend the existing Split button with a contextual menu.

Suggested actions:

- Add parallel path.
- Split into two paths.
- Split into three paths.
- Split into four paths.
- Create Wet-Dry-Wet rig.
- Create dual amplifier rig.
- Create dual cabinet rig.
- Create stereo split.
- Create frequency split.
- Add merge point.

Provide contextual actions on existing path nodes:

- Add branch.
- Duplicate branch.
- Remove branch.
- Rename branch.
- Move branch.
- Edit path mixer.
- Collapse branch.
- Reset path gain.

Provide clear handling when a branch containing effects
is deleted.

Preserve undo functionality.

## 17. Routing templates

Create editable routing templates.

Include:

### Classic Serial Rig

Input → Pedals → Amp → Cabinet → Effects → Output

### Dual Amplifier Blend

Input → Split
  A → British Amplifier → Cabinet
  B → American Amplifier → Cabinet
→ Merge → Output

### Triple Amplifier Rig

Input → Split
  A → Clean Amplifier → Cabinet
  B → Crunch Amplifier → Cabinet
  C → Lead Amplifier → Cabinet
→ Merge → Output

### Wet-Dry-Wet Lead

Input → Amplifier → Cabinet → Split
  A → Wet Delay → Left
  B → Direct Tone → Center
  C → Wet Reverb → Right
→ Merge → Output

### Dual Cabinet Blend

Input → Amplifier → Split
  A → 4x12 Cabinet
  B → 2x12 Cabinet
→ Merge → Output

### Parallel Distortion

Input → Split
  A → Overdrive
  B → Distortion
→ Merge → Amplifier → Cabinet → Output

### Parallel Compression

Input → Split
  A → Direct Signal
  B → Compressor
→ Merge → Output

### Ambient Lead

Input → Lead Amplifier → Cabinet → Split
  A → Direct Tone
  B → Stereo Delay
  C → Modulated Reverb
→ Merge → Output

### Frequency Split Bass

Input → Crossover
  Low → Clean Bass Processing
  High → Distortion
→ Merge → Output

Use actual registered equipment.

Do not create placeholder processors or unsupported
equipment identifiers.

## 18. Preset and session integration

Extend the existing preset format to preserve complete
routing configurations.

Save:

- Routing topology.
- Processing nodes.
- Connections.
- Split configurations.
- Merge configurations.
- Path identifiers.
- Path names.
- Processor parameters.
- Amplifier configurations.
- Cabinet configurations.
- Microphone settings.
- FX loop configurations.
- Mixer levels.
- Pan settings.
- Polarity settings.
- Mute states.
- Supported automation mappings.
- NAM and IR references.

Implement versioned serialization and migration.

Existing single-chain presets must load correctly without
changing their original audio behavior.

Do not break existing artist presets.

Preserve existing factory and user preset identifiers.

Validate malformed or incompatible graph configurations.

Never replace a working graph with an invalid graph.

## 19. Multitrack recording integration

Integrate with the existing multitrack recording system
where implemented.

Support recording:

- Original guitar DI.
- Complete processed stereo mix.
- Individual parallel path outputs.
- Selected path outputs.
- Pre-merge audio.
- Post-merge audio.

Example:

Track 1 — Dry Guitar DI.
Track 2 — British Amplifier.
Track 3 — Clean Amplifier.
Track 4 — High-Gain Amplifier.
Track 5 — Complete Processed Mix.

All tracks originate from the same guitar performance.

Use a shared sample clock.

Maintain sample-accurate alignment.

Avoid double latency compensation.

Preserve complete graph snapshots for reamping.

Allow offline reamping through the entire multi-path rig.

Avoid processing the same graph independently for every
recording tap.

Reuse existing recorder infrastructure and bounded
recording queues.

If the multitrack recorder is incomplete, implement the
necessary recording tap interfaces without introducing
a duplicate recording engine.

## 20. MIDI and automation

Support MIDI and parameter automation for:

- Path gain.
- Path pan.
- Path mute.
- Path bypass.
- A/B switching.
- A/B blend.
- Wet/dry balance.
- FX send level.
- FX return level.
- Merge output gain.

Preserve existing plugin parameter identifiers.

Do not dynamically rebuild the host-visible parameter tree
during ordinary plugin operation.

Use the existing stable parameter mapping architecture or
a compatible bounded mapping system.

Support smooth transitions between compatible routing
configurations.

Do not perform graph reconstruction inside the audio callback.

## 21. Real-time performance requirements

The multi-path system must remain suitable for live
guitar monitoring.

The audio callback must not perform:

- Dynamic memory allocation.
- Blocking mutex acquisition.
- Filesystem operations.
- Asset loading.
- Graph compilation.
- UI rendering.
- Blocking logging.
- Unbounded processing.

Implement:

- Preallocated audio buffers.
- Buffer reuse where safe.
- Dependency-aware processing order.
- Background graph preparation.
- Real-time-safe graph publication.
- Deferred resource destruction.
- Parameter smoothing.
- Efficient meter communication.
- Denormal protection.
- Numerical stability protection.

Prepare and validate new processing graphs outside the
real-time audio callback.

Activate changes safely at processing boundaries.

Implement appropriate transition handling to avoid clicks,
unexpected silence and stale processor states.

Avoid processing inactive branches unnecessarily while
preserving required effect tails and state behavior.

Do not assume that each parallel signal path requires
a separate operating system thread.

Prioritize deterministic processing.

Introduce multicore processing only when justified by
actual profiling and a real-time-safe scheduling design.

## 22. Performance benchmarking

Benchmark representative configurations:

- One amplifier and one cabinet.
- Two independent amplifier rigs.
- Three independent amplifier rigs.
- Four independent amplifier rigs.
- Multiple neural amplifier models.
- Multiple cabinet convolutions.
- Wet-Dry-Wet configuration.
- Nested signal splits.
- Active FX loops.
- Parallel processing during multitrack recording.

Measure:

- Audio callback execution time.
- Worst-case processing time.
- CPU utilization.
- Memory consumption.
- Buffer underruns.
- Processing latency.
- Graph activation time.
- Recording stability.

Test supported sample rates:

- 44.1 kHz.
- 48 kHz.
- 88.2 kHz.
- 96 kHz.

Test supported buffer sizes:

- 32 samples.
- 64 samples.
- 128 samples.
- 256 samples.
- 512 samples.
- 1024 samples.
- 2048 samples.

Document actual hardware-dependent limitations.

Do not claim that four neural amplifier rigs can run
at low latency without measurement.

## 23. Automated audio and routing tests

Implement comprehensive tests.

### Graph topology

- Valid serial routing.
- Two-way splitting.
- Three-way splitting.
- Four-way splitting.
- Nested splits.
- Multiple merge points.
- Invalid connection rejection.
- Feedback cycle prevention.
- Node removal.
- Branch duplication.
- Independent processor state.
- Undo and redo.
- Preset persistence.

### Audio signal verification

- Identical signal duplication.
- Unity-gain reconstruction.
- Correct summing.
- Independent gain.
- Pan accuracy.
- Mute and solo.
- Polarity inversion.
- Mono compatibility.
- Stereo channel preservation.
- FX loop routing.
- Wet-only effect behavior.
- Branch isolation.

### Latency verification

Create deterministic test graphs with known delays.

Example:

Path A introduces 0 samples of latency.
Path B introduces 64 samples of latency.
Path C introduces 128 samples of latency.

Verify that the compensated paths align at the merge point.

Verify that intentional musical delays remain unaffected.

### Regression verification

- Existing serial presets retain their audio behavior.
- Existing artist presets remain compatible.
- Existing plugins load and restore state.
- Existing recording projects remain valid.
- No invalid memory access occurs.
- No audio callback allocations are introduced.
- No NaN or infinity appears in audio output.

Use actual rendered audio and deterministic test signals.

## 24. Coding and architecture standards

Follow existing AGENTS.md instructions.

Maintain:

- Modern C++20.
- Native JUCE components.
- Feature-based modular architecture.
- Independent DSP engine.
- Presentation and processing separation.
- SOLID.
- DRY.
- KISS.
- YAGNI.
- RAII.
- Composition over inheritance.
- Doxygen documentation.

Document meaningful functions and classes.

Explain:

- Processing order.
- Graph topology.
- Resource ownership.
- Buffer lifetimes.
- Thread boundaries.
- Signal duplication.
- Summing calculations.
- Latency compensation.
- Graph replacement.
- FX loop behavior.

Avoid unnecessary abstractions.

Do not perform unrelated architectural rewrites.

## 25. Implementation phases

Phase 1 — Audio routing foundation

Implement the processing graph, standard parallel splitting,
multiple merge points and graph validation.

Phase 2 — Independent processing rigs

Implement independent amplifiers, cabinets, effects,
processor states and mixer controls.

Phase 3 — Latency and gain compensation

Implement alignment, gain staging, polarity control,
metering and numerical validation.

Phase 4 — Native routing editor

Implement multiple visual lanes, split and merge controls,
drag-and-drop, zooming and expanded routing view.

Phase 5 — Advanced routing

Implement supported amplifier FX loops, Wet-Dry-Wet,
A/B routing, blending and frequency splitting.

Phase 6 — Persistence and integration

Implement preset migration, session restoration, recording
taps, reamping, MIDI and automation support.

Phase 7 — Testing and optimization

Compile application targets, execute tests, inspect actual
screenshots, benchmark performance and verify audio output.

After every milestone:

1. Compile the relevant application targets.
2. Execute automated tests.
3. Perform available runtime validation.
4. Fix confirmed issues.
5. Update implementation status.
6. Preserve existing working functionality.

Continue through all implementation phases.

## 26. Documentation updates

Update relevant existing documentation:

- IMPLEMENTATION_GUIDE.md
- ARCHITECTURE.md
- DSP_DESIGN.md
- UI_DESIGN_SYSTEM.md
- IMPLEMENTATION_STATUS.md
- TESTING.md
- PERFORMANCE.md
- CHANGELOG.md

Add SIGNAL_ROUTING.md where appropriate.

Include Mermaid diagrams illustrating:

- Serial routing.
- Parallel routing.
- Triple amplifier routing.
- Multiple split and merge points.
- Wet-Dry-Wet.
- Amplifier FX loops.
- Recording taps.
- Latency compensation.

Document the actual implementation and known limitations.

## 27. Definition of done

The implementation is complete when:

- Multiple signal paths genuinely process audio.
- Two, three and four-way splits are supported.
- Multiple split and merge points function correctly.
- Each amplifier and effect maintains independent state.
- Supported FX loops function correctly.
- Individual path mixing works.
- Latency compensation is verified.
- Drag-and-drop routing works.
- Presets save and restore complete routing configurations.
- Existing presets remain compatible.
- Audio processing remains real-time safe.
- Automated regression tests pass.
- Native application targets compile.
- Actual application screenshots are inspected.
- Remaining performance and hardware limitations are documented.

Do not implement simulated routing.

Do not create nonfunctional visual cables.

Do not create placeholder processing nodes.

Do not claim successful audio verification without testing.

Begin by inspecting the existing signal-chain implementation,
then proceed with actual development.

Do not stop after producing a plan.

Preserve all existing Cyfrin Tone functionality.

Begin implementation now.