# CYFRIN TONE — PROFESSIONAL NOISE GATE AND NOISE SUPPRESSION SYSTEM

Act as a senior C++20 developer, JUCE developer, digital signal processing engineer, professional guitar audio engineer, and hardware UI designer.

Extend the existing Cyfrin Tone application with a complete, professional noise gate and noise suppression system.

Base the implementation on the original `IMPLEMENTATION_GUIDE.md`, particularly its requirements for dynamics effects, modular audio processing, real-time safety, audio quality, photorealistic hardware, interactive controls, signal routing, parameter automation, and automated testing.

This is a native C++ and JUCE implementation, not an HTML template or browser-based demonstration.

## 1. Primary priorities

Maintain the original project priorities:

1. Exceptional audio and effects quality.
2. Real-time audio stability and low latency.
3. Excellent user experience.
4. Realistic and professional hardware graphics.
5. Clean and maintainable software architecture.

The noise gate system must be suitable for clean guitar, blues, melodic instrumental leads, classic rock, high-gain solos, modern metal, and professional studio recording.

Place particular emphasis on preserving natural sustain, bends, vibrato, harmonics, and quiet expressive notes.

Do not sacrifice musicality merely to achieve complete silence between notes.

## 2. Inspect the existing implementation

Before implementing changes:

- Read `IMPLEMENTATION_GUIDE.md`.
- Read AGENTS.md and relevant architecture documentation.
- Inspect the existing noise gate, noise suppressor, compressor, and expander implementations.
- Inspect the effect registry, processing graph, parameter system, preset system, automation architecture, and hardware rendering system.
- Identify existing DSP weaknesses and missing features.
- Reuse existing components wherever appropriate.

Preserve existing effect identifiers, parameter identifiers, presets, automation mappings, and saved user configurations.

Do not assume any particular source file structure. Follow the actual existing architecture.

Do not restart the project or introduce a separate audio engine.

## 3. Complete noise control library

Implement the following distinct processors.

### A. Standard Noise Gate

A simple, general-purpose guitar noise gate inspired by conventional noise gate stompboxes.

Suggested original hardware name: **Silent Core**

Primary controls:

- Threshold
- Attack
- Hold
- Release

Advanced controls:

- Range
- Hysteresis

DSP requirements:

- Stable envelope detection.
- Smooth gain transitions.
- Separate opening and closing thresholds.
- Configurable attenuation.
- Click-free bypass.
- Minimal processing latency.
- Natural note decay.

This should be the easiest noise gate for beginners to use.

### B. Hard Noise Gate

A fast, aggressive noise gate designed for modern metal, high-gain rhythm guitar, and precise palm-muted riffs.

Suggested original hardware name: **Iron Gate**

Primary controls:

- Threshold
- Attack
- Hold
- Release

Advanced controls:

- Range
- Hysteresis
- Detector sensitivity
- Detector filtering

DSP requirements:

- Fast peak-based detection.
- Strong attenuation when closed.
- Responsive opening and closing behavior.
- Accurate detection of fast guitar transients.
- Stable operation during repeated palm-muted notes.
- Prevention of gate chatter.
- Smooth sample-level gain transitions.

Avoid instantaneous waveform discontinuities that produce audible clicks.

### C. Soft Noise Gate

A gentle noise gate optimized for melodic instrumental guitar, blues, expressive solos, clean guitar, and long sustained notes.

Suggested original hardware name: **Velvet Gate**

Primary controls:

- Threshold
- Softness
- Release
- Range

Advanced controls:

- Attack
- Hold
- Knee
- Hysteresis

DSP requirements:

- Soft-knee gain reduction.
- Gradual attenuation below the threshold.
- Smooth envelope tracking.
- Gentle closing behavior.
- Configurable minimum attenuation.
- Preservation of quiet note decays.
- Minimal interference with picking dynamics.

Use an appropriate continuous gain curve rather than simply increasing the release time of the standard noise gate.

Reuse the downward expander's DSP foundations where appropriate, while providing a distinct guitar-oriented control model.

Do not claim the gate creates additional sustain. Its purpose is to avoid unnecessarily shortening existing sustain.

### D. Intelligent Adaptive Noise Gate

A noise gate that can adapt its threshold according to an estimated background noise floor.

Suggested original hardware name: **Adaptive Silence**

Primary controls:

- Sensitivity
- Noise Margin
- Adaptation Speed
- Release

Advanced controls:

- Manual threshold
- Minimum threshold
- Maximum threshold
- Noise learning
- Adaptation freeze
- Range
- Hysteresis

