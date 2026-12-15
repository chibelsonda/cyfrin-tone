# DSP design

The stereo processor uses single-precision samples and limits imported data before preparation. Mono input is expanded to independent stereo processing channels. Gains, blends and effect bypasses are smoothed. Invalid buffer samples are zeroed. A zero-lookahead soft ceiling protects the processed signal before the global wet/dry blend. [Engine processing](src/core/audio/Engine.cpp)

## DSP units and timing

Audio samples, peak values, and RMS values use linear full scale, where an amplitude of 1.0 is 0 dBFS. Amplitude gain converts from decibels as `10^(dB/20)`. The one-pole time constant uses `1 - exp(-1 / (rate * seconds))` as the per-sample update weight. The low-pass coefficient uses `1 - exp(-2π * frequency / rate)` with both frequency and rate in Hz. `expm1` keeps the update weight precise close to zero. Percentage controls can become normalized gains or mixes before entering the DSP. [Shared DSP primitives](src/core/dsp/DspPrimitives.cpp)

Ember's waveshaper approximates the input between samples, runs the nonlinear stage and DC blocker at 4×, then low-passes before decimation. The 49-tap symmetric FIR has a 24-sample group delay at the oversampled rate, or six input samples. Other drive devices use different antialiasing paths. [Ember](src/features/effects/drive/EmberDistortion.cpp) · [Oversampled waveshaper](src/core/dsp/OversampledWaveshaper.cpp)

Reported latency is in samples. The engine combines the base rig latency with the delays of inserted latency-bearing stages. The split compensates the shorter path at the join and adds the residual delay needed to match the serial latency. Global bypass and the wet/dry blend use aligned dry taps. Speaker response, modulation sweeps, intentional delay taps, and reverb tails describe other timing in the sound. [Engine latency and routing](src/core/audio/Engine.cpp)

## Device implementations

| Module | Implementation |
| --- | --- |
| Hush | Stereo peak detector with an envelope, smooth threshold and release-controlled gain |
| Relay | Stereo-linked VCA compressor with configurable threshold, ratio, attack, release and makeup |
| Phosphor | Stereo-linked optical compressor with a soft knee, fast and slow recovery states, and parallel Mix |
| Latch | Stereo-linked feedback compression with a variable FET-inspired shunt, 4 dB knee, and independent Attack and Release |
| Longleaf | Stereo-linked upward gain for fading notes, with a soft noise-floor transition and a peak guard for new attacks |
| Ember | Frequency-dependent asymmetric saturation with fixed 4× interpolation and decimation |
| Lucent | Level-compensated asymmetric soft clipping in parallel with the input, followed by a treble shelf and output trim |
| Briar | AC-coupled input with a pre-clipping bass shelf, envelope-dependent gain, and antialiased biased soft clipping |
| Keystone | Sweepable state-variable mid band, antialiased soft clipping of the boosted band, and a parallel full-band signal |
| Redcrest | Biased soft-clipping preamp followed by frequency shaping and a symmetric diode knee, both processed at 8× |
| Rivet | Hard diode-style clamp with adjustable threshold asymmetry, antiderivative antialiasing, and 2× processing |
| Gravemark | Variable two-pole crossover, limited bass branch, cascaded upper-band saturation at 8×, and post-clipping Contour and Presence |
| Slagline | Variable input high-pass, cascaded clipping with a slew-limited output stage at 8×, and a sweepable midrange cut |
| Quill | Two inverting transistor-inspired stages at 8× with AC coupling, a hard conduction cutoff, and signal-dependent bias recovery |
| Patina | Smooth asymmetric clipping at 4× with a temperature-dependent operating point and gradual thermal recovery |
| Halation | Symmetric fuzz mixed with a band-limited full-wave rectifier at 4×, followed by Tone and Level |
| Filament | Loaded triode-inspired transfer at 4× with a variable operating point and signal-dependent supply sag |
| Oxide | 4× magnetic saturation with independent remanence per channel, a 95 Hz head bump, and adjustable playback loss |
| Daybreak | 4× asymmetric feedback clipping with adjustable onset, reduced bass gain, and post-drive treble shaping |
| Vesper 50 | Two nonlinear stages with dynamic sag, voicing bands, independent presence and a master trim |
| Harbor 40 | High-headroom preamp, scooped three-band voicing, soft power-stage breakup and supply sag |
| Sterling 65 | High-headroom preamp, 530 Hz mid scoop, gain-dependent bright path and fast supply response |
| Fieldnote 25 | Mid-forward tweed voicing with adjustable nonlinear bias and slower supply recovery |
| Ironwake 100 | Cascaded high-gain preamp, switchable input bass cut, and adjustable power-stage resonance |
| Crownline 30 | British Class A-inspired asymmetric power stage, switchable Chime boost, and passive-style Cut |
| Rookwell 45 | Blended Normal and Bright preamp channels, switchable interstage Boost, and supply-dependent power compression |
| Northwick 80 | Mid-forward cascaded preamp, switchable Lead voicing, and frequency-selective power-stage feedback |
| Loxley 90 | 950 Hz pre-clipping Focus, switchable third preamp stage, and supply-dependent power compression |
| Juniper 35 | Signal-dependent cathode bias with adjustable Bloom, preamp low-mid Fat boost, and sagged power-stage saturation |
| Orison 55 | Preamp sustain compression with makeup gain, switchable Silk filtering between two biased clipping stages, and power-stage sag |
| Strata 120 | Independently clipped low and upper preamp bands, adjustable Low Drive, and a switchable post-power Contour cut |
| Marlow 80 | High-headroom input and output stages, active tone stack, 630 Hz Warmth tilt, and switchable 6 dB input pad |
| Alder DI | High-headroom acoustic pickup input, active EQ, and a switchable 75–800 Hz notch |
| Trestle 300 | Full-band bass preamp with parallel filtered overdrive, output-stage sag, and a switchable 47 Hz Deep boost |
| Foundry 4×12 | 128-sample uniform partitions, 256-point FFT, overlap-add and adjustable post-convolution cuts |
| Bedrock 8×10 | Modeled sealed-bass cabinet with eight driver arrivals, shared partitioned convolution, and post-convolution cuts |
| Bramble 1×12 | Modeled open-back guitar cabinet with front and rear radiation, shared partitioned convolution, and post-convolution cuts |
| Anvil 2×12 | Modeled closed-back guitar cabinet with two driver arrivals and a sealed enclosure response |
| Windrow 2×10 | Modeled open-back guitar cabinet with two nearly aligned front arrivals and delayed rear radiation |
| Kindling 1×8 | Modeled compact sealed guitar cabinet with one driver and a midrange baffle resonance |
| Lark 1×10 | Modeled partially open-back guitar cabinet with one driver and attenuated rear radiation |
| Crossbeam 4×10 | Modeled open-back guitar cabinet with four distance- and angle-weighted speaker paths |
| Vector | Peaking biquad with smoothed normalized coefficients and a live response plot |
| Airlock | Two- or four-pole stereo Butterworth high-pass with a live cutoff plot |
| Dusk | Two- or four-pole stereo Butterworth low-pass with a live cutoff plot |
| Cinder | Stereo resonant band-pass with a log-frequency heel-to-toe sweep |
| Glint | Stereo resonant band-pass swept by the stage's stereo-linked peak envelope |
| Kestrel | Stereo state-variable filter with three output modes and a bipolar envelope sweep |
| Aperture | Stereo resonant state-variable filter with four modes and dry/wet mix |
| Larkspur | Two modeled acoustic guitar bodies built from damped resonances and pickup-response shaping |
| Terrace | Five constant-Q stereo peaking bands with a combined frequency-response plot |
| Ridgeline | Ten octave-spaced stereo peaking bands with a combined frequency-response plot |
| Tidelight | Two independently filtered cubic delay taps with sine modulation, stereo phase control and a dry blend |
| Slipstream | Two short cubic delay taps with stereo sine modulation, signed low-pass feedback and a wet low cut |
| Sundrift | Four first-order all-pass lattice stages per channel with a logarithmic stereo sweep and signed feedback |
| Lumenfall | Stereo gain modulation with a continuous sine, triangle and softened-square shape control |
| Splitbeam | Complementary first-order crossover with opposite tremolo phases on its bass and treble bands |
| Parallax | Stereo pitch modulation through two cubic delay taps with phase-offset sine sweeps |
| Turntide | Two-band rotary speaker with separate horn and drum speed ramps, amplitude modulation and cubic Doppler taps |
| Aureole | Lamp-shaped sweep through four staggered all-pass stages, with dry blend in Chorus and a wet-only Vibrato mode |
| Meridian | Equal-power stereo balance with sine, triangle and softened-square sweeps |
| Afterimage | Filtered stereo cross-feedback delay, fractional taps, bounded feedback, tempo subdivisions |
| Driftwood | Stereo bucket-brigade-style delay with clock-dependent input and output filters, saturation, and modulated cubic taps |
| Windlass | Stereo tape echo with separate wow and flutter delays, playback filtering and variable record saturation |
| Crosswind | Ping-pong delay with a selectable starting side and fully crossed feedback returns |
| Undertow | Stereo reverse delay with overlapping playback windows and low-pass filtering in the feedback loop |
| Waypoint | Four stereo taps with adjustable spread and a filtered return from the final tap |
| Breakwater | Stereo delay with a linked input envelope that attenuates the echo return |
| Moonwake | Stereo delay with independently swept cubic taps and low-pass feedback |
| Starfall | Stereo delay with an octave-up return blended into the repeats |
| Atrium | Stereo pre-delay and diffusion feeding an eight-line damped feedback delay network |
| Stillroom | Adjustable early reflections and a short, modulated eight-line feedback delay network |
| Silverline | Cross-coupled plate reverb with input diffusion, damped stereo feedback, and multiple output taps |
| Twangline | Two coupled spring tanks with dispersive all-pass filters and offset stereo pickups |
| Glasshouse | Image-source chamber reflections and a longer stereo feedback network |
| Highvault | Image-source cathedral reflections with a wider microphone pair and long stereo feedback delays |
| Nightbloom | Progressively weighted stereo input taps feeding a long modulated reverb |
| Prismveil | Modulated stereo reverb with a separate octave-up regeneration loop |
| Backwash | Diffused stereo reverb played backward in overlapping windows |
| Stonefield | Stereo convolution with a modeled chamber IR and custom WAV import |

