# CYFRIN TONE — COMPLETE SOFTWARE IMPLEMENTATION

## 1. Project objective

Act as a principal software architect, senior C++ engineer, digital signal processing engineer, audio engineer, machine learning engineer, professional UI/UX designer, Blender 3D artist, and quality assurance engineer.

Design and implement a complete, production-quality, cross-platform guitar effects processing software named **Cyfrin Tone**.

The application should be comparable in ambition and quality to:

- IK Multimedia AmpliTube
- Neural DSP
- Native Instruments Guitar Rig
- Positive Grid BIAS FX
- IK Multimedia ToneX
- Line 6 Helix Native
- BOSS Tone Studio

Use these products as references for quality, functionality, usability, and visual realism, but develop an original product identity. Do not copy proprietary source code, copyrighted assets, protected logos, or distinctive commercial hardware designs.

This must be a genuinely functional guitar effects application, not a visual prototype, simulated audio interface, static demonstration, or collection of nonfunctional controls.

### Primary priorities

Always prioritize the following in order:

1. Exceptional audio and effects quality.
2. Real-time audio stability and low latency.
3. Excellent user experience and ease of use.
4. Realistic and professional hardware graphics.
5. Maintainable, scalable, and clean software architecture.

Never sacrifice audio quality, stability, or usability merely to improve visual appearance.

The software must support guitarists who use it for home practice, studio recording, songwriting, live performance, and professional sound design.

---

## 2. Development instructions

Before implementation:

- Inspect the current workspace and existing source code.
- Detect the operating system, available compilers, installed SDKs, libraries, Blender installation, Python environment, available audio devices, and graphics capabilities.
- Identify missing dependencies.
- Verify current framework documentation, compatible versions, platform requirements, and licensing conditions.
- Reuse existing code when appropriate.
- Do not overwrite unrelated user files.
- Create a detailed implementation plan and architecture documentation.
- Establish measurable acceptance criteria for each development phase.

Do not stop after producing a plan.

Proceed with actual implementation, dependency configuration, compilation, rendering, testing, troubleshooting, and refinement.

Use terminal commands, Blender CLI, CMake, automated tests, audio analysis scripts, and available development tools.

Install or configure missing dependencies where permitted. Request approval only when required for elevated permissions, external downloads, paid services, or potentially destructive operations.

Do not invent successful test results, generated assets, working features, or platform compatibility.

Maintain the following documentation throughout development:

- README.md
- ARCHITECTURE.md
- DEVELOPMENT.md
- DSP_DESIGN.md
- UI_DESIGN_SYSTEM.md
- HARDWARE_ASSET_PIPELINE.md
- TESTING.md
- PERFORMANCE.md
- THIRD_PARTY_LICENSES.md
- CHANGELOG.md
- IMPLEMENTATION_STATUS.md

IMPLEMENTATION_STATUS.md must clearly distinguish completed, tested, partially implemented, blocked, and planned functionality.

---

## 3. Technology stack

Use the following stack unless there is a documented technical reason to change it.

### Core application

- Modern C++20
- JUCE framework
- JUCE DSP module
- CMake
- Ninja build system
- Native JUCE graphical interface
- Standard C++ threading primitives where appropriate
- SIMD optimization where beneficial

### Audio technologies

- Custom high-quality DSP algorithms
- Neural Amp Modeler Core
- RTNeural where appropriate
- FFT-based partitioned convolution
- Oversampling for nonlinear audio processing
- High-quality sample-rate conversion
- Floating-point audio processing
- Optional double-precision processing where supported and useful

### Hardware asset generation

- Blender
- Blender Python API (bpy)
- Blender Cycles
- Procedural 3D modeling
- Physically based rendering materials
- Transparent PNG assets
- SVG for suitable utility icons
- JSON hardware asset manifests

### Machine learning and offline analysis

- Python
- NumPy
- SciPy
- librosa
- PyTorch
- ONNX Runtime only where justified
- Neural Amp Modeler training tools

### Testing and development

- Catch2 or GoogleTest
- pluginval
- AddressSanitizer
- UndefinedBehaviorSanitizer
- ThreadSanitizer in suitable non-real-time test configurations
- clang-format
- clang-tidy
- GitHub Actions
- Reproducible CMake presets

### Optional future cloud services

- Supabase
- PostgreSQL
- Supabase Auth
- Supabase Storage
- Row-Level Security
- TypeScript
- React or Vue
- Stripe

Do not introduce a cloud dependency into local audio processing.

Avoid Electron, embedded browser runtimes, unnecessary microservices, and heavyweight UI frameworks unless a measurable requirement justifies them.

---

## 4. Cross-platform requirements

Support the following desktop platforms:

### Windows

- Windows 10 and 11 where supported by the selected dependencies
- x64 architecture
- Standalone application
- VST3 plugin
- ASIO support where licensing and SDK requirements permit
- WASAPI support
- Native installer

### macOS

- Apple Silicon
- Intel architecture where supported
- Universal binary where practical
- Standalone application
- VST3 plugin
- Audio Unit plugin
- Core Audio
- Code-signing and notarization configuration
- Native application bundle and installer

### Linux

- Ubuntu as the primary development and testing distribution
- x64 architecture
- Standalone application
- VST3 plugin
- LV2 where supported
- ALSA
- JACK
- PipeWire compatibility through appropriate audio backends
- AppImage or suitable native distribution package

Prepare the architecture for future iOS, iPadOS, Android, and CLAP support.

Do not prioritize mobile or additional plugin formats until the desktop audio engine is stable.

Use one shared audio processing engine across the standalone application and plugin formats. Do not duplicate DSP implementations.

---

## 5. Software architecture