DSP requirements:

- Real-time noise-floor estimation.
- Bounded adaptive threshold calculation.
- Stable statistical estimation.
- Protection against learning sustained guitar notes as background noise.
- Adaptation freeze or reduced adaptation during detected guitar activity.
- Manual noise-learning mode.
- Manual threshold override.
- Smooth threshold transitions.

Provide a Learn Noise button that measures the input while the guitarist is not playing.

Display the actual estimated noise floor and calculated threshold.

Do not use artificial intelligence terminology unless genuine machine learning is implemented.

Do not allow automatic threshold adaptation to continuously increase until quiet musical notes disappear.

### E. Professional Studio Noise Gate

A detailed studio-grade gate inspired by professional dynamics processors.

Suggested original hardware name: **Precision Gate**

Primary controls:

- Threshold
- Attack
- Hold
- Release
- Range
- Hysteresis

Advanced controls:

- Peak or RMS detection
- Detector averaging time
- Detector high-pass filter
- Detector low-pass filter
- Stereo linking
- Sidechain source
- Optional lookahead
- Gain reduction monitoring

DSP requirements:

- Accurate envelope detection.
- Selectable peak and RMS detector modes.
- Frequency-selective sidechain detection.
- Smooth gain reduction.
- Stable stereo gain envelopes.
- Independent or linked stereo operation.
- Precise timing controls.
- Correct latency reporting when lookahead is enabled.

Lookahead must be optional and disabled by default for low-latency guitar monitoring.

Detector filters must affect the trigger signal rather than unintentionally altering the audible guitar tone.

### F. Keyed Noise Gate

A professional guitar noise gate inspired by noise reduction systems that use the original clean guitar signal to control attenuation after noisy gain stages.

Suggested original hardware name: **Signal Guardian**

Primary controls:

- Threshold
- Attack
- Hold
- Release
- Range

Advanced controls:

- Key source
- Key input trim
- Detector mode
- Detector filtering
- Hysteresis

Support these detector sources where the processing architecture permits:

- The processor's own input.
- Original dry guitar input.
- A selected supported signal-chain source.
- External plugin sidechain input, where supported.

Example routing:

Guitar Input → Overdrive → High-Gain Amplifier → Keyed Noise Gate → Cabinet → Delay → Reverb

The original dry guitar input controls the gate detector while the gate attenuates the amplified signal.

This allows the detector to follow the actual guitar performance instead of relying exclusively on the noisy amplified signal.

Implement this through the existing processing graph using real detector routing.

Ensure that the key signal and processed audio are appropriately time-aligned.

Prevent unsupported routing cycles.

Do not create cosmetic sidechain selectors that are disconnected from the audio engine.

If the host does not support an external sidechain, clearly disable that option.

### G. Continuous Noise Suppressor

A noise reduction processor designed to reduce unwanted background noise without relying exclusively on closing a conventional gate.

Suggested original hardware name: **Quiet Spectrum**

Primary controls:

- Reduction
- Sensitivity
- Smoothing
- Mix

Advanced controls:

- Noise learning
- Frequency-dependent reduction
- Transient preservation
- Noise profile freeze
- Minimum attenuation
- Artifact reduction

Investigate and implement suitable approaches such as:

- Frequency-dependent noise estimation.
- Multiband noise reduction.
- Spectral subtraction.
- Wiener-filter-inspired noise suppression.
- Other validated low-artifact techniques.

Choose the implementation based on measured sound quality, latency, CPU cost, and suitability for guitar.

Requirements:

- Preserve guitar harmonics.
- Preserve natural attack and sustain.
- Avoid excessive musical noise.
- Avoid metallic artifacts.
- Avoid unnatural modulation.
- Avoid removing desirable amplifier distortion characteristics.
- Report actual processing latency.

If a spectral implementation requires additional buffering or algorithmic latency, report that accurately to the host.

Distinguish this processor from a conventional gate. Do not promise complete noise removal during playing.

### H. Downward Expander

Preserve and improve the existing downward expander as a separate dynamics processor.

Controls:

- Threshold
- Ratio
- Knee
- Attack
- Release
- Range

Implement gradual attenuation below the threshold using a documented gain curve.

A ratio of 1:1 must produce no expansion.

Reuse shared detector and gain-smoothing components from the noise gate family where appropriate.

## 4. Shared DSP architecture

Implement reusable components where they provide meaningful benefits.

Suggested components:

- PeakDetector
- RmsDetector
- EnvelopeFollower
- NoiseFloorEstimator
- HysteresisDetector
- SidechainFilter
- GainComputer
- GainSmoother
- GateStateMachine
- NoiseProfile
- LookaheadBuffer