Lucent applies first-order antiderivative antialiasing to the difference between its cubic clipping curve and the clean signal. With Treble and Level at zero, samples below the clipping threshold retain their original timing and gain. Blend controls the amount of DC-blocked clipping signal returned to the input path. [Antiderivative antialiasing method](https://www.dafx.de/paper-archive/details/vem_XXF5qBbfiWOH2RVVAA)

Phosphor uses a stereo-linked peak detector and a 12 dB soft knee. A fast optical state follows the selected Attack and releases with a 65 ms time constant. A second state takes 340 ms to charge and releases with a 1.15 s time constant. Both states contribute to attenuation, so a brief note recovers quickly and a long note leaves more residual gain reduction. Actual optical attenuators can exhibit this duration-dependent recovery. [Universal Audio optical attenuator documentation](https://media.uaudio.com/assetlibrary/l/a/la-2a_manual.pdf#page=15)

Latch senses the peak after attenuation with the previous sample’s gain setting. The original shunt model increases conductance slightly as drain voltage rises. The sidechain uses a 4 dB knee and a feedback gain derived from Ratio. Scaling the attack step by the loop gain keeps the response stable at high ratios and sub-millisecond attack times. The fast feedback topology draws on established FET designs. [Universal Audio FET gain-reduction circuit](https://media.uaudio.com/assetlibrary/2/-/2-1176_manual.pdf#page=31)

Longleaf lifts a fading note toward −20 dBFS. A stereo-linked peak follower updates immediately on peaks and decays with a 32 ms time constant. Sustain sets the strength of the lift, capped at 22 dB. The Floor control tapers that lift over an 18 dB transition. Bloom controls how quickly lift rises, and it recedes with an 8 ms time constant. A peak-dependent bound removes boost immediately on strong new attacks. Below Floor and after its short release, the unit returns to unity before Level.

Phosphor and Latch report gain reduction before Mix and Makeup. Longleaf reports upward gain before Level. Each installed slot publishes its own reading at the end of each audio block.

Briar shapes the low end before clipping so Body can change how readily the lower strings break up. A per-channel envelope reduces drive while a strong note rings out, with 2.6 ms attack and 85 ms release constants. The biased soft limiter uses the analytic divided difference of its antiderivative. A DC blocker, variable low-pass Tone control, and independent Level follow the clipping stage. Briar adds no declared rack latency.

Keystone adds a soft-clipped mid band to the original signal. Focus moves a fixed-Q state-variable band pass from 450 to 1,600 Hz, and Mids sets the small-signal boost up to 16 dB. Drive changes how early the boosted band compresses. First-order antiderivative antialiasing and a DC blocker operate on the added band. The full-band signal retains the rack's existing timing.

Redcrest applies a variable input high-pass before its biased preamp and removes low frequencies between the preamp and diode stage. The diode knee rounds into a bounded plateau as Drive rises. Tone adjusts the low-pass after both stages. The clipping path uses 8× linear interpolation and causal four-pole Butterworth decimation. Output coupling removes DC at the host rate, and the rack retains its existing declared latency.

Rivet uses a single hard clamp with an AC-coupled input. Drive sets the level into the clamp. Asymmetry lowers the negative clipping threshold and adds even harmonics. The clamp is integrated over two intervals per sample before a four-pole Butterworth low-pass handles Filter and decimation. Output coupling removes DC from the asymmetric setting. Rivet retains the existing declared rack latency.

Gravemark moves the crossover from 125 to 510 Hz as Tight rises and reduces the separately limited bass branch. Drive feeds the upper branch into asymmetric exponential limiting, interstage shaping, and a second saturation stage. Gravemark and Redcrest share 8× linear interpolation and causal four-pole Butterworth decimation. Contour boosts or cuts around 820 Hz after clipping. Presence adjusts the upper frequencies around 2.9 kHz. Gravemark retains the existing declared rack latency.

Slagline puts a 65–420 Hz high-pass ahead of the gain stages. A high-frequency emphasis feeds the soft-clipping preamp, then an AC-coupled stage clips at fixed amplitude limits with a finite slew rate. Both stages run at 8×. Mid Frequency moves the centre of the post-clipping cut from 300 to 1,800 Hz, Scoop sets its depth from 0 to 18 dB, and Edge controls the final low-pass. Slagline retains the existing declared rack latency.

Quill uses an inverting first stage and an AC-coupled second stage with a hard conduction cutoff and bounded collector current. Forward excursions charge the bias state with a 2.1 ms attack and 32 ms recovery constant. Bias moves the resting operating point and sets how much that charge pushes the stage toward cutoff. Both stages run at 8×, and Tone and output coupling follow decimation. Quill retains the existing declared rack latency.

Patina uses an AC-coupled input and a biased arctangent transfer. The small-signal region passes fading notes, while stronger input drives the rounded shoulders. Temperature shifts the modeled operating point with an exponential leakage approximation, and signal power adds a slow bias change with a 520 ms time constant. The 9 °C scale for leakage comes from published transistor measurements. [McPhun's comparison of germanium and silicon transistors](https://wrap.warwick.ac.uk/id/eprint/73862/1/WRAP_Thesis_McPhun_1974.pdf#page=32)

The stage processes at 4×. Subtracting its idle output lets the bias move smoothly during silence. Tone and output coupling follow decimation. Patina retains the existing declared rack latency.

Halation splits the AC-coupled signal into symmetric fuzz and a filtered full-wave rectifier. The rounded fold produces a dominant second harmonic on a single note and sum and difference products on chords. DC removal before the octave branch's final saturation keeps the rectifier centred. Octave crossfades the two paths before decimation. Tone and Level act after the blend, and Halation retains the existing declared rack latency.

Filament uses a normalized three-halves-power triode response and solves the loaded current with four fixed Newton iterations per oversampled step. Bias sets the operating point and changes the balance of even and odd harmonics. Classic triode models use this power law for plate current. [Vacuum tube model equations](https://www.normankoren.com/Audio/Tubemodspice_article.html)

The supply follows excess current with a 9 ms attack and 140 ms recovery. Sag sets how far the available swing falls during a heavily driven note. Filament runs this stage at 4× and applies Tone, output coupling, and Level after decimation with the existing declared rack latency.

Oxide uses a simplified tape-inspired model. After a small record pre-emphasis, a soft saturation curve sets the target magnetization. Each channel retains a bounded remanence value until the target moves beyond a fixed band. A small contribution from that stored value lets an earlier signal change how the next quiet note saturates. The nonlinear stage runs at 4× and adds no declared rack latency. Tape hysteresis, playback bass resonance, and high-frequency loss informed the design. [Real-time Physical Modelling for Analog Tape Machines](https://www.dafx.de/paper-archive/details/Z5Ow_E5YHVxvndTAyeEuzA)

After decimation, Bump sets the gain of a bell at 95 Hz. Wear lowers the playback low-pass from 11.8 kHz to 2.3 kHz. Output coupling removes the DC component of the remanence before Level.

Daybreak gives the lows less gain around a fixed 215 Hz transition so the lower strings stay clearer as Drive rises. The feedback stage stays linear below its positive and negative conduction thresholds. Above each threshold it solves a quadratic current approximation, which rounds off louder peaks while keeping the slope continuous at onset. Headroom moves both thresholds together and leaves quiet-note gain steady. The clipping stage runs at 4×. A treble shelf and Level follow decimation, with no additional declared rack latency.

The factory cabinet IR models a voiced speaker with filtered direct response and synthetic reflections. The FIR export is supplied for comparisons. Import accepts mono or stereo WAV and averages stereo channels for a common cabinet response. Windowed-sinc resampling and a gain bound precede convolution preparation.

Standard and Extended IR report 280 samples, covering two 128-sample cabinets and four 6-sample amplifier and Ember stages. Low Latency uses 64-sample cabinet partitions and reports 152 samples. Standard and Low Latency process up to 8,192 taps per cabinet mic. Extended IR raises the limit to 32,768 taps at the cost of more work for long responses. Parallel branches align to the longer path and pad the join to preserve the active mode's total. Tidelight has a 14 ms center delay with up to 8 ms of sweep in its wet path. Its blend preserves the dry timing and reported latency. Routing changes fade through the aligned dry path.

The delay pedals, Stillroom, Silverline, Twangline, Glasshouse, Highvault, Nightbloom, Prismveil, Backwash, and Stonefield support spillover. Pedal bypass fades the input send to zero and the dry path up to unity over the existing smoothed transition. The wet return stays at its Mix level as the tail decays. Ordinary rack removal clears filter history and invalidates stored samples at the silent point of the routing crossfade. The cleared histories read as silence as the buffers fill again. Other effects use the rack's regular bypass fade.

Live preset recall can also clear history for delay and reverb slots shared by both routes. **Keep matching tails** retains history when a slot's position, parallel section, and controls match. Removing an eligible branch suffix or common prefix also permits an unchanged common suffix to move to the end of the incoming route. A synced delay must retain its tempo. A compatible saved-rig convolution reverb retains the previous processor when the prepared IR is adopted. **Clear tails** resets every shared spillover slot. The routing publisher marks those slots in the same revision counters used for removals, so the callback resets them at the zero-wet point of the aligned routing fade, even if it skips an intermediate publication. The Recorder captures those revisions for offline reamping. [Routing publication](src/core/graph/SignalRouting.cpp) · [Live preset policy](apps/plugin/ProcessorLivePresets.cpp)

**Keep matching tails** can also detach the last one or two consecutive delay or reverb slots, including convolution reverb, removed from the end of a serial rack or its post-join section. Each branch can independently drain up to two terminal slots. The outgoing common section can contain up to two removed time effects and two retained algorithmic effects in any order. The same common section can drain when both branches stay installed. All retained effects must form an unchanged, ordered output suffix in the incoming route. The retained stages after the last removal share their processing with the incoming signal when their downstream latency matches. The callback captures the outgoing strip gain, pan, mute, ABY selection, and Blend before applying incoming controls.

At the routing fade midpoint the same prepared processors drain in their outgoing order using their old control targets. Each detached branch starts with silence, and its return passes through the outgoing mixer, branch alignment, and independent common stages. The detached route ends after the last removed effect and any fixed compensation before the first shared effect. If there is a shared suffix, the callback adds the aligned return before its first stage in the new rack and advances that stage once per sample with both inputs. This return follows the incoming output gain, rig transition, and mix.

Each retained stage before the last removed effect exchanges its full DSP state with a prepared spare. The spare keeps the outgoing delay memory and send smoother, and the live slot starts with empty history and the incoming controls. When there are no retained stages after the last removal, the independent return uses the outgoing output gain. The standalone reserves the extra storage during device preparation, and Recorder reamp reserves it for recorded recalls that request spillover. The exchange moves the existing delay buffers between voices and does no allocation on the callback. [Algorithmic voices](src/core/audio/TimeEffects.cpp) · [Tail renderer](src/core/audio/EngineSpillover.cpp)

Preallocated alignment buffers start empty, so samples already buffered in the old alignment stages follow the ordinary routing fade. Each return fades in over 128 samples after alignment and fades out over the final 120 ms of the four-second limit. A further recall releases the group early. A route change that invalidates a shared input or reinstalls a removed slot clears the old return. Each removed slot must advance exactly one removal revision so a skipped remove and reinsert cannot revive stale history. Recorder replays the same rules with the saved controls, route, and removal markers. [Take automation](src/features/recorder/TakeAudioFiles.cpp)

When a prepared replacement IR arrives, Stonefield sends new input to it and feeds silence into the old processor. The old wet return retains its pre-delay, convolution history and controls, and mixes into the rack for up to four seconds with a final 120 ms fade. Each slot can drain one prior response. A rapid replacement releases the oldest return over up to 128 samples and promotes the ready IR on the following sample. The publisher reclaims retired IRs outside the audio callback. A Live clear discards the audible decay. A removed Stonefield uses the outgoing route for its tail. Retained Stonefield is outside the shared and forked post-join handoff. [IR transition](src/core/audio/EngineConvolution.cpp) · [Resource lifetime](src/core/realtime/RealtimeSlot.h)

Slipstream sweeps its wet delay between 0.5 and 5.5 ms at full depth. Cubic interpolation has an absolute weight sum of at most 1.25. The low-pass filter and ±70% feedback keep the loop gain below one. Sundrift sweeps the cutoff of its four all-pass stages around 620 Hz by up to two octaves in either direction. The normalized lattice limits energy gain as the coefficients move, and a one-sample return carries the ±65% feedback. The modulation pedals use the same smoothed stereo oscillator implementation with separate state per instance.

At full Depth, Lumenfall's gain spans zero to unity. Its Shape control blends continuously between three envelopes, and Width offsets the modulation phases by up to 180° across the two channels. At zero Depth the stage passes audio at unity gain.

Splitbeam uses a prewarped, topology-preserving low-pass filter. Subtracting its low-band output from the input produces the complementary high band. The two gain envelopes move in opposite phases, with a smoothed crossover adjustable from 180 Hz to 1.8 kHz.

Parallax outputs the modulated taps at full wet. At full Depth it sweeps between 1.5 and 6.5 ms, and a faster sweep produces a larger pitch deviation. The moving tap time is part of the effect. The rack reports the latency of the active cabinet convolution mode.

Turntide splits the signal at 800 Hz for the horn and drum. The drum rotates at 78% of the horn speed and ramps more slowly. Separate stereo taps model changes in the distance to the virtual microphones. As a rotor approaches a microphone, the tap gets shorter and the gain increases. At 0% Depth the two bands recombine through a common 2 ms tap.

Aureole squares the unipolar oscillator and applies separate 12 ms rise and 45 ms fall time constants to shape the optical sweep. The four stage centers at zero Depth are 160, 420, 960 and 2250 Hz. The staggered stages produce two unevenly spaced notches when Chorus sums the shifted signal with the dry input. Vibrato uses the same stages at full wet, and changing modes crossfades between the two mixes.

Meridian uses the same continuous sine, triangle and softened-square contour as Lumenfall. The left and right squared gains sum to two, preserving total power for centered mono input and keeping each stereo channel independent. The effect adds no processing latency.

Driftwood narrows the input and output filters as the delay time increases. Both filters and a soft saturation stage color each trip through the feedback loop. Tap changes crossfade over 40 ms, with the newest request taken up when the current crossfade completes. Free time runs from 35 to 720 ms, and tempo sync can reach two seconds at 30 BPM. At full Mod, the stereo clock shifts the taps by up to 2.4 ms in opposite directions. Feedback is bounded to 75%.

Windlass shares the crossfading stereo delay with Driftwood. Its wow oscillates at 0.58 Hz with up to 2.8 ms of tap movement. Flutter adds up to 0.24 ms at 8.3 Hz. Drive reduces the tape saturation headroom while preserving small-signal gain. A 5.1 kHz low-pass filter darkens each trip through the feedback loop, and a 140 Hz high-pass filter shapes the wet output. The feedback control tops out at 75%.

Crosswind sends the mono sum to the selected starting side and smooths changes to that send. The delay keeps separate left and right lines, and a 6.4 kHz low-pass filter feeds each line's output into the opposite line. Feedback is bounded to 78%. It uses the shared 40 ms crossfade for timing changes and keeps the dry channels independent.

Undertow plays captured audio backward by moving each tap two samples farther from the advancing write head per output sample. Two windows overlap by half their length and use complementary smoothstep gains. Length changes crossfade between the old and new window lengths over 40 ms. Each channel has its own feedback loop with an adjustable low-pass filter and a 74% feedback limit. The effect leaves the rack's reported latency and dry alignment unchanged.

Waypoint reads four cubic taps from a shared pair of delay lines at ⅜, ½, ¾, and the full delay time. All four taps crossfade together over 40 ms when the timing changes. Spread adjusts the stereo balance of each echo, and the final tap on each channel feeds a 5.8 kHz low-pass filter and a feedback gain capped at 75%. That loop preserves independent stereo histories. The tap timing adds no reported rack latency.

Breakwater tracks the larger absolute input sample across the two channels with a 5 ms attack and an adjustable 60–800 ms release. The envelope applies the same attenuation to both wet channels, preserving their balance. Each channel has its own 5.6 kHz feedback filter and a feedback gain capped at 75%. Attenuation follows the feedback tap so the delay history keeps its level and the echoes can swell back after a phrase. Bypass fades out the input to both the delay and the detector, allowing existing repeats to recover and decay.

Moonwake sweeps its wet taps in opposite directions with a sine oscillator from 0.10 to 3.00 Hz. At full Depth each tap travels up to 6 ms either side of the center. When the center changes, its 40 ms crossfade keeps the modulation phase continuous. Independent 6.5 kHz low-pass filters shape the feedback, bounded to 75%. The dry signal keeps its original timing and pitch.

Starfall reads a short stereo history at twice the input speed to generate an octave-up voice. Two 32 ms playback windows overlap by half their length with complementary smoothstep gains. Three low-pass stages soften high frequencies ahead of the faster playback. The Shimmer knob blends the shifted and unshifted echoes. A separate 5.6 kHz feedback filter recirculates the unshifted tap at up to 75% feedback, so each repeat gets the same octave layer. The base echo interval crossfades over 40 ms when Time or tempo changes.

Stillroom sends the pre-delayed signal to four early reflections per channel at nominal times from 3.1 to 19.7 ms and to two all-pass diffusers per channel. The diffusers feed an eight-line Householder network with nominal delays from 11.6 to 31.7 ms. Size scales the reflection and network delays while the pre-delay control crossfades its own taps. Two slow oscillators introduce up to 0.35 ms of movement in the network. The network gains follow the target decay time and damping, and separate output filters and stereo width shape the combined wet signal.

Silverline sends each pre-delayed channel through four input all-pass diffusers. Each tank adds two more diffusion stages, a short modulated line, and a longer delay whose damped return feeds the opposite tank. Intermediate taps from both tanks form the stereo wet signal. Size scales the modulated and long delays, and a 0.57 Hz oscillator adds up to 0.40 ms of movement. The tank gains follow the specified decay time. Silverline shares the output filters, width, and wet/dry mix with Stillroom.

Twangline drives two damped loops with nominal lengths of 34.7 and 41.9 ms. Each loop has eight second-order all-pass sections that delay bands of frequencies by different amounts. Diffusion blends this dispersed signal into the loop, and an orthogonal rotation couples the returns. Size scales the loop lengths and pickup spacing. A 0.73 Hz oscillator adds up to 0.30 ms of movement. A soft saturator shapes the input to the springs, and the stereo wet return uses the shared reverb filters and Width control.

Glasshouse models a 6.4 × 4.8 × 3.7 m rectangular chamber with two virtual sources and two microphones. It derives its first- and second-order reflections from mirrored source positions, with each reflection attenuated by distance and the walls it strikes. The twelve shortest reflected paths from each source to each microphone form the early stereo response. A parallel branch drives the same eight-line tank as Stillroom with longer nominal delays of 27.1–63.5 ms. Size scales the reflection times and tank lengths, and the pre-delay crossfades its taps as settings change.

Highvault uses the shared image-source algorithm with a 30 × 16 × 21 m rectangular approximation of a cathedral. It retains eighteen paths per source and microphone pair. At nominal size the first reflections from the left source arrive about 9.77 and 12.49 ms after the direct reference, before any pre-delay is added. The later reflections overlap an eight-line feedback network with nominal delays of 51.1–106.1 ms. Size adjusts both stages, and the shared output filters and width shape their combined return.

Nightbloom feeds the tank through eight delayed copies per channel. At nominal Size the copies span 12.7–211.1 ms, with increasing gains toward the later taps. The wet response builds gradually as those copies enter the eight-line feedback network. Size scales both the input spacing and the tank lengths. The modulation range reaches ±1.2 ms at full depth, and the dry path keeps its original timing.

Prismveil blends the original input with an octave-up voice from the same processor as Starfall. Independent 137 and 157 ms returns feed shifted audio back through the pitch processor at a gain capped at 0.42. Successive passes add higher octaves. Both voices then feed an eight-line reverb tank whose feedback follows Decay and Damping independently of the octave loop.

Backwash sends the pre-delayed input into an eight-line tank and records its stereo wet output. The same processor as Undertow plays that history backward in two windows that overlap by half their length. Length sets the capture window from 120 to 1600 ms, with a 40 ms crossfade when it changes. The backward playback stays outside the tank's feedback loop. The dry signal keeps its original timing, so the wet swell follows the played note.

Stonefield uses 128-sample FFT partitions for the first 896 impulse samples and 1024-sample partitions for the remainder. The two sections meet at their exact offsets, beginning with 128 samples of wet latency. Products using past input spectra are spread across each late partition, and FFT boundaries are staggered across channels and instances. The dry path retains the fixed rack timing. The factory IR is a 1.5-second stereo impulse capture of the chamber model with modulation set to zero. Imported WAV files retain their stereo balance through band-limited resampling and share one normalization gain. Each slot prepares responses off the audio thread and crossfades replacements. Decay applies an attenuation envelope to later partitions and Damping filters the late section. Pre-delay, diffusion and modulation shape the signal entering the convolver, with Size controlling the diffuser delay lengths.

Terrace cascades five peaking stages with centres at 100, 250, 630, 1600 and 4000 Hz and a Q of 1.1. Ridgeline uses ten octave-spaced centres from 31.25 Hz to 16 kHz with a Q of √2. Both smooth gain with a 14 ms time constant and use topology-preserving state-variable filters with independent states for each channel. Bands at or above 49% of the current sample rate pass signal through and retain their stored gain. The plot evaluates the same peaking response with a bilinear frequency transform and adds the band responses in decibels. Neither graphic EQ adds processing latency to the rack.

Vector's plot evaluates the normalized digital biquad coefficients at the current sample rate. It uses the same design function as the audio stage and shows the target response for the chosen Frequency, Gain and Q. The audio stage smooths its coefficients over a 14 ms time constant.

Airlock and Dusk share a Butterworth filter built from trapezoidal state-variable cells with double-precision histories. Airlock takes the high-pass output and Dusk takes the low-pass output. The 12 dB/oct mode uses a two-pole section. The 24 dB/oct mode cascades two differently damped sections to preserve the Butterworth response. Cutoff changes smooth the shared prewarped frequency over an 18 ms time constant. The two slopes process in parallel so the output can crossfade between them with a 15 ms time constant. The plot uses the equivalent bilinear response for the selected slope. Both slopes reach −3 dB at the cutoff and add no fixed delay to the rack.

Cinder uses the band output from a topology-preserving state-variable filter with independent histories for each channel. The 0–100% treadle position sweeps the centre logarithmically from 350 Hz to 2.2 kHz. The response has a Q of 3.3 and peaks about 1.94 dB above unity. The prewarped centre smooths with a 10 ms time constant. The live plot evaluates the same digital response at the target position.

Glint shares the Cinder resonator. A linked detector follows the greater absolute input from the two channels at the effect's position in the rack. Sensitivity sets the level for full opening from −6 to −42 dBFS, and Range scales the detected position. The envelope uses separate attack and release coefficients. The sweep adds 8 ms of smoothing before looking up the prewarped centre in a table built at the current sample rate. A per-instance atomic reading publishes the processed sweep position once per block for the plot.

Kestrel uses Glint's stereo-linked peak detector. It offsets the base cutoff by up to three octaves in either direction and limits the result to 31.25 Hz–8 kHz. A prewarped table supplies the per-sample cutoff coefficient. Independent filter histories share this cutoff and a common damping coefficient to preserve the stereo balance. The normalized band-pass output has unity gain at cutoff. The low-pass and high-pass outputs use the selected Q at cutoff. An 8 ms smoother follows the sweep. Cutoff, resonance, depth and sensitivity changes smooth over 14 ms, and mode changes crossfade over the same time constant. The plot uses the active cutoff with the selected mode and resonance.

Aperture shares Kestrel’s stereo state-variable stage. It uses an automatable frequency and a Q range of 0.7–6. The notch sums the low-pass and high-pass outputs to cancel at the selected frequency. Frequency, damping, mode weights and Mix smooth with a 14 ms time constant. The response plot evaluates the complex dry/wet sum, including its phase, using the selected settings.

Larkspur filters the direct pickup signal through a 62 Hz high-pass, three shaping bands and a 9.7 kHz low-pass. Three parallel damped modes model the main air, soundboard and back resonances of each voicing. Concert uses centres at 109, 212 and 385 Hz. Jumbo uses centres at 91, 166 and 306 Hz with stronger low resonance. Body scales the modal contribution. Air changes the 5.1 kHz shaping band. The stages preserve independent left and right histories. Body, Air, Mix and voice transitions smooth over 14 ms. The graph calculates the complex response of the selected voice and the dry/wet mix. The simulator adds no fixed processing delay.

Harbor 40 uses a high-pass coupling stage, a lightly biased preamp, a three-band tone stack with a gentle mid scoop, and a separate power saturation stage. A smoothed envelope reduces the power-stage drive as the simulated supply sags. Presence shapes the final high band before oversampled decimation. The Headroom control changes the power-stage clipping threshold while keeping its small-signal gain steady. Vesper’s Depth adds up to 9 dB in a low band from the power stage.

Sterling 65 shapes the input with a 43 Hz coupling cut and an optional bright path around 1.73 kHz. The bright contribution decreases as Gain rises. Its three-band tone stack uses a 530 Hz mid filter, and its power stage uses a faster supply envelope for a firmer attack.

Fieldnote 25 uses a 53 Hz coupling filter, a mid-forward passive-style voicing, and a power stage with a 6.2 Hz supply envelope. Bias changes the preamp asymmetry and applies a smaller offset to the power stage. Centre bias gives symmetric clipping, and moving away from centre adds even harmonics. The oversampled DC blocker removes the output offset.

Ironwake 100 uses a biased first clipping stage, an AC-coupled second stage, and a power stage with a fast supply envelope. Tight blends in a 165 Hz input bass cut before clipping. Resonance boosts a broad low-frequency band centered near 107 Hz after the power stage. Both controls smooth changes during playback.

Crownline 30 uses a 59 Hz input coupling filter, an optional 2.45 kHz Chime path into a biased preamp, and a power stage with load-dependent bias and supply sag. Cut blends the power-stage signal with a 1.9 kHz series RC wave digital filter. The capacitor reflection is stored between oversampled steps, and the series adaptor uses a prewarped port ratio. This retains the bass while progressively reducing the high end. Chime and Cut smooth their changes during playback.

Rookwell 45 blends separate Normal and Bright preamp channels before the shared driver. Normal uses a 41 Hz coupling filter and a 3.15 kHz roll-off. Bright uses a 138 Hz coupling filter and a high shelf starting near 1.31 kHz. Both stages clip asymmetrically with different bias points. Boost adds about 5.6 dB ahead of the driver saturation, and the power stage uses an 8.3 Hz supply envelope to compress sustained input. Channel mix and Boost smooth their changes during playback.

Northwick 80 uses a 67 Hz coupling filter, a biased driver stage, and a mid-forward tone stack. Lead increases drive in both preamp stages and adds a 210 Hz shelf that trims bass before clipping. Damping returns a 395 Hz low-pass version of the power-stage output to the next oversampled step as negative feedback, reducing low-frequency gain while retaining the upper range. The power stage responds to a 14.5 Hz supply envelope. Lead and Damping smooth changes during playback.

Loxley 90 high-passes the input at 78 Hz and uses a 950 Hz state-variable band-pass for Focus. It adds that band before two asymmetrically biased clipping stages. Cascade blends in a third stage with a 136 Hz coupling filter and a 6.8 kHz low-pass. Its filter state stays current as the switch crossfades. The power stage compresses sustained signals with a 9.5 Hz supply envelope.

Juniper 35 uses a 52 Hz input coupling filter. Fat blends in a 160–930 Hz band before the nonlinear preamp. Bloom scales a preamp bias shift that builds above the grid-current threshold with an 11 ms attack and releases with a 105 ms time constant. The power stage has its own 7.6 Hz supply envelope for Sag. Each stereo channel retains independent bias and supply histories.

Orison 55 high-passes the input at 67 Hz. Sustain applies makeup gain and uses the input envelope to reduce gain above a threshold before the first asymmetric stage. The detector has a 6 ms attack and a 145 ms release. Silk blends in a 3.37 kHz low-pass before the second clipping stage. Sag uses a separate 11.8 Hz supply envelope after the tone stack.

Strata 120 high-passes the input at 51 Hz and splits it into complementary low and upper bands at 195 Hz. The bands clip independently with different bias points. Low Drive changes how hard the low band clips. The upper path rolls off above 4.85 kHz before the bands recombine. The power stage uses a 19 Hz supply envelope and a post-stage 360 Hz state-variable filter. Contour subtracts a share of that filter's band-pass output for about 5.3 dB of cut at the center frequency.

Marlow 80 uses a 32 Hz input coupling filter and a switchable 6 dB pad before the high-headroom preamp. The active tone stack combines bass and treble shelves with a 690 Hz mid band. Warmth tilts the result around 630 Hz, raising the lower register by up to 3 dB and reducing the upper register by up to 3 dB. The symmetrical output stage soft-limits near its rails. Sag uses a 17 Hz supply envelope with less voltage droop than the valve-inspired amps.

Alder DI rolls off sub-bass with a 42 Hz input high-pass and uses a high-headroom preamp stage with a 14.6 kHz bandwidth limit. Its neutral tone settings preserve the input spectrum across the guitar's main range. Bass and Treble are shelves, Middle centers at 940 Hz, and Presence shapes the upper range. Sag controls the strength of a 16 Hz supply envelope. The switchable state-variable notch follows its frequency control from 75 to 800 Hz with a Q of about 5.9 and a center cut of about 34 dB. Frequency and engagement smooth with a 12 ms time constant. The Alder Direct preset bypasses the cabinet stage.

Trestle 300 starts with a 24 Hz coupling high-pass and a high-headroom preamp. Its output DC blocker uses a 7 Hz corner to preserve the low-B fundamental. The parallel drive path uses a 195 Hz high-pass before asymmetric clipping, then a 185 Hz high-pass and a 3.72 kHz low-pass. Drive Blend adds that path to the clean signal before the active tone stack. The supply envelope has an 8 ms attack and a 110 ms release. Deep adds a boost of about 3.9 dB at 47 Hz after the power stage. Trestle Direct bypasses the guitar cabinet.

All fifteen circuits use the same 4× oversampling and six-sample alignment. Each amp slot crossfades between the audible circuits over a 14 ms time constant and resets an inactive circuit's history when it enters the fade.

Bedrock 8×10 builds a 45 ms impulse from eight distance-weighted arrivals and two short reflections at a fixed virtual microphone. A 38 Hz second-order sealed-box response and two high-frequency roll-offs shape the arrivals.

Bramble 1×12 builds a 36 ms impulse from a single driver at a fixed virtual microphone. A direct arrival and two short reflections combine with the delayed, low-passed, opposite-polarity rear radiation. That interaction reduces low-frequency energy and shapes the midrange. Driver and air filters roll off the high end.

Anvil 2×12 builds a 30 ms impulse from two drivers spaced 33 cm apart. The fixed virtual microphone sits 35 cm in front of the baffle and 10 cm toward the first driver. The farther driver arrives later with less high-frequency energy. The two arrivals partially cancel around 2.1 kHz. A second-order 92 Hz sealed-box response limits the low end while retaining the low mids.

Windrow 2×10 builds a 34 ms impulse from two drivers spaced 28 cm vertically. Its fixed virtual microphone sits 39 cm in front of the baffle and 2.9 cm above the midpoint, corresponding to about 57 µs between arrivals. The front paths combine with reflections and low-passed, opposite-polarity rear radiation. This produces a lighter bass response than Bramble while retaining upper mids around 2.1 kHz.

Kindling 1×8 builds a 24 ms impulse from one direct arrival and two short reflections. A second-order 155 Hz sealed-box response limits bass, and a baffle resonance around 1.08 kHz reinforces the mids. The cone and air filters reduce high-frequency energy.

Lark 1×10 builds a 28 ms impulse from one direct arrival, two short front reflections, and two delayed paths from the partially covered rear. The rear paths are low-passed at 1.7 kHz and combine with opposite polarity. With an 87 Hz coupling filter, Lark retains more of the low E fundamental relative to the midrange than Kindling and more energy around 1 kHz relative to 700 Hz than Bramble.

Crossbeam 4×10 builds a 38 ms impulse from a two-by-two speaker array on 29 cm centers. The factory microphone sits 41 cm from the baffle, 5.5 cm left and 3.5 cm above center. The four arrivals are weighted by distance and off-axis angle and combine with short front reflections and opposite-polarity rear radiation. The resulting response retains the low E fundamental more strongly relative to the mids than Windrow and rolls off the upper range as the front arrivals interfere.

The two close Coil D1 placements use a modeled cardioid dynamic microphone 8.5 cm from Crossbeam’s baffle and point at the center of the upper-left speaker. The angled mic sits 4 cm inward from the speaker axis. The on-axis mic sits directly on that axis, perpendicular to the baffle. The model recalculates each driver’s arrival time and cardioid pickup and attenuates reflected paths by their extra travel distance. The close on-axis position picks up slightly more of the nearest speaker, changing the blend of arrivals around 1.4 and 2.4 kHz. Each position aligns the nearest direct arrival to sample zero. The worker prepares the new impulse for the same 128-sample convolver and latency-aligned crossfade used by the factory models and imported WAVs.

At 25 cm, the on-axis Coil D1 picks up more of the three neighboring drivers relative to the nearest one. Their shorter relative arrival delays change the cancellation around 1 kHz. The 25 cm edge position keeps the perpendicular aim and moves 10 cm outward from the upper-left speaker center. This changes the speaker angles and arrival times again, shifting the upper mids. Both responses share the same speaker and cabinet filters as the close placements.

Weft R1 sits 18 cm from the baffle and 4.5 cm inward from the upper-left speaker's axis, aimed at that speaker. Its figure-eight pattern uses the signed cosine of the arrival angle. An image-source path for each speaker models reflection off a fixed boundary 55 cm behind the ribbon, reaching its rear lobe with reversed polarity about 3.2 ms after the nearest direct arrival. A 4.5 kHz one-pole filter approximates the ribbon's high-frequency damping. The rendering uses the same cabinet alignment and convolution as Coil D1.

Folio C1 sits 18 cm from the baffle and 5.1 cm inward from the upper-right speaker's axis. It aims at that speaker with a cardioid pattern. Two weighted arrivals approximate the travel-time spread across a 22 mm diaphragm for each incident angle. A damped headbasket resonance centered at 6.3 kHz for standard audio rates adds presence. The model bounds the resonance below Nyquist at lower rates. The nearest direct arrival stays aligned with the other cabinet responses.

Room 41 is a fixed omnidirectional mic 1.10 m from Crossbeam's baffle, 10 cm left of center and 21 cm above the driver midpoint. The 58 ms impulse combines four direct arrivals with reflections from the six surfaces of a 4.2 × 4.8 × 2.65 m room. The image-source paths include single reflections and two reflections on perpendicular surfaces. Distance, speaker direction and boundary losses set each arrival's level. The open back reverses the polarity of paths starting behind the baffle. The closest direct arrival is aligned to sample zero, preserving the relative timing of the reflections and the cabinet's existing latency.

All eight factory cabinets share the close- and room-mic renderers. Each cabinet supplies its speaker count, spacing, cone size, baffle arrivals, enclosure damping, and rear radiation. The model uses relative arrival delays, pickup angle, and an approximation of the path spread across the cone. The room model uses image sources and suppresses rear speaker radiation from sealed boxes. Each cabinet retains its original factory response. The angled and centered positions are discrete acoustic models. The editor snaps to one of them on drag release.

Every factory cabinet can convolve a second mic in parallel in the same slot. Both mic impulses begin on the same partition boundary and their histories continue at either blend endpoint. The linear blend uses a 15 ms smoothing time constant and precedes the shared low- and high-cut filters. Changing mic selection prepares both responses on the asset worker and crossfades them inside the cabinet. Both mic paths share the active cabinet partition length.

The polarity switch multiplies the second mic path by a signed gain before the blend. A 5 ms smoothing time constant moves that gain between +1 and −1 during playback. The first mic keeps its blend weight, and the convolver histories keep running through the transition.

Mic Delay applies a relative offset to the convolved mic paths before polarity and blending. Positive values delay the second path, and negative values delay the first. Zero passes both convolver outputs directly. Each path retains its history while the pair is loaded. The sub-sample tap uses linear interpolation below one sample and cubic interpolation for longer delays. Live offset changes crossfade between taps over 10 ms. Both microphones share the transition, which applies the latest queued target after the active transition finishes. The offset preserves the latency reported for the selected convolution mode.

Each cabinet slot applies its output level after convolution, mic blending, and the cut filters. Both stereo channels share a gain smoothed with a 10 ms time constant. The cabinet bypass uses the latency-aligned dry signal at its original level.

Cabinet pan follows the slot's output gain. In stereo, it interpolates from the centered stereo pair to the average of its two channels on the selected side. Hard pan sends the full average to that side. The pan parameter uses a 10 ms smoothing time constant. Mono outputs use the centered path, and the existing dry bypass and split compensation apply at every pan setting.

The NAM adapter loads supported mono LSTM and classic mono WaveNet configurations at the capture sample rate. Each audio channel has independent inference state, and Capture input and output apply external gain trims. A small build-time adaptation keeps LSTM's recurrent Eigen calculations in preallocated storage. WaveNet uses NAM Core's preallocated convolution and skip buffers, sized for the rack's one-frame calls. The same parser validates the NAM Library and direct loads, including layer and skip dimensions, receptive field, and the exact number of weights before Core consumes them. Models and IRs are prepared and freed outside processing.

A2 Standard and Nano use NAM Core's fixed-topology inference engine. For an A2 container, Cyfrin checks each submodel's rate, dimensions, and weights, then prepares the largest model by default or the requested Nano model. The container supplies the capture's display and calibration metadata. Both channels use their own prewarmed A2 histories. Changing size uses the existing prepared-asset crossfade because the two models share a sample rate and conversion latency. Rig state stores the choice per amp slot. The recorder uses the same asset event path for size changes that it uses for capture file changes.

When the two rates differ, the adapter uses windowed-sinc FIR interpolation before inference and after it. Both filters share one time origin, use a cutoff below the lower Nyquist rate, and keep a fixed, integer delay in host samples. Filter tables and histories are allocated when the model loads. The engine includes this delay in the amp bypass, gate key alignment, split compensation, host latency, and offline renders. Replacing a model at equal latency uses the existing asset crossfade. A latency change swaps the model and alignment together with callbacks excluded, then fills the delay lines before fading the processed rig back in.

The rack identifies upstream cabinet-inclusive NAM captures from explicit file metadata. An enabled capture affects downstream cabinets on its signal path. An amplifier before the split feeds both branches. After the join, both incoming paths must have a combined capture to bypass a common cabinet. The engine keeps the bypass signal latency-aligned and smooths the change with an 8 ms time constant. A cabinet can opt out of automatic bypass independently of its normal enable switch.

NAM calibration reads optional numeric `input_level_dbu` and `output_level_dbu` metadata. The input correction is the playback source reference minus the capture input reference. The output correction is the capture output reference minus the target output reference. These offsets add to the existing capture trims and use their gain smoothers. The switches and reference levels are independent per amp slot, and each voice uses its own metadata during model crossfades. [Reference NAM gain calculations](https://github.com/sdatkinson/NeuralAmpModelerPlugin/blob/main/NeuralAmpModeler/NeuralAmpModeler.cpp)

The capture check expects the 190-second mono NAM v3 signal and a response of the same length at 48 kHz. It looks within ±125 ms of each sync pulse. It estimates DC and noise from the preceding quiet interval and locates the first sample excursion above the detection threshold. If both response offsets agree within eight samples, the earlier onset is reported. A separate timing check verifies that the reference has identical opening and closing validation audio, then compares an energetic quarter-second window from both returned passages using normalized correlation. It flags a relative shift over eight samples or an ambiguous match. This comparison measures timing across the take between the sampled passages. A warning flags return samples at 0.999 full scale or higher. The standalone export writes 24-bit PCM. [NAM v3 pulse positions](https://github.com/sdatkinson/neural-amp-modeler/blob/main/nam/train/core.py#L281-L300) · [Verification](TESTING.md#nam-capture-preparation)

The return check selects a strong three-second excerpt from the opening v3 guitar passage, applies 10 ms fades, and adds half a second of silence on each side. It measures RMS before and during the excerpt, omitting the first 125 ms of the quiet interval and 125 ms at each excerpt boundary. It flags a low return if the active RMS is below −80 dBFS or less than twice the quiet RMS, and flags any return sample whose magnitude reaches 0.999 full scale. These readings check levels. Sync and timing are measured separately on the full take. [Return check](src/features/neural-modeling/NamReampCheck.cpp)

The local trainer fits a mono, one-layer LSTM with 16 hidden units from 10 to 181 seconds of the v3 pair. The first and last nine seconds carry the same validation phrase, so both are excluded from fitting. After training, Cyfrin uses the native player at 48 kHz with unity trims and calibration off. It discards the initial settling interval, compensates the player's fixed delay, applies the measured WAV offset, and reports the sum of squared sample errors divided by the recorded signal energy. The trainer uses the held-out passage for checkpoint selection, so the score measures validation fit on that passage. [Native evaluator](src/features/neural-modeling/NamTrainingEvaluation.cpp) · [NAM training verification](TESTING.md#local-nam-training)

Training and saved-model auditions retain the raw sample pairs used for scoring. The saved-model path uses native NAM rate conversion when needed and compensates its additional delay in 48 kHz samples before scoring the closing passage. Both paths resample the mono clips to the monitor clock and apply the comparison loudness match and −1 dBFS sample-peak ceiling to playback copies. Changing sides preserves the sample position. [Audition preparation](src/features/neural-modeling/NamTraining.cpp) · [Monitor playback](src/features/analyzer/ToneComparisonPlayback.cpp)

The tone generator is a local deterministic keyword mapper with bounded values. It builds on the four factory presets.

## Backing-track time stretch

Keep pitch aligns overlapping stereo waveform segments on the file read-ahead thread. Each 32 ms hop is placed on the requested source timeline. A normalized stereo correlation search aligns the overlap within 16 ms of that position, and a raised-cosine fade joins the matched waveforms. Both channels use the same offset.

The player applies the semitone ratio through resampling alongside device sample-rate conversion. The stretch stage uses the requested speed divided by the pitch multiplier to account for the tempo change introduced by resampling. The stretched loop uses an integer output length mapped to the original source loop length. Seeks reset the overlap history at the cue, and count-in uses the same prepared stream as manual playback. With speed at 100% and transposition at zero, the player sends the file directly to read-ahead.

## Noise control

Hush and Stillwire retain their existing response and parameter IDs. The new processors each have two independent rack slots. The built-in factory rigs use calibrated starting points that can be adjusted for the guitar and interface level. [Specification](docs/NOISE_CONTROL_IMPLEMENTATION_GUIDE.md) · [Verification](TESTING.md#noise-control-verification)

| Device | Detector and gain behavior |
| --- | --- |
| Silent Core | Stereo peak detector and separate opening and closing thresholds. Hold counts consecutive samples below the closing threshold. The gain moves between unity and the selected attenuation. |
| Iron Gate | Fast peak detector with a 3 ms detector decay, adjustable sensitivity and detector cuts. Short defaults expose the spacing between fast notes. |
| Velvet Gate | Stereo envelope and a continuous soft-knee downward expansion curve. Hysteresis and hold keep gain open through short gaps. The ratio decreases from 3.25:1 to 1:1 as Softness increases. |
| Adaptive Silence | Stereo RMS floor estimate and peak gate detector. Automatic tracking excludes open gates, held notes and digital silence, and can rise at most 6 dB above the last learned baseline. Manual Learn measures the quiet input, Freeze holds the estimate, and Manual uses the fixed threshold. |
| Precision Gate | Peak or RMS detector with adjustable averaging and detector cuts. Linked mode follows the stronger channel. Independent mode processes each channel separately. Local, dry, split, and external keys control the same gain stages. |
| Signal Guardian | Uses the same aligned key routes, with its own trim and threshold. The default is the dry guitar key, so noisy downstream amplification cannot trigger the gate by itself. |
| Quiet Spectrum | Four time-domain bands split at 150 Hz, 750 Hz, and 3.5 kHz. Per-band noise estimates drive a bounded Wiener-inspired attenuation. Transient protection opens bands on sudden attacks, and Artifact Control couples adjacent band gains. Mix blends the effect with its input. |
| Breakline | Separate downward expander. Ratio 1:1 and Range 0 dB both yield unity. Knee defaults to the previous fixed 6 dB width. |

Thresholds use dBFS. Closing threshold equals opening threshold minus hysteresis. The detector filters affect the key only. At Range 0 dB the gate applies unity gain. Attack and Release are one-pole time constants, so each reaches 63.2% of a fixed target change after the stated time. Hold is a sample count recomputed from the sample rate. The detector's own averaging and decay precede these gain timings. Velvet Gate and Breakline compute positive reduction from the distance below threshold, multiply the soft-knee distance by the ratio minus one, then limit it to Range. Knee 0 uses a hard breakpoint. The gain itself remains smoothed.

The gate family and Quiet Spectrum add zero frames in their default configurations. Precision Gate can delay its audio and effect bypass by 3 ms while detecting the undelayed key. The engine counts the rounded sample delay in host reporting, branch compensation, global bypass, and offline rendering. Sources that lack a valid routing tap fall back to local detection. Signal Guardian and Precision Gate read the input of the existing split only when their stage follows that point. The plugin's optional mono or stereo Gate Key bus supplies the external key. The standalone's second audio-interface channel retains its existing purpose. [DSP source](src/features/effects/dynamics) · [Key alignment](src/core/audio/Engine.cpp)

Learning uses bounded state per instance. The controls and routing are stored in presets. A fresh DSP instance starts from its own initial estimate. Noise profiles are measured in memory and can be frozen for the current session. Quiet Spectrum cannot separate noise that overlaps the guitar inside the same band.

## Project recording alignment

The project clock is an integer sample-frame position at the standalone device rate. The Recorder copies raw input and wet rig output before arrangement playback enters the output bus. It commits an overdub block after the corresponding arrangement frames are available. The wet clip skips the reported starting DSP latency in its source range. The signed recording offset adjusts timeline placement independently of that latency. The original WAVs retain their capture timing for alternate edits and reamping. [Project signal flow and mixer behavior](docs/RECORDING_PROJECTS.md#sample-placement-and-mixer)


The project mixer calculates a mono track's pan coefficients as cosine and sine over a quarter circle. Stereo clips use balance and attenuate only the opposite side. The worker preserves those separate mono and stereo contributions after clip gain and fades. The callback interpolates the per-channel coefficients over 10 ms and measures RMS as the square root of mean squared samples. The peak display uses a 250 ms decay constant and flags a sample reaching 0 dBFS for one second. Mixdown uses the same pan and solo rules. [Project mixer](docs/RECORDING_PROJECTS.md#sample-placement-and-mixer)