The layout below describes the implementation requirements. For the current source layout, entry points, and thread boundaries, see [Architecture](../ARCHITECTURE.md). For adding a rack effect and preserving preset compatibility, see [Development](../DEVELOPMENT.md#add-a-new-rack-effect).

Follow:

- SOLID
- DRY
- KISS
- YAGNI
- Separation of concerns
- Dependency inversion
- Composition over inheritance
- RAII
- Explicit ownership and resource lifetime management
- Feature-based organization
- Testable modular design

Use a modular monolith architecture.

Avoid unnecessary abstractions, excessive inheritance, speculative design patterns, and overengineering.

Recommended project structure:

```text
cyfrin-tone-studio/
├── CMakeLists.txt
├── CMakePresets.json
├── apps/
│   ├── standalone/
│   └── plugin/
├── src/
│   ├── core/
│   │   ├── audio/
│   │   ├── dsp/
│   │   ├── graph/
│   │   ├── parameters/
│   │   ├── midi/
│   │   ├── realtime/
│   │   └── serialization/
│   ├── features/
│   │   ├── effects/
│   │   │   ├── dynamics/
│   │   │   ├── drive/
│   │   │   ├── modulation/
│   │   │   ├── delay/
│   │   │   ├── reverb/
│   │   │   ├── filters/
│   │   │   ├── pitch/
│   │   │   └── utility/
│   │   ├── amplifiers/
│   │   ├── cabinets/
│   │   ├── neural-modeling/
│   │   ├── presets/
│   │   ├── tuner/
│   │   ├── looper/
│   │   ├── recorder/
│   │   ├── practice/
│   │   ├── tone-matching/
│   │   └── live-performance/
│   ├── infrastructure/
│   │   ├── devices/
│   │   ├── filesystem/
│   │   ├── storage/
│   │   └── platform/
│   └── ui/
│       ├── components/
│       ├── controls/
│       ├── hardware/
│       ├── screens/
│       ├── layouts/
│       ├── theme/
│       └── accessibility/
├── assets/
│   ├── hardware/
│   ├── impulse-responses/
│   ├── neural-models/
│   ├── presets/
│   ├── icons/
│   └── fonts/
├── design/
│   └── blender/
├── tools/
│   ├── blender/
│   ├── audio-analysis/
│   ├── model-training/
│   └── benchmarking/
├── tests/
│   ├── unit/
│   ├── integration/
│   ├── dsp/
│   ├── regression/
│   ├── compatibility/
│   └── performance/
├── third-party/
├── packaging/
├── docs/
└── .github/workflows/
```

Treat this as a starting structure, not a requirement to create unnecessary empty directories or abstractions.

---

## 6. Real-time audio engine

Implement a professional, modular, low-latency audio processing engine.

### Core requirements

- Real-time mono guitar input.
- Mono and stereo processing.
- Stereo output.
- Configurable signal routing.
- Sample-rate-independent DSP.
- Variable audio block sizes.
- Input and output gain controls.
- Peak and RMS metering.
- Clipping indicators.
- Master bypass.
- Global dry/wet controls where appropriate.
- Configurable output protection.
- Offline rendering.
- Host transport and tempo synchronization.
- Plugin latency reporting.
- Internal latency compensation.
- Audio tail reporting.
- Smooth parameter changes.
- Stable preset switching.
- Effect spillover where supported.

Support sample rates of 44.1, 48, 88.2, and 96 kHz initially. Add 176.4 and 192 kHz only after validation.

Support typical buffer sizes from 32 to 2048 samples, subject to hardware and host capabilities.

### Real-time safety

The audio processing callback must not perform:

- Dynamic memory allocation.
- Memory deallocation with unpredictable execution time.
- Blocking mutex acquisition.
- Filesystem operations.
- Database operations.
- Network requests.
- UI rendering.
- Unbounded processing.
- Blocking logging.
- Model loading.
- Impulse response decoding.

Implement:

- Preallocated buffers.
- Atomic parameter access.
- Parameter smoothing.
- Real-time-safe event communication.
- Background asset preparation.
- Safe processing graph replacement.
- Deferred resource destruction outside the audio thread.
- Denormal protection.
- NaN and infinity protection.
- Stable feedback handling.
- Appropriate crossfading during graph changes.

Do not use reference-counting or synchronization mechanisms in the audio callback unless their real-time behavior is explicitly understood and validated.

Target measured round-trip latency below 10 milliseconds on suitable hardware and driver configurations.

For a 64-sample buffer at 48 kHz, ensure that the audio processing workload completes comfortably within the approximately 1.33 millisecond callback deadline on defined reference hardware.

Measure callback timing, CPU usage, underruns, memory usage, and plugin latency rather than relying on assumptions.

---

## 7. Modular audio effects system

Implement each effect as an independently testable audio processing module.

Every effect must provide:

- Stable effect identifier.
- Display name.
- Category.
- Parameter definitions.
- Parameter ranges and units.
- Default values.
- Prepare operation.
- Process operation.
- Reset operation.
- Bypass behavior.
- Latency reporting.
- Tail reporting where relevant.
- Preset serialization.
- State restoration.
- Automation support.
- Associated hardware UI definition.

Create a lightweight effect registry and factory.

Use stable, versioned parameter identifiers.

Design a bounded, DAW-compatible parameter system for dynamically configurable effect chains. Host automation mappings must remain predictable when effects are reordered, replaced, or removed.

Do not dynamically change host-visible parameters in unsupported ways.

---

## 8. Complete effects library

Implement the following effects progressively, with quality gates for each category.

### Dynamics

1. Studio compressor
2. Optical compressor
3. FET-style compressor
4. Guitar sustainer
5. Noise gate
6. Noise suppressor
7. Expander
8. Limiter
9. Clean boost
10. Volume pedal

Include appropriate controls such as threshold, ratio, attack, release, knee, makeup gain, sustain, detector mode, and parallel mix.

Use proper envelope detection, gain computation, smoothing, and gain-reduction metering.

Avoid aggressive gating that unnaturally cuts sustained notes.

The [Professional Noise Gate and Noise Suppression System specification](NOISE_CONTROL_IMPLEMENTATION_GUIDE.md) expands these requirements for standard, hard, soft, adaptive, studio, keyed and continuous noise control.

### Drive and distortion

1. Classic tube-style overdrive
2. Transparent overdrive
3. Blues overdrive
4. Mid-boost overdrive
5. British distortion
6. Classic hard clipping distortion
7. Modern high-gain distortion
8. Metal distortion
9. Silicon fuzz
10. Germanium-style fuzz
11. Octave fuzz
12. Tube saturation
13. Tape saturation
14. Clean-to-crunch drive

Use appropriate nonlinear modeling techniques, including asymmetric clipping, soft clipping, hard clipping, frequency-dependent saturation, nonlinear filters, and oversampling.

Implement circuit-inspired or circuit-modeled behavior where appropriate.

Do not create different distortion models by merely changing the gain of the same clipping function.

Each model must have a distinct, measurable, and musically useful response.

### Modulation

1. Analog-style chorus
2. Stereo chorus
3. Dimension chorus
4. Flanger
5. Through-zero flanger
6. Four-stage phaser
7. Multi-stage phaser
8. Tremolo
9. Harmonic tremolo
10. Vibrato
11. Rotary speaker
12. Uni-Vibe-inspired modulation
13. Auto-pan

Implement smooth LFOs, high-quality fractional delay interpolation, stable feedback, phase control, stereo modulation, and appropriate filtering.

### Delay

1. Digital delay
2. Analog bucket-brigade-style delay
3. Tape echo
4. Stereo delay
5. Ping-pong delay
6. Reverse delay
7. Multi-tap delay
8. Ducking delay
9. Modulated delay
10. Shimmer delay

Support:

- Millisecond timing.
- BPM synchronization.
- Tap tempo.
- Quarter, eighth, dotted, and triplet subdivisions.
- Independent stereo channels.
- Feedback filtering.
- Modulation.
- Spillover.
- Smooth delay-time transitions.
- Feedback stability.
- Optional self-oscillation with controlled output.

### Reverb

1. Room
2. Hall
3. Plate
4. Spring
5. Chamber
6. Cathedral
7. Ambient
8. Shimmer
9. Reverse
10. Convolution reverb

Prioritize natural decay, diffusion, stereo imaging, density, and musicality.

Implement high-quality feedback delay networks or other suitable reverb algorithms.

Avoid metallic, artificial, repetitive, or excessively resonant reverb tails unless intentionally required by the effect.

Include pre-delay, decay, damping, diffusion, size, modulation, low cut, high cut, stereo width, and wet/dry mix.

### Filters and equalizers

1. Three-band amplifier EQ
2. Five-band graphic EQ
3. Ten-band graphic EQ
4. Parametric EQ
5. High-pass filter
6. Low-pass filter
7. Wah pedal
8. Auto-wah
9. Envelope filter
10. Resonant filter
11. Acoustic simulator

Implement stable filter design, frequency response visualization, and smooth coefficient transitions.

### Pitch and special effects

1. Octaver
2. Pitch shifter
3. Detune
4. Intelligent harmonizer
5. Whammy-style pitch effect
6. Polyphonic pitch effect where quality permits
7. Freeze effect
8. Swell effect
9. Feedback simulator
10. Synth-style guitar effect

Prioritize low latency and tracking accuracy.

Clearly distinguish monophonic effects from polyphonic effects.

Do not claim polyphonic support if the implementation is only reliable with single notes.

### Utility modules

- Chromatic tuner
- Spectrum analyzer
- Oscilloscope
- Stereo width processor
- Phase inverter
- Signal splitter
- Mixer
- ABY routing
- Clean blend
- Input gain
- Output gain
- Balance
- Polarity control

Every effect must process actual audio and have functional controls.

Do not ship placeholder effects or visually different modules that secretly use identical DSP without a legitimate design reason.

---

## 9. High-quality amplifier simulation

Create original amplifier models inspired by common amplifier categories.

### Amplifier library

- American vintage clean
- American black-panel clean
- American tweed
- American modern high gain
- British class A
- British vintage crunch
- British classic rock
- British hot-rodded lead
- Boutique blues
- Boutique melodic lead
- Modern progressive metal
- Jazz clean
- Acoustic preamplifier
- Bass amplifier

Use original model names and visual designs.

### Amplifier modeling quality

Use a combination of:

- Neural amplifier modeling.
- Nonlinear circuit-inspired DSP.
- Wave digital filters where appropriate.
- Frequency-dependent gain stages.
- Preamp saturation.
- Power amp saturation.
- Tone-stack modeling.
- Sag and supply behavior.
- Presence and resonance filtering.
- Bias-dependent distortion.
- Dynamic compression.
- Oversampling and anti-aliasing.

Amplifiers must respond naturally to:

- Guitar volume changes.
- Pickup selection.
- Picking strength.
- Finger dynamics.
- Palm muting.
- Harmonics.
- Chords.
- Bends.
- Vibrato.
- Sustained notes.

Support realistic controls where the underlying model permits:

- Gain
- Bass
- Middle
- Treble
- Presence
- Resonance
- Master volume
- Channel selection
- Bright switch
- Deep switch
- Sag
- Bias
- Output level

Do not expose cosmetic controls that have no corresponding audio behavior.

Do not claim an amplifier is an exact physical reproduction unless verified using appropriate measurements and legally obtained reference hardware or data.

---

## 10. Neural Amp Modeler integration

Integrate Neural Amp Modeler Core as a native audio processing module.

Support:

- Importing compatible .nam files.
- Amplifier captures.
- Pedal captures.
- Preamp captures.
- Power amplifier captures where appropriate.
- Combined amplifier and cabinet captures.
- Local model library.
- Model metadata.
- Favorites.
- Model categorization.
- Input and output calibration.
- Model sample-rate handling.
- Model compatibility validation.

Load and prepare models outside the audio thread.

Ensure model changes are safe during audio playback.

Handle invalid, oversized, incompatible, and malformed model files gracefully.

Provide controls for input trim, output trim, and additional pre/post EQ where appropriate.

Do not misrepresent external EQ or gain adjustments as captured physical amplifier controls.

A static neural capture represents specific captured behavior. Fully adjustable neural amplifiers require suitable parameter-conditioned models, multiple captures, or complementary DSP.

Use original or appropriately licensed factory models.

Implement a future amplifier capture and training workflow:

1. Generate or load a suitable training signal.
2. Guide the user through correct hardware routing.
3. Record the amplifier or pedal response.
4. Detect clipping and synchronization problems.
5. Validate captured audio.
6. Train the neural model outside the real-time audio engine.
7. Evaluate model accuracy.
8. Export and import the resulting model.

Provide safe reamping guidance. Warn users never to connect an amplifier speaker-level output directly to an audio interface input and to use the appropriate load box, DI, or reamping hardware.

---

## 11. Cabinet and microphone simulation

Implement high-quality speaker cabinet simulation using impulse response convolution.

### Cabinet types

- 1x8
- 1x10
- 1x12
- 2x10
- 2x12
- 4x10
- 4x12
- 8x10 bass cabinet
- Open-back cabinets
- Closed-back cabinets

### Microphone types

- Dynamic
- Ribbon
- Condenser
- Room microphones

### Features

- Import custom WAV impulse responses.
- Cabinet browser.
- Microphone selection.
- Dual microphone blending.
- Microphone position adjustment.
- Microphone distance.
- On-axis and off-axis selection.
- Phase inversion.
- Delay and phase alignment.
- Low-cut and high-cut filters.
- Room ambience.
- Independent cabinet levels.
- Cabinet bypass.
- Stereo cabinet configurations.

Use efficient partitioned FFT convolution.

The core offers 64- and 128-sample partition modes. All nine modeled cabinets offer draggable lateral placement,
numeric distance and directional aim, and an independent modeled room return at the selected partition latency.
Licensed measured IR coverage and physical validation remain open.

Provide selectable convolution quality and latency modes where meaningful.

Do not introduce excessive IR processing latency.

For virtual microphone positioning, use a properly sampled and licensed IR dataset with suitable interpolation or another validated acoustic model.

Do not implement a fake microphone-position interface that merely applies arbitrary EQ while claiming accurate acoustic simulation.

If only discrete microphone positions are available, represent them honestly in the UI.

Prevent double cabinet processing when a neural model already includes a speaker cabinet, while allowing users to override that behavior deliberately.

---

## 12. Audio quality standards

This is the most important section of the entire project.

The application must deliver:

- Natural amplifier response.
- Smooth, musical distortion.
- Clear note articulation.
- Warm and expressive lead tones.
- Controlled low frequencies.
- Detailed midrange.
- Pleasant high frequencies without unnecessary digital harshness.
- Realistic sustain.
- Responsive playing dynamics.
- Natural modulation.
- Spacious stereo delays.
- Smooth and convincing reverb tails.
- Low noise and minimal unwanted artifacts.
- Stable output levels.

### DSP quality requirements

- Selectable oversampling for nonlinear effects.
- High-quality anti-aliasing filters.
- Appropriate sample-rate conversion.
- Parameter smoothing.
- DC offset protection.
- Stable nonlinear processing.
- Click-free bypass transitions.
- Correct stereo processing.
- Phase-conscious parallel processing.
- Appropriate gain staging.
- Accurate frequency response.
- Consistent behavior across supported sample rates.
- Protection against numerical instability.

Provide Eco, Standard, High, and Ultra quality modes where useful.

Quality modes must make measurable tradeoffs rather than simply being cosmetic labels.

All 16 built-in circuit amplifiers and Ember offer 2× Eco, 4× Standard and 8× High per slot with preallocated anti-alias decimation and six frames of latency at every ratio.
Older amp and Ember presets use Standard. Redcrest, Gravemark, Slagline, Quill, Patina, and Halation also offer 4× Standard and 8× High per slot. Earlier presets for those pedals recall their original ratios. The remaining drive pedals use stage-specific fixed oversampling and antiderivative anti-aliasing.
Use CPU, latency, alias-rejection, and listening targets to evaluate additional nonlinear quality modes.
Cabinet convolution modes provide independent IR quality and latency choices.

High-quality mode should be suitable for studio recording.

Offline rendering may use more expensive processing when explicitly enabled, but playback and rendered sound should remain consistent unless the user selects a different rendering quality.

### Audio regression fixtures

Create or obtain legally usable dry guitar DI recordings for testing:

- Clean chords.
- Arpeggios.
- Sustained single notes.
- Fast melodic lead phrases.
- Palm-muted riffs.
- Blues phrases.
- Power chords.
- Harmonics.
- Bends.
- Vibrato.
- Hard and soft picking.
- Humbucker and single-coil pickups.

Use original recordings or appropriately licensed audio fixtures.

Do not use copyrighted commercial songs as redistributable test assets.

Process identical DI recordings through different effects and amplifier configurations.

Export actual processed WAV files for evaluation.

Analyze:

- Frequency response.
- Harmonic content.
- Total harmonic distortion where meaningful.
- Aliasing.
- Dynamic response.
- Noise floor.
- Peak and RMS levels.
- Spectrograms.
- Impulse responses.
- Delay timing.
- Reverb decay.
- Stereo correlation.
- Latency.
- CPU utilization.

Use loudness-matched A/B comparisons where practical so louder effects are not automatically perceived as better.

Include human listening tests as an explicit quality gate.

Automated metrics alone cannot establish professional guitar tone quality.

Never mark an effect as production-ready solely because it compiles or generates sound.

---

## 13. Signal chain and routing

For the implemented routing model, follow the [multi-path guide](SIGNAL_ROUTING.md) and [architecture](../ARCHITECTURE.md#advanced-routing). Keep ordinary serial and quick A/B state backward compatible. Validate edits through RackChain before publication and use the same graph for Studio, plug-in playback, recording and offline reamping. The [routing tests](../TESTING.md#multi-path-routing) cover these boundaries.

Implement an intuitive visual signal chain editor.

Users must be able to:

- Add effects.
- Remove effects.
- Reorder effects using drag and drop.
- Duplicate effects.
- Replace effects.
- Bypass effects.
- Copy effect settings.
- Paste effect settings.
- Save individual effect presets.
- Group related effects.
- Inspect input and output levels.
- Reset parameters.

Initially support serial signal routing.

Example:

Guitar → Noise Gate → Compressor → Overdrive → Amplifier → Cabinet → EQ → Delay → Reverb → Output

Then introduce:

- Parallel amplifier routing.
- Parallel effects processing.
- Signal splitters.
- Signal mixers.
- Dry/wet branches.
- Independent stereo paths.
- Dual cabinets.
- Crossover routing where justified.
- Global effects.

Validate the processing graph and prevent unsupported cycles.

If feedback routing is introduced, require explicit supported feedback modules and bounded processing.

Automatically compensate for processing latency between parallel branches.

Provide undo and redo for signal-chain modifications.

Changing the signal chain must not introduce loud clicks, crashes, or unsafe audio output.

---

## 14. Photorealistic hardware UI

Create a premium, realistic, hardware-inspired graphical interface using Blender-generated assets.

The visual quality should aim to be comparable to professional guitar software such as AmpliTube while maintaining original branding and designs.

Use a hybrid interface:

- Photorealistic virtual hardware for amplifiers, pedals, cabinets, microphones, and rack processors.
- Clean modern software controls for navigation, preset management, search, settings, and advanced features.

Avoid making the entire application resemble a physical device if doing so reduces usability.

### Design characteristics

- Professional dark studio environment.
- Neutral black and charcoal workspace.
- Restrained accent colors.
- Realistic hardware materials.
- Legible typography.
- Consistent visual hierarchy.
- Well-balanced spacing.
- Minimal unnecessary gradients.
- No excessive neon effects.
- No excessive glassmorphism.
- No generic SaaS dashboard appearance.
- No cluttered cards surrounding every element.
- No cartoon-like hardware.
- No primitive or obviously computer-generated models.

Hardware should appear physically believable.

Include material variations such as:

- Black Tolex.
- Vintage cream Tolex.
- Brushed aluminum.
- Anodized metal.
- Painted steel.
- Powder-coated enclosures.
- Chrome.
- Rubber.
- Bakelite-style plastic.
- Woven speaker cloth.
- Leather.
- Wood.

---

## 15. Blender integration and automation

Actually use the locally installed Blender application to create 3D hardware assets.

Do not merely write Blender scripts without executing them.

### Workflow

1. Detect the Blender executable.
2. Verify the Blender version and available renderers.
3. Create procedural Python modeling scripts using bpy.
4. Execute Blender through its background CLI.
5. Generate editable .blend files.
6. Render preview images.
7. Inspect the actual rendered images using available visual tools.
8. Refine geometry, materials, lighting, camera, and typography.
9. Render final production assets.
10. Integrate the assets into JUCE.
11. Capture and inspect application screenshots.
12. Repeat until the hardware meets professional visual standards.

Use commands similar to:

```bash
blender --background \
  --python-exit-code 1 \
  --python tools/blender/generate_assets.py
```

Use Cycles for final photorealistic rendering.

Use a faster supported rendering engine or reduced render settings for iterative previews.

Detect GPU rendering availability. Provide a CPU fallback.

Do not assume CUDA, Metal, HIP, or other accelerated rendering capabilities are available.

### Reusable procedural hardware components

Create reusable generators for:

- Amplifier heads.
- Combo amplifiers.
- Speaker cabinets.
- Stompbox pedals.
- Rack processors.
- Studio microphones.
- Speaker cones.
- Cabinet grills.
- Leather enclosures.
- Metal faceplates.
- Rotary knobs.
- Chicken-head knobs.
- Pointer knobs.
- Rubber knobs.
- Footswitches.
- Toggle switches.
- Slide switches.
- Power buttons.
- Input and output jacks.
- Vacuum tubes.
- Handles.
- Screws.
- Ventilation grills.
- LEDs.
- Analog VU meters.
- Digital displays.
- LCD panels.
- Labels.
- Control markings.

Create reusable material libraries.

Use bevels, physically believable thickness, realistic proportions, subtle manufacturing details, micro-surface imperfections, appropriate roughness, normal details, and physically based lighting.

Avoid simply placing text and cylinders on rectangular boxes.

### Asset architecture

```text
tools/blender/
├── generate_assets.py
├── components/
├── materials/
├── generators/
├── rendering/
├── validation/
└── configs/

design/blender/
├── amplifiers/
├── pedals/
├── cabinets/
├── microphones/
└── racks/

assets/hardware/
├── amplifiers/
├── pedals/
├── cabinets/
├── microphones/
├── controls/
├── thumbnails/
└── manifests/
```

Generate assets from version-controlled configuration files.

Ensure reproducible rendering with documented settings and consistent random seeds where relevant.

---

## 16. Interactive hardware controls

Use pre-rendered Blender assets with interactive JUCE controls.

Do not require Blender or a full real-time 3D engine at runtime.

### Knobs

- Render high-quality knob sprites.
- Support 64 to 128 frames where appropriate.
- Use smaller sprite sets or composited rotation for simple controls when visually equivalent.
- Keep rotation centered.
- Maintain consistent lighting.
- Use transparent backgrounds.
- Support fine adjustment.
- Support mouse dragging.
- Support mouse wheel adjustment.
- Support keyboard adjustment.
- Support direct numerical input.
- Support double-click reset.

### Switches and indicators

Implement:

- On/off footswitches.
- Toggle switches.
- Channel selectors.
- Illuminated buttons.
- LED on/off states.
- Analog VU meter needles.
- Gain-reduction meters.
- Digital readouts.
- Power indicators.
- Animated level meters.

Every control must be connected to its actual DSP parameter.

All audio automation must update the UI correctly.

All UI changes must update the audio processing engine correctly.

### Hardware manifests

Generate JSON manifests containing:

- Hardware ID.
- Background asset path.
- Native width and height.
- Display scaling information.
- Control IDs.
- DSP parameter mappings.
- Normalized control coordinates.
- Control dimensions.
- Control type.
- Sprite references.
- Frame count.
- Default values.
- Accessibility labels.

Validate all manifests against a defined schema.

Provide a development tool or preview mode for verifying control alignment.

Do not hardcode every virtual hardware design directly into C++ UI classes.

### Performance

- Cache decoded assets.
- Limit decoded image memory.
- Load hardware images on demand.
- Use appropriate-resolution assets.
- Avoid unnecessarily large sprite sheets.
- Minimize repaints.
- Keep graphical work outside the audio callback.
- Use high-DPI rendering.

Do not sacrifice audio callback reliability for graphical animation.

---

## 17. User-friendly application layout

Design the interface for both beginners and professional guitarists.

Use clear visual hierarchy and progressive disclosure.

A beginner should be able to connect a guitar, select a preset, and start playing without understanding DSP terminology.

An advanced user should be able to access precise controls and build complex rigs.

### Main navigation

- Studio
- Presets
- Practice
- Recorder
- Live

Place advanced amplifier, cabinet, capture, and analysis features within their relevant workflows rather than creating unnecessary top-level menus.

### Top toolbar

Include:

- Product branding.
- Preset selector.
- Previous and next preset.
- Save.
- Undo and redo.
- Global bypass.
- Tuner access.
- Tap tempo.
- Audio connection status.
- Settings.

### Studio workspace

Provide:

- Collapsible equipment library on the left.
- Main hardware editing workspace in the center.
- Signal chain panel.
- Optional inspector or parameter panel.
- Compact input and output meters.

Use the majority of the available space for the active hardware.

Do not make the application permanently occupy large portions of the screen with unnecessary sidebars.

Allow panels to collapse, resize, and hide.

### Equipment browser

Support:

- Search.
- Effect categories.
- Amplifier categories.
- Hardware thumbnails.
- Favorites.
- Recently used equipment.
- Drag-and-drop insertion.
- Short descriptions.
- Preview of controls.
- Factory and user assets.

### Beginner mode

Provide:

- Recommended presets.
- Simple tone controls.
- Guided audio setup.
- Clear explanations.
- Suggested effect chains.
- Genre-based browsing.
- Automatic input calibration assistance.
- Easy reset and recovery.

### Advanced mode

Provide:

- Detailed DSP parameters.
- Parallel routing.
- Advanced gain staging.
- EQ graphs.
- Microphone positioning.
- Modulation controls.
- MIDI mappings.
- Neural model information.
- Latency information.
- CPU monitoring.
- Detailed audio diagnostics.

Both modes must use the same underlying audio engine and preset state.

---

## 18. UX and accessibility requirements

Prioritize usability over decorative design.

Implement:

- Resizable plugin and standalone windows.
- High-DPI scaling.
- Consistent control behavior.
- Keyboard navigation.
- Accessible labels.
- Useful tooltips.
- Readable parameter values.
- Clear selected states.
- Clear bypass states.
- Contextual help.
- Searchable settings.
- Undo and redo.
- Non-destructive editing.
- Meaningful empty states.
- Clear error messages.
- Confirmation for destructive operations only.
- Autosave and crash recovery.
- Persistent user preferences.

Do not use unnecessary modal dialogs.

Do not hide frequently used functions behind multiple menus.

Do not use color alone to communicate important states.

Hardware labels must remain readable at normal application sizes.

If a photorealistic hardware layout becomes difficult to use at smaller plugin window sizes, provide a compact parameter view.

Support practical plugin window dimensions and allow scaling without clipping controls.

Test the following user journeys:

1. First application launch.
2. Selecting an audio interface.
3. Selecting the correct guitar input.
4. Hearing the processed guitar.
5. Loading a factory preset.
6. Changing amplifier gain.
7. Adding a delay pedal.
8. Rearranging effects.
9. Saving a custom preset.
10. Recording a guitar performance.
11. Importing a NAM model.
12. Importing a cabinet IR.
13. Recovering from a disconnected audio interface.

---

## 19. Virtual cabinet studio

Create an immersive and realistic virtual recording environment.

Use Blender-generated cabinet and microphone assets.

Provide a clear visual representation of:

- Speaker cabinet.
- Individual speakers where appropriate.
- Microphone selection.
- Microphone positions.
- Microphone distance.
- Microphone angles.
- Secondary microphone.
- Room ambience.
- Cabinet and microphone levels.

Allow microphone movement through drag-and-drop controls.

Include an alternate precise numeric control view.

Initially use pre-rendered visual layers and interactive positioning.

Consider real-time 3D only if it provides a significant user benefit and does not compromise audio performance.

Microphone visuals must accurately represent the acoustic data being used.

---

## 20. Preset system

Implement a robust versioned preset format.

Support:

- Factory presets.
- User presets.
- Favorites.
- Tags.
- Categories.
- Search.
- Recent presets.
- Preset duplication.
- Preset renaming.
- Import and export.
- Individual effect presets.
- Full signal-chain presets.
- Setlists.
- Preset backup and restoration.
- Missing asset detection.
- Schema migration.
- DAW session restoration.

Store presets locally using versioned JSON or another documented suitable format.

Use stable UUIDs for user presets and stable identifiers for factory presets.

Ensure missing external models or impulse responses produce a recoverable warning rather than a crash.

Provide portable preset bundles with associated assets only when redistribution is permitted.

Use atomic file writes and recovery mechanisms.

### Factory preset categories

Clean:

- Crystal Clean
- Warm Jazz
- Vintage Clean
- Studio Clean

Blues:

- Texas Blues
- Warm Breakup
- Vintage Blues
- Dynamic Blues Lead

Rock:

- British Crunch
- Classic Rock
- Arena Rock
- Hard Rock Lead

Melodic lead:

- Singing Lead
- Liquid Solo
- Crying Guitar
- Smooth Instrumental Lead
- Endless Sustain
- Expressive Boutique Lead

Metal:

- Tight Rhythm
- Modern Metal
- Progressive Lead
- Heavy Sustain

Ambient:

- Endless Sky
- Dreamscape
- Shimmer Clouds
- Cinematic Guitar

Worship:

- Spacious Clean
- Dotted Echo
- Ambient Swells

Also include funk, acoustic, experimental, and bass presets.

Factory presets must be created by evaluating actual processed audio.

Do not randomly assign effect settings and claim the resulting presets are professional.

---

## 21. Melodic lead guitar tone

Place particular emphasis on beautiful instrumental electric guitar tones.

Aim to support:

- Smooth melodic rock leads.
- Expressive guitar solos.
- Long natural sustain.
- Warm midrange.
- Clear articulation.
- Emotional phrasing.
- Controlled distortion.
- Spacious delay.
- Natural stereo reverb.
- Dynamic picking response.
- Singing amplifier response.

Create an initial reference chain:

Guitar → Noise Gate → Compressor → Mid-Boost Overdrive → Boutique Lead Amplifier → 4x12 Cabinet → Parametric EQ → Stereo Delay → Hall or Plate Reverb

Evaluate variations of:

- Preamp gain.
- Input calibration.
- Compression.
- Midrange emphasis.
- Cabinet impulse response.
- High-frequency filtering.
- Delay time.
- Delay feedback.
- Delay mix.
- Reverb decay.
- Reverb pre-delay.
- Reverb mix.

Use moderate, controlled gain instead of excessive distortion when appropriate.

Create reference audio renders demonstrating sustained notes, bends, vibrato, slow melodies, and faster lead passages.

Use original musical phrases.

The target is an expressive and professional sound, not a claim of exact reproduction of a particular commercial recording or artist rig.

---

## 22. Audio device setup

Create a guided first-launch audio configuration experience. The standalone settings dialog groups device routing and MIDI in Devices, signal levels and monitoring in Levels, and measurement and reconnection in Diagnostics. Mute audio input is available on every tab.

Allow users to select:

- Audio driver.
- Audio input device.
- Audio output device.
- Guitar input channel.
- Sample rate.
- Buffer size.
- Input gain trim.
- Output gain.
- Monitoring mode.
- MIDI device.

Detect supported USB audio interfaces through the operating system.

Include initial compatibility testing for commonly used devices such as:

- Behringer UMC204HD.
- Focusrite Scarlett series.
- Universal Audio Volt.
- Other standard ASIO, Core Audio, or Linux-compatible interfaces.

Do not assume actual hardware is connected.

If physical hardware is unavailable, test software routing using available virtual devices and clearly mark physical hardware validation as pending.

Provide:

- Input signal detection.
- Input clipping warnings.
- Output clipping warnings.
- Noise floor measurement.
- Buffer underrun detection where supported.
- Estimated latency.
- Measured round-trip latency when loopback measurement is available.
- Device reconnection.
- Helpful troubleshooting instructions.

Explain hardware direct monitoring versus processed software monitoring.

Avoid unintended doubling of dry and processed signals.

---

## 23. Recording and practice studio

The [multitrack V2 specification](CYFRIN_TONE_MULTITRACK_V2_CODEX_PROMPT.md) supplements this original scope. Follow the [Recorder checkpoints](../IMPLEMENTATION_STATUS.md#multitrack-v2-checkpoints) for tested behavior, current gaps and the next reproducible check. The [project guide](RECORDING_PROJECTS.md) describes the standalone workflow and file compatibility.

The professional multitrack brief extends this section with standalone song arrangement, overdub, and mixdown requirements. Consult the feature tracker for implemented and verified scope. [Multitrack brief](PROFESSIONAL_MULTITRACK_RECORDING_STUDIO.md) · [Feature tracker](FEATURE_STATUS.md#recording-practice-and-live)

Implement lightweight guitar-oriented recording functionality.

Do not attempt to recreate a full digital audio workstation.

### Recording

- Record raw DI guitar.
- Record processed guitar.
- Record both simultaneously.
- Waveform visualization.
- Record, pause, stop, and playback.
- Take management.
- Reamping.
- WAV export.
- FLAC export.
- MP3 export where available and appropriate.
- Configurable export settings.

Use background file writing with bounded buffering.

Handle recording disk errors safely.

### Practice studio

- Import backing tracks.
- Playback controls.
- Backing track volume.
- Guitar volume.
- Playback speed.
- Pitch-preserving time stretching where quality permits.
- Pitch transposition.
- A/B looping.
- Metronome.
- Tap tempo.
- Count-in.
- Chromatic tuner.
- Practice session recording.

### Looper

- Record.
- Play.
- Overdub.
- Stop.
- Undo overdub.
- Redo.
- Clear.
- Loop quantization.
- Tempo synchronization.
- Loop level.
- Export loop.
- Footswitch control.

Implement explicit recording duration and memory limits.

Do not allow the looper to allocate unbounded memory inside the audio callback.

---

## 24. Live performance mode

Create a dedicated interface optimized for live use.

Provide:

- Large preset selectors.
- Large footswitch controls.
- Setlists.
- Song sections.
- Scene switching.
- MIDI foot controller support.
- MIDI learn.
- Program change.
- Expression pedal mapping.
- Wah control.
- Volume control.
- Tap tempo.
- Tuner.
- Global mute.
- Clear active-effect indicators.
- Configurable switching behavior.

Prioritize fast preset transitions and predictable output levels.

Preload required assets where appropriate within defined memory limits.

Provide spillover for compatible effects.

Do not perform cloud requests during live preset switching.

The application must remain fully operational offline.

---

## 25. Intelligent tone matching

Implement this after the core effects and amplifier engine are mature.

Allow users to import reference audio in supported formats.

Examples:

- Isolated guitar recording.
- Original guitar solo recording.
- User-owned instrumental recording.
- Appropriately licensed reference material.

### Analysis pipeline

1. Decode and validate reference audio.
2. Allow the user to select a relevant time range.
3. Separate the guitar signal when suitable source-separation technology is available.
4. Analyze frequency response.
5. Analyze dynamic characteristics.
6. Analyze harmonic content.
7. Estimate saturation characteristics.
8. Estimate delay timing.
9. Estimate reverb characteristics.
10. Analyze stereo width.
11. Compare candidate amplifier models.
12. Compare cabinet impulse responses.
13. Optimize effect parameters.
14. Generate ranked candidate presets.
15. Provide loudness-matched A/B comparisons.

Use optimization algorithms and perceptual audio features where appropriate.

Use a user-provided dry DI recording to improve matching when available.

Provide progress, cancellation, and error handling.

Run analysis outside the real-time audio thread.

Prefer local processing.

Studio Tone Match imports reference and dry DI WAVs locally, displays their waveforms, and analyzes independently
selected passages on a background worker. Studio calibration renders a snapshot of the active rack with its
duplicate controls, routing, and audio assets. It offers cancellation and previews primary circuit-amp EQ and
rig Output suggestions before applying them. Applying requires a rig that still matches the measured snapshot.
The review plays a loudness-matched comparison of the measured and suggested rig settings, using the same
dry passage with four seconds of decay. Switching A and B keeps the playhead aligned. Rendering and matching
run on a background worker, while the preview plays through the final output after the standalone recording taps.
Studio can also rank amp and cabinet pairs in the measured rack. It shows the five closest tested pairs and
provides loudness-matched audition of each pair before applying the primary amp and cabinet. Ranking holds
the other settings fixed and requires a primary circuit amp and modeled cabinet. A replacement cabinet
uses its factory mic. Applying requires that the live rig still matches the measured snapshot.
The same offline analyzer uses `analyzeToneReference` and `analyzeToneReferenceRange` through
`cyfrin-render --analyze-reference`. It validates mono or stereo WAV input and analyzes a selected passage of up to
60 seconds. The report covers level, dynamic spread, spectral energy, and stereo width. The local `--calibrate`
command renders a selected rig with the user's dry DI, searches Bass, Middle, Treble, and Output within a bounded
number of trials, and reports editable parameter changes with before-and-after measurements. The optional
`--ab-dir` export renders both presets using the same dry passage and matches their integrated loudness for
listening. Optional `--rank-rigs` compares the built-in circuit amps and modeled cabinet IRs in up to 48 offline
renders, reports the closest tested pairs by spectral error, and calibrates the highest-ranked pair. The search
holds the effects chain and control settings fixed across hardware candidates. Dominant-pitch windows provide
even and odd overtone levels through the eighth harmonic. Matching notes across the reference and dry DI gives
an overtone-change estimate relevant to saturation, with contributions from the rest of the signal path.
Comparable overtone profiles can refine close spectral ties in the rig ranking. With the dry DI from the same
take, calibration estimates stereo repeat timing from a regularized transfer response. It reports the strongest
resolved repeat per reference channel as an advisory Time setting. For an isolated reverb tail, the dry DI
identifies the release point. The analyzer fits the smoothed reference level from 5 to 25 dB below the early
tail peak, with headroom above the noise floor, and extrapolates a broadband 60 dB decay time. Resolved delay
repeats leave the reverb estimate unresolved. Source separation, reverb type and mix estimation, delay feedback and mix
estimation, identifying the source and amount of saturation, external IR and capture comparison, and validated
reference corpora remain follow-up work.

Obtain explicit user consent before sending audio to external services.

Clearly communicate confidence and limitations.

A finished song does not uniquely reveal the original hardware, effect settings, recording process, or guitar performance.

The objective is perceptual similarity rather than guaranteed exact reconstruction.

---

## 26. Natural language tone generator

Implement a system that converts natural language requests into validated editable presets.

Example:

"Create a smooth melodic lead tone with warm mids, long sustain, moderate gain, stereo delay, and spacious reverb."

Return an appropriate effects chain and bounded parameter values.

Initially implement a deterministic local preset recommendation and parameter-mapping system.

Add an optional AI model integration later if it provides measurable improvement.

Do not allow an AI model to execute arbitrary system commands or bypass parameter validation.

All generated presets must:

- Reference available effects.
- Use valid parameter IDs.
- Respect parameter ranges.
- Avoid unsafe feedback configurations.
- Preserve reasonable gain staging.
- Remain editable.
- Be playable immediately.
- Support undo and redo.

---

## 27. Performance optimization

Implement performance monitoring throughout development.

Optimize based on measured bottlenecks.

Support:

- Efficient DSP algorithms.
- SIMD where appropriate.
- Preallocated processing buffers.
- Efficient convolution.
- Efficient neural inference.
- Appropriate oversampling.
- Background model loading.
- Cached hardware assets.
- Selective UI repainting.
- Image memory budgets.
- Configurable meter refresh rates.

Suggested initial targets:

- Measured round-trip latency below 10 ms on suitable hardware.
- Zero audio underruns during defined normal workload tests.
- Stable processing at 48 kHz and 64 or 128 samples on defined reference hardware.
- Responsive UI at approximately 60 FPS where practical.
- Stable memory usage during extended sessions.
- No crashes during repeated preset switching.
- No unbounded CPU or memory growth.

Define reference hardware and test conditions before asserting performance compliance.

Include benchmark presets:

- Basic clean amplifier.
- Standard melodic lead rig.
- High-gain metal rig.
- Dual amplifier rig.
- Heavy neural model rig.
- Ambient stereo rig.
- Complex parallel routing rig.

---

## 28. Plugin integration

Implement the plugin using shared processing and UI components.

Support:

- VST3.
- Audio Unit on supported macOS targets.
- LV2 where supported.

Ensure compatibility with relevant hosts such as:

- REAPER.
- Ableton Live.
- FL Studio.
- Cubase.
- Logic Pro for Audio Unit.
- Ardour.
- Bitwig Studio.

Test only hosts actually available in the development environment.

Do not claim compatibility with untested hosts.

Requirements:

- Correct plugin initialization.
- Bus layout negotiation.
- Mono-to-stereo operation.
- Stereo operation where appropriate.
- Parameter automation.
- MIDI input.
- Host tempo synchronization.
- Host transport integration.
- Session save and restore.
- Preset restoration.
- Multiple simultaneous plugin instances.
- Correct latency reporting.
- Offline rendering.
- Editor resizing.
- Safe editor creation and destruction.
- Plugin bypass.
- Audio tail reporting.

Do not include standalone-only audio device selection inside plugin mode when the host manages audio devices.

---

## 29. Automated testing

Create comprehensive automated tests.

### DSP unit tests

Test:

- Filter response.
- Filter stability.
- Gain calculations.
- Compressor behavior.
- Noise gate behavior.
- Delay timing.
- Reverb decay.
- Modulation frequencies.
- Oversampling behavior.
- Pitch tracking.
- Neural model loading.
- IR convolution.
- Stereo processing.
- Parameter bounds.
- Bypass behavior.

### Audio regression tests

- Render known input signals through effects.
- Compare against validated reference outputs.
- Use numerical tolerances where appropriate.
- Detect unwanted clipping.
- Detect DC offset.
- Detect NaN and infinity values.
- Detect unstable feedback.
- Detect unexpected silence.
- Detect sample-rate-dependent behavior.

### Integration tests

- Signal-chain creation.
- Signal-chain reordering.
- Parallel routing.
- Preset save and load.
- Preset migration.
- Graph replacement.
- Parameter automation.
- MIDI mapping.
- Model importing.
- IR importing.
- Recording and playback.

### Stress tests

- Rapid preset switching.
- Continuous parameter changes.
- Repeated effect insertion and removal.
- Device disconnection.
- Device reconnection.
- Different block sizes.
- Sample-rate changes.
- Long-running sessions.
- Multiple plugin instances.
- Extreme but valid parameter values.

### UI and asset tests

- Missing hardware assets.
- Invalid manifests.
- Knob alignment.
- Control scaling.
- Window resizing.
- High-DPI rendering.
- Keyboard navigation.
- Screenshot comparisons.
- Text clipping.
- Asset memory consumption.

### Plugin validation

Run pluginval and appropriate host-specific validation tools.

Fix reported crashes, state issues, and relevant validation failures before considering the plugin release-ready.

---

## 30. Licensing, security, and distribution

Verify licenses for:

- JUCE.
- Plugin SDKs.
- Neural Amp Modeler.
- RTNeural.
- DSP libraries.
- Audio codecs.
- Machine learning libraries.
- Blender assets.
- Fonts.
- Textures.
- Impulse responses.
- Neural model files.
- Factory audio recordings.

Maintain a third-party license inventory.

Do not bundle unlicensed assets or redistribute commercial captures without permission.

Create original hardware branding.

Validate imported files for:

- File size.
- Format.
- Schema.
- Supported sample rates.
- Resource limits.
- Invalid paths.
- Malformed data.
- Unsupported model architectures.
- Unsafe parameter values.

Implement safe archive extraction if portable preset bundles use archives.

Do not execute scripts embedded in presets, models, or asset packages.

Provide native builds, installation instructions, and packaging configuration for each supported platform.

Set up CI builds for Windows, macOS, and Linux.

Do not claim successful native builds until the corresponding environment has actually compiled and tested the project.

Keep secrets, signing keys, and credentials outside source control.

---

## 31. Optional community and cloud services

Implement only after the local application is stable.

Possible features:

- User accounts.
- Cloud preset backup.
- Community presets.
- Amplifier capture sharing.
- Cabinet IR sharing.
- Ratings.
- Comments.
- Favorites.
- User collections.
- Preset synchronization.
- Optional marketplace.

Use Supabase and PostgreSQL if appropriate.

Implement secure authentication, Row-Level Security, private storage, upload validation, quotas, moderation, copyright reporting, and entitlement verification.

Do not require an account for local guitar processing.

Do not require an internet connection for installed effects, factory presets, or local user presets.

---

## 32. Development phases

Implement in the following order.

### Phase 1 — Working audio foundation

- Configure C++20, JUCE, CMake, and Ninja.
- Build standalone application.
- Build VST3 plugin.
- Implement audio input/output.
- Implement device settings.
- Implement gain controls.
- Implement input/output meters.
- Implement audio processing graph.
- Implement basic parameter system.
- Create automated tests.
- Verify that audio passes through correctly.

Acceptance criteria: working audio input/output and successful build on the available platform.

### Phase 2 — Professional reference tone

Implement:

- Noise gate.
- Compressor.
- Tube-style overdrive.
- Neural amplifier loader.
- Boutique lead amplifier.
- Cabinet IR loader.
- Parametric EQ.
- Stereo delay.
- Hall or plate reverb.

Create a complete melodic lead preset.

Render actual dry and processed guitar recordings.

Analyze the result and refine the DSP.

Acceptance criteria: a musically convincing, stable, expressive melodic lead tone, supported by automated tests and actual listening evaluation.

If human listening evaluation is unavailable, mark that acceptance criterion as pending.

### Phase 3 — Reference hardware UI

Use Blender to create:

- One boutique amplifier.
- One overdrive pedal.
- One compressor pedal.
- One delay pedal.
- One reverb pedal.
- One 4x12 cabinet.
- One microphone.
- Reusable knobs and switches.

Integrate these assets into JUCE.

Implement a professional studio layout and fully functional controls.

Acceptance criteria: real hardware-like appearance, readable controls, correct parameter mappings, and responsive operation.

### Phase 4 — Complete signal-chain editor

- Equipment browser.
- Drag and drop.
- Reordering.
- Bypass.
- Effect replacement.
- Presets.
- Undo and redo.
- Parallel routing.
- Latency compensation.
- MIDI automation.

### Phase 5 — Expanded effects and amplifier library

Implement all remaining effects progressively.

For every effect:

1. Implement DSP.
2. Test DSP.
3. Benchmark DSP.
4. Evaluate rendered audio.
5. Generate realistic hardware assets.
6. Connect the UI.
7. Create useful presets.
8. Validate the complete effect.

Do not prioritize effect quantity over quality.

### Phase 6 — Recording, practice, and live features

- Recorder.
- DI recording.
- Reamping.
- Backing tracks.
- Metronome.
- Tuner.
- Looper.
- Setlists.
- MIDI controllers.
- Live performance mode.

### Phase 7 — Intelligent features

- Tone matching.
- Natural language preset generation.
- Input calibration assistance.
- Neural amplifier capture workflow.
- Advanced audio analysis.

### Phase 8 — Production readiness

- Cross-platform CI.
- Native packaging.
- Plugin validation.
- Performance optimization.
- Visual refinement.
- Accessibility testing.
- Installer testing.
- Documentation.
- License review.
- Crash recovery.
- Release preparation.

### Phase 9 — Optional online ecosystem

- Accounts.
- Cloud synchronization.
- Community library.
- Sharing.
- Marketplace.

---

## 33. Definition of done

A feature is complete only when:

- Actual functionality is implemented.
- The relevant code compiles.
- Its tests pass.
- Audio processing is real and functional where applicable.
- Real-time behavior is validated.
- Parameters are connected correctly.
- State restoration works.
- Error handling exists.
- The UI is usable.
- Relevant visual assets are generated and integrated.
- Performance is acceptable under documented test conditions.
- Documentation is updated.
- Known limitations are recorded.

Do not mark unfinished features as complete.

Do not ship buttons that do nothing.

Do not use simulated waveform displays, fake meters, fake audio processing, or placeholder effects to present an unfinished feature as working.

Mocks are acceptable only in clearly identified tests or development previews.

---

## 34. Required development deliverables

Produce:

- Complete source code.
- Shared audio processing engine.
- Standalone application.
- VST3 plugin.
- Audio Unit and LV2 build targets where supported.
- CMake build configuration.
- Automated test suite.
- Audio regression fixtures.
- Actual processed audio examples.
- Blender Python generators.
- Editable Blender project files.
- Photorealistic hardware renders.
- Interactive control sprite assets.
- Hardware asset manifests.
- Factory presets.
- Cabinet IR library with appropriate licensing.
- Neural model integration.
- Native packaging configuration.
- Cross-platform CI workflows.
- Architecture documentation.
- Development instructions.
- User guide.
- Known limitations.
- Implementation status report.

Place generated builds, screenshots, audio samples, and reports in organized output directories.

---

## 35. Final execution instructions

Begin by inspecting the environment and creating the architecture and implementation plan.

Then immediately proceed to Phase 1.

Do not attempt to generate the entire application in a single unverified implementation.

Work incrementally, but continue implementing subsequent phases as long as the current environment and available resources permit.

After each meaningful milestone:

1. Compile the application.
2. Run automated tests.
3. Execute available runtime checks.
4. Render audio samples where relevant.
5. Inspect actual UI screenshots.
6. Inspect actual Blender renders.
7. Fix identified problems.
8. Update documentation.
9. Update IMPLEMENTATION_STATUS.md.
10. Record reproducible commands and remaining blockers.

When an external dependency, hardware device, operating system, license, or human listening evaluation is unavailable, continue with independent work and clearly document the blocked requirement.

Use the strongest available engineering practices without unnecessary complexity.

Make reasonable technical decisions autonomously when they do not introduce significant cost, risk, or irreversible changes.

Preserve previous working functionality.

The ultimate objective is to build a professional guitar effects software that musicians would genuinely enjoy using because it sounds excellent, feels responsive, looks realistic, and is easy to understand.

Do not prioritize completing a large number of effects over achieving exceptional sound quality.

Establish a high-quality reference amplifier and melodic lead rig first, then expand the platform using that standard.

Begin implementation now.