Adapt these names to the existing architecture.

Support gate states such as:

- Closed
- Opening
- Open
- Holding
- Closing

Implement correct state transitions.

Use sample-rate-independent time calculations.

Define and document the exact meaning of attack and release times, including the gain convergence convention used.

Opening and closing must remain stable when the detector fluctuates near the threshold.

Avoid unnecessary code duplication between processors.

However, do not implement all gate types as identical algorithms with different names or default settings.

Each processor must have a distinct and musically meaningful behavior.

Follow SOLID, DRY, KISS, YAGNI, RAII, separation of concerns, composition over inheritance, and feature-based organization.

## 5. Parameter ranges and definitions

Use the following as starting ranges for new parameters:

| Parameter | Suggested range |
|---|---|
| Threshold | -90 to 0 dBFS |
| Attack | 0.1 to 100 ms |
| Hold | 0 to 1000 ms |
| Release | 5 to 3000 ms |
| Range | 0 to 100 dB attenuation |
| Hysteresis | 0 to 20 dB |
| Expansion ratio | 1:1 to 20:1 |
| Knee | 0 to 24 dB |
| Detector high-pass | 20 to 2000 Hz |
| Detector low-pass | 1000 to 20000 Hz |
| Lookahead | 0 to 10 ms |
| Sensitivity | 0 to 100% |
| Noise reduction | 0 to 40 dB |
| Mix | 0 to 100% |

Adjust these ranges when justified by the actual DSP implementation.

Preserve existing parameter ranges where changing them would break compatibility.

Use stable, versioned parameter identifiers.

Validate all parameter values.

Prevent NaN, infinity, unsupported enum values, invalid detector filter combinations, and unstable configurations.

Document the following semantics:

- Threshold represents the opening level.
- Closing threshold equals opening threshold minus hysteresis.
- Attack controls the transition toward open gain.
- Hold delays closing after the signal falls below the closing threshold.
- Release controls the transition toward closed gain.
- Range represents positive attenuation in dB.
- Range of 0 dB produces no attenuation.
- Detector filters affect the trigger signal.
- Stereo linking requests a shared gain envelope.

Support appropriate logarithmic parameter scaling for time and frequency controls.

## 6. Real-time audio safety

All implementations must be suitable for real-time guitar processing.

The audio callback must not perform:

- Dynamic memory allocation.
- Blocking mutex acquisition.
- Filesystem operations.
- Network requests.
- UI rendering.
- Blocking logging.
- Unbounded processing.
- Noise profile file loading.

Use:

- Preallocated buffers.
- Atomic parameter access where appropriate.
- Parameter smoothing.
- Denormal protection.
- Stable numerical algorithms.
- Bounded detector calculations.
- Background resource preparation.
- Real-time-safe telemetry communication.

Support:

- 44.1 kHz
- 48 kHz
- 88.2 kHz
- 96 kHz

Support variable audio block sizes from 32 to 2048 samples.

Conventional gate processors should introduce no unnecessary algorithmic latency.

Lookahead and spectral processing must report their actual latency.

Benchmark CPU utilization before claiming that any implementation is suitable for live performance.

## 7. Preserve melodic lead guitar quality

This is particularly important for Cyfrin Tone.

Test noise gates using:

- Slowly decaying sustained notes.
- Guitar bends.
- Vibrato.
- Natural harmonics.
- Artificial harmonics.
- Soft picking.
- Fast melodic passages.
- Clean arpeggios.
- High-gain lead guitar.

Ensure that:

- Sustained notes do not disappear prematurely.
- Quiet notes remain responsive.
- Bends and vibrato do not cause gate chatter.
- Guitar harmonics remain audible.
- Compression and overdrive interact naturally with the gate.
- Delay and reverb tails remain intact when the gate is placed before those effects.

Avoid excessive default thresholds.

Provide musically useful starting configurations rather than prioritizing maximum noise attenuation.

## 8. Photorealistic hardware interfaces

Follow the original IMPLEMENTATION_GUIDE.md hardware design requirements.

Create distinct original hardware designs inspired by professional guitar noise reduction equipment from BOSS, ISP Technologies, Fortin, MXR, and studio dynamics processors.

Do not copy protected logos, proprietary artwork, or exact commercial hardware designs.

Create:

