# DSP design

The stereo processor uses single-precision samples and limits imported data before preparation. Mono input is expanded to independent stereo processing channels. Gains, blends and effect bypasses are smoothed. Invalid buffer samples are zeroed. Output protection uses a zero-lookahead soft ceiling.

| Module | Implementation |
| --- | --- |
| Hush | Stereo peak detector with an envelope, smooth threshold and release-controlled gain |
| Relay | Stereo-linked VCA compressor with configurable threshold, ratio, attack, release and makeup |
| Ember | Frequency-dependent asymmetric saturation with fixed 4× interpolation and decimation |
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

The factory cabinet IR models a voiced speaker with filtered direct response and synthetic reflections. The FIR export is supplied for comparisons. Import accepts mono or stereo WAV and averages stereo channels for a common cabinet response. Windowed-sinc resampling and a gain bound precede convolution preparation.

The rack reports 280 samples, which covers two 128-sample cabinets and four 6-sample amplifier and Ember stages. Parallel branches align to the longer path and pad the join to preserve that total. Tidelight has a 14 ms center delay with up to 8 ms of sweep in its wet path. Its blend leaves the dry timing and reported latency unchanged. Routing changes fade through the aligned dry path.

The delay pedals, Stillroom, Silverline, Twangline, Glasshouse, Highvault, Nightbloom, Prismveil, Backwash, and Stonefield support spillover. Pedal bypass fades the input send to zero and the dry path up to unity over the existing smoothed transition. The wet return stays at its Mix level as the tail decays. Removing the pedal clears filter history and invalidates stored samples at the silent point of the routing crossfade. The cleared histories read as silence as the buffers fill again. Other effects use the rack's regular bypass fade.

Slipstream sweeps its wet delay between 0.5 and 5.5 ms at full depth. Cubic interpolation has an absolute weight sum of at most 1.25. The low-pass filter and ±70% feedback keep the loop gain below one. Sundrift sweeps the cutoff of its four all-pass stages around 620 Hz by up to two octaves in either direction. The normalized lattice limits energy gain as the coefficients move, and a one-sample return carries the ±65% feedback. The modulation pedals use the same smoothed stereo oscillator implementation with separate state per instance.

At full Depth, Lumenfall's gain spans zero to unity. Its Shape control blends continuously between three envelopes, and Width offsets the modulation phases by up to 180° across the two channels. At zero Depth the stage passes audio at unity gain.

Splitbeam uses a prewarped, topology-preserving low-pass filter. Subtracting its low-band output from the input produces the complementary high band. The two gain envelopes move in opposite phases, with a smoothed crossover adjustable from 180 Hz to 1.8 kHz.

Parallax outputs the modulated taps at full wet. At full Depth it sweeps between 1.5 and 6.5 ms, and a faster sweep produces a larger pitch deviation. The moving tap time is part of the effect. The rack still reports 280 samples.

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

Lark 1×10 builds a 28 ms impulse from one direct arrival, two short front reflections, and two delayed paths from the partially covered rear. The rear paths are low-passed at 1.7 kHz and combine with opposite polarity. With an 87 Hz coupling filter, Lark retains more of the low E fundamental relative to the midrange than Kindling and more energy around 1 kHz relative to 700 Hz than Bramble. Factory models and imported mono WAV IRs use the same 128-sample convolver and latency-aligned cabinet crossfade.

The NAM adapter loads supported mono LSTM configurations at the capture sample rate. It sends each audio channel through an independent recurrent state. Capture input and output are external gain trims. A small build-time adaptation keeps recurrent Eigen calculations in preallocated storage. Models and IRs are prepared and freed outside processing.

The tone generator is a local deterministic keyword mapper with bounded values. It builds on the four factory presets.