- Silent Core — compact charcoal stompbox.
- Iron Gate — industrial black and red metal enclosure.
- Velvet Gate — brushed champagne or bronze boutique pedal.
- Adaptive Silence — modern digital pedal with a small display.
- Precision Gate — professional rack-style dynamics processor.
- Signal Guardian — dedicated high-gain gate with detector routing connections.
- Quiet Spectrum — advanced digital noise reduction processor.

Give each device a distinct visual identity.

Use the existing Blender hardware-generation pipeline.

Actually execute Blender and inspect the generated assets when available.

Create separate graphical layers for:

- Hardware enclosure.
- Rotary knobs.
- Footswitches.
- Toggle switches.
- LEDs.
- Digital displays.
- Gain reduction meters.
- Input and output jacks.
- Sidechain or key connections where applicable.

All interactive controls must be rendered directly on the hardware.

Do not place a static hardware image above a detached generic parameter panel.

Preserve the existing AmpliTube-inspired application design.

Ensure equipment browser thumbnails, signal-chain thumbnails, and full-size editors use matching hardware identities.

Update hardware manifests with normalized control coordinates, parameter mappings, asset references, and accessibility labels.

## 9. Native JUCE integration

Use the existing native JUCE rendering and parameter-control architecture.

Implement:

- Interactive rotary knobs.
- Mouse wheel adjustment.
- Mouse dragging.
- Fine adjustment.
- Direct numerical input.
- Double-click reset.
- Keyboard adjustment.
- Footswitch bypass.
- LED status indicators.
- Parameter automation.
- Preset synchronization.
- High-DPI scaling.
- Responsive hardware layouts.

Add appropriate advanced controls without overcrowding the primary hardware face.

Support a compact parameter view for small plugin windows.

Every exposed control must be connected to its actual DSP behavior.

Do not use HTML, CSS, JavaScript, WebView, or browser-based interfaces for this implementation.

## 10. Real-time visual feedback

Provide meaningful audio measurements:

- Input signal level.
- Detector signal level.
- Opening threshold.
- Closing threshold.
- Gate activity.
- Gain reduction.
- Estimated noise floor.
- Current adaptive threshold.
- Key input status.
- Noise reduction amount.

Use actual audio-engine telemetry.

For the studio and adaptive gates, provide a useful threshold and gain-reduction visualization.

Keep graphical processing outside the real-time audio callback.

Do not display fabricated waveforms, fake meters, or randomly animated gain-reduction indicators.

## 11. Signal-chain integration

Register all noise control processors in the Dynamics category.

Add a searchable Gates and Noise Control subgroup.

Support:

- Adding.
- Removing.
- Replacing.
- Duplicating.
- Reordering.
- Bypassing.
- Copying parameters.
- Pasting parameters.
- Saving individual effect presets.
- Undo and redo.
- Serial routing.
- Parallel routing where supported.
- MIDI mapping.
- DAW automation.

Multiple instances of the same noise gate must maintain independent detector, envelope, gain, and noise-profile state.

Do not share mutable DSP state between instances.

Support useful routing configurations such as:

Basic cleanup:

Guitar → Standard Gate → Amplifier → Cabinet

Melodic lead:

Guitar → Soft Gate → Compressor → Overdrive → Lead Amplifier → Cabinet → EQ → Delay → Reverb

Modern metal:

Guitar → Hard Gate → Overdrive → High-Gain Amplifier → Cabinet

Keyed high-gain rig:

Guitar → Overdrive → Amplifier → Keyed Gate → Cabinet → Delay → Reverb

The user must remain free to arrange effects as desired.

Do not automatically modify existing rigs.

## 12. Factory presets

Create editable effect presets and reference rigs for:

- General Cleanup
- Gentle Clean Guitar
- Smooth Melodic Lead
- Long Sustain
- Blues Dynamics
- Classic Rock Cleanup
- High-Gain Solo
- Tight Metal Rhythm
- Progressive Metal
- Studio Precision
- Adaptive Room Noise
- Keyed High-Gain Cleanup
- Continuous Noise Reduction

Suggested starting configurations:

### Smooth Melodic Lead

- Threshold: -65 dBFS
- Attack: 2 ms
- Hold: 100 ms
- Release: 400 ms
- Range: 15 dB
- Soft knee: 12 dB

### Tight Metal Rhythm

- Threshold: -45 dBFS
- Attack: 0.5 ms
- Hold: 15 ms
- Release: 60 ms
- Range: 80 dB
- Hysteresis: 6 dB

### General Cleanup

- Threshold: -60 dBFS
- Attack: 2 ms
- Hold: 50 ms
- Release: 180 ms
- Range: 40 dB

These are initial configurations only.

Adjust presets using actual guitar DI recordings and listening evaluations.

Threshold values must account for input calibration and pickup output levels.

Do not claim the factory presets are professionally optimized without audio testing.

## 13. Automated DSP testing

Implement comprehensive tests for:

- Threshold accuracy.
- Attack timing.
- Hold timing.
- Release timing.
- Hysteresis behavior.
- Gate opening and closing.
- Soft-knee gain curves.
- Expansion ratios.
- Range accuracy.
- Peak detection.
- RMS detection.
- Detector filter behavior.
- Stereo linking.
- Sidechain routing.
- Sidechain time alignment.
- Adaptive threshold estimation.
- Noise learning.
- Noise profile freezing.
- Lookahead latency.
- Bypass latency alignment.
- Independent processor instances.
- Parameter smoothing.
- Preset serialization.
- Automation.
- Invalid parameter handling.
- Sample-rate independence.
- Variable block sizes.
- Real-time memory allocations.
- Numerical stability.

Test against:

- Silence.
- White noise.
- Pink noise.
- Sine waves.
- Impulses.
- Decaying signals.
- Guitar DI recordings.
- High-gain amplified guitar.
- Sustained melodic notes.
- Rapid transient sequences.

Verify that identical test signals produce consistent results across different audio block sizes within documented tolerances.

## 14. Audio quality verification

Generate actual processed audio examples using legally usable guitar DI recordings where available.

Compare:

1. No noise reduction.
2. Standard Noise Gate.
3. Hard Noise Gate.
4. Soft Noise Gate.
5. Adaptive Noise Gate.
6. Studio Noise Gate.
7. Keyed Noise Gate.
8. Continuous Noise Suppressor.
9. Downward Expander.

Measure:

- Noise floor before and after processing.
- Sustained-note preservation.
- Transient preservation.
- Gain reduction.
- Opening and closing accuracy.
- Unwanted clicking.
- Gate chatter.
- Frequency response changes.
- Musical noise artifacts.
- CPU utilization.
- Algorithmic latency.

Perform loudness-matched A/B listening comparisons.

Pay particular attention to smooth instrumental lead guitar tones.

If real guitar recordings or human listening tests are unavailable, explicitly document the limitation.

Do not claim commercial-quality noise reduction based solely on compilation or synthetic test signals.

## 15. Plugin and standalone validation

Verify the processors in the actual native JUCE standalone application and supported plugin targets.

Test REAPER where available.

Ensure:

- Correct parameter automation.
- Preset restoration.
- Multiple plugin instances.
- Mono and stereo processing.
- Sidechain bus negotiation where supported.
- Accurate plugin latency reporting.
- Offline rendering.
- Stable bypass.
- Safe sample-rate changes.
- Safe buffer-size changes.
- Correct editor synchronization.

Do not claim Windows, macOS, Linux, VST3, AU, or LV2 compatibility without corresponding verification.

## 16. Documentation

Update the existing project documentation, including:

- IMPLEMENTATION_GUIDE.md
- IMPLEMENTATION_STATUS.md
- DSP_DESIGN.md
- ARCHITECTURE.md
- UI_DESIGN_SYSTEM.md
- HARDWARE_ASSET_PIPELINE.md
- TESTING.md
- PERFORMANCE.md
- CHANGELOG.md

Document:

- Each noise control algorithm.
- Intended musical use.
- Parameter definitions.
- Processing latency.
- CPU measurements.
- Hardware asset mappings.
- Sidechain routing behavior.
- Preset compatibility.
- Recommended effect placement.
- Known limitations.
- Automated and manual test results.

## 17. Definition of done

The noise gate system is complete only when:

- All intended DSP algorithms are genuinely implemented.
- Every exposed control affects actual processing.
- The processors have distinct musical behavior.
- Native hardware interfaces are integrated.
- Audio processing is real-time safe under documented conditions.
- Preset saving and restoration work.
- Automation works.
- Audio regression tests pass.
- Latency is reported accurately.
- Native application compilation succeeds.
- Actual application screenshots are inspected.
- Remaining listening or platform validation limitations are documented.

Do not implement placeholder effects.

Do not merely create different graphical skins for an identical noise gate algorithm.

Do not stop after producing a plan.

Inspect the current implementation, proceed with actual C++ and JUCE development, compile the application, execute tests, generate hardware assets, render processed guitar audio, and fix confirmed issues.

Preserve all existing working functionality.

The final objective is a professional noise control system that reduces unwanted noise while preserving the guitarist's expression, natural sustain, dynamics, and tone.

Begin implementation now.