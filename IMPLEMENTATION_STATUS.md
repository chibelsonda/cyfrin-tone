# Implementation status

The [feature tracker](docs/FEATURE_STATUS.md) records what is implemented, what remains, and current verification blockers. The checks below include results from earlier milestones.

## Current studio

The editor places the selected device, cabinet and signal chain between the preset library and Gear browser. The full-width footer shows input and output levels. Fifteen studio presets pair circuit amps with the Foundry cabinet. Alder Direct and Trestle Direct bypass the cabinet for full-range output. Trestle 8×10 pairs Trestle with Bedrock, Fieldnote Open Back pairs Fieldnote with Bramble, Rookwell Closed Back pairs Rookwell with Anvil, and Sterling Twin Ten pairs Sterling with Windrow. Fieldnote Practice pairs Fieldnote with Kindling, Harbor Single Ten pairs Harbor with Lark, and Juniper Four Ten pairs Juniper with Crossbeam. Ember is available in the focused rig. Hardware knobs, numeric controls and cabinet filters use the same parameter state for standalone and plug-in builds.

| Area | State | Evidence or remaining gate |
| --- | --- | --- |
| Linux standalone, VST3 and LV2 | Built | GCC 13.3/JUCE 8.0.12 on Ubuntu 24.04 x64 |
| Studio hardware controls | Tested | All 57 pedals use straight-on Blender renders with cables in the main hardware view and cable-free thumbnails in Gear. The assets and projected control coordinates passed validation. |
| Serial chain editing | Tested | 59 built-in modules support insertion, removal, replacement, reordering and routing undo and redo. The Gear browser and the insert and replace menus group modules by type. |
| Duplicate pedal instances | Tested | Each of the 57 pedals has one independent copy. REAPER saved and reopened Ember 2 with its own Gain automation. Version 1 and 2 test sessions migrated with their original routing and parameter values. |
| Parallel chain editing | Tested | Two stereo branches with dry paths, an automatable blend and a fixed 280-sample latency. Impulse tests cover unequal branch latencies, independent echoes and live routing edits. |
| Vintage clean amplifier | Tested | Harbor 40 has an oversampled circuit and a Headroom control for power-stage breakup. Its clean preset uses the Foundry cabinet. |
| Black-panel clean amplifier | Tested | Sterling 65 has an oversampled clean circuit, a fixed mid scoop, a Bright selector and a factory preset. Each amp slot supports independent model selection. |
| Tweed amplifier | Tested | Fieldnote 25 has an oversampled tweed circuit and an automatable Bias control. The Fieldnote Breakup preset pairs it with the Foundry cabinet. |
| Modern high-gain amplifier | Tested | Ironwake 100 uses cascaded preamp clipping, a Tight switch, and power-stage Resonance. Standalone controls and REAPER automation passed. |
| British Class A amplifier | Tested | Crownline 30 has an asymmetric power stage, a switchable Chime boost, and a Cut control built around a wave digital RC filter. Standalone controls and REAPER automation passed. |
| British vintage crunch amplifier | Tested | Rookwell 45 blends independent Normal and Bright preamp paths and has a physical Boost switch. Standalone controls and REAPER automation passed. |
| British classic rock amplifier | Tested | Northwick 80 combines a mid-forward circuit with a Lead toggle, low-band power-stage Damping, and a valve window linked to Power. |
| British hot-rodded lead amplifier | Tested | Loxley 90 adds a 950 Hz Focus control and a switchable third gain stage with Cascade. The Loxley Lead preset pairs it with Foundry. |
| Boutique blues amplifier | Tested | Juniper 35 models attack-dependent cathode bias. Bloom scales that response and Fat pushes the low mids before clipping. |
| Boutique melodic lead amplifier | Tested | Orison 55 has preamp sustain compression and a Silk switch that softens high frequencies between clipping stages. |
| Modern progressive metal amplifier | Tested | Strata 120 clips the lower and upper bands independently. Low Drive adjusts bass saturation and Contour scoops the low mids after the power stage. |
| Jazz clean amplifier | Tested | Marlow 80 uses a high-headroom solid-state circuit with adjustable Warmth and a 6 dB input Pad. |
| Acoustic preamplifier | Tested | Alder DI offers a high-headroom pickup input and a switchable 75–800 Hz notch. Alder Direct bypasses the guitar cabinet. |
| Bass amplifier | Tested | Trestle 300 offers parallel Drive Blend and a switchable 47 Hz Deep boost. Bass probes verify low-B and low-E retention. |
| Amp playing response | DSP tested | All fifteen amps passed dynamics, chord, pitch, sustain, and stereo checks at 44.1, 48, and 96 kHz. Recorded DI renders are available for human listening. |
| Amp hardware switches | Tested | Each Power toggle controls the bypass state of its amp slot. Sterling, Ironwake, Crownline, Rookwell, Northwick, Loxley, Juniper, Orison, Strata, Marlow, Alder, and Trestle also have physical voicing switches. |
| Cabinet browser | Tested | Gear and the IR menu select Foundry 4×12, Bedrock 8×10, Bramble 1×12, Anvil 2×12, Windrow 2×10, Kindling 1×8, Lark 1×10, or Crossbeam 4×10. Each cabinet slot recalls a built-in model or a custom WAV independently. |
| Cabinet microphone | Tested | Every factory cabinet has its original factory response, four modeled Coil D1 placements, and two placements each for Weft R1, Folio C1, and Room 41. Each cabinet slot recalls its mic pair independently. |
| Cabinet mic positioning | Tested | Drag any selected mic sideways and release to crossfade to the nearest modeled position. Coil D1 also has a Distance menu. Imported WAVs use their embedded response. |
| Dual microphone blending | Tested | Each factory cabinet slot can blend two modeled microphones with a smoothed, automatable control. The placements and balance recall independently per slot. |
| Cabinet mic polarity | Tested | Each factory cabinet slot can invert its second mic with a smoothed toggle. Polarity recalls and automates independently per slot. |
| Cabinet mic delay alignment | Tested | Each factory cabinet mic pair has an automatable ±5 ms relative offset with sub-sample taps and a short crossfade. The first arrivals coincide at zero. |
| Cabinet output levels | Tested | Both cabinet slots have independent, smoothed output levels for factory models and imported WAVs. The controls recall with the rig and automate independently. |
| Stereo cabinet routing | Tested | Both cabinet slots have independent, automatable stereo pan. Panning opposite ways in parallel places the cabinets on separate outputs. Mono uses the centered cabinet path. |
| Cabinet convolution modes | Tested | A rig-wide setting selects Standard, Low Latency, or Extended IR. Dry bypass and parallel branches match the selected host-reported latency. |
| Combined NAM cabinet handling | Tested | Enabled captures with explicit cabinet metadata bypass downstream cabinet processing on their path. Each cabinet slot can override the automatic behavior. |
| Local NAM library | Tested | Standalone and plug-ins browse local copies of compatible captures with metadata search, categories, persistent favorites, and sample-rate status. Either amp slot can load a capture from the library. |
| NAM capture calibration | Tested | Both amp slots support independent input and output reference levels, opt-in correction from capture metadata, and manual trims. The settings save with the rig and can be automated. |
| Dual amps and cabinets | Tested | Both branches can contain an independent amp and cabinet. Tests verify separate IRs, cabinet replacement, the second amp's NAM capture and its output trim, and sample-aligned blending. |
| Stereo chorus | Tested | Tidelight exposes Rate, Depth, Width and Mix. Tests cover its fixed tap, stereo phase, smoothed automation and independent instances from 22.05 to 192 kHz. |
| Stereo flanger | Tested | Slipstream exposes Rate, Depth, signed Feedback, Width and Mix. Tests cover comb filtering, channel isolation and bounded feedback during live changes. |
| Four-stage phaser | Tested | Sundrift exposes Rate, Depth, signed Feedback, Width and Mix. Tests cover both notches, wet-only levels, stereo separation and feedback decay during live changes. |
| Stereo tremolo | Tested | Lumenfall exposes Rate, Depth, Shape and Width. Tests cover the pulse timing, waveforms, stereo phase and live automation. |
| Harmonic tremolo | Tested | Splitbeam exposes Rate, Depth, Crossover and Width. Tests cover alternating bands, crossover accuracy, stereo recombination and parameter smoothing. |
| Stereo vibrato | Tested | Parallax exposes Rate, Depth and Width. Tests cover measured pitch excursion, three tap positions, channel isolation and smoothed automation. |
| Rotary speaker | Tested | Turntide exposes Rate, Depth, Width and Mix. Tests measure separate horn and drum speeds, stereo movement, and smoothed speed and width changes. |
| Optical vibe | Tested | Aureole exposes Rate, Depth, Width and a Chorus/Vibrato selector. Tests cover uneven notch spacing, stereo motion, and smooth mode changes. |
| Stereo auto-pan | Tested | Meridian exposes Rate, Depth and Shape. Tests cover equal-power gain, three shape landmarks, fixed rack latency and smoothed control changes. |
| Bucket-brigade delay | Tested | Driftwood exposes Time, Feedback, Mod, Mix, and tempo sync. Tests cover all subdivisions, progressive darkening, bounded feedback, and crossfaded time changes. |
| Tape echo | Tested | Windlass exposes Time, Feedback, Wow, Flutter, Drive, Mix, and tempo sync. Tests cover playback filtering, saturation, independent modulation, smooth time changes, and per-slot timing. |
| Ping-pong delay | Tested | Crosswind exposes Time, Feedback, Start, Mix, and tempo sync. Tests cover alternating repeats, both starting sides, and independent timing and starting sides on two branches. |
| Reverse delay | Tested | Undertow exposes Time, Feedback, Tone, Mix, and tempo sync. Tests verify backward sample order, seamless overlap for steady signals, stereo separation, and independent window lengths on the two branches. |
| Multi-tap delay | Tested | Waypoint exposes Time, Feedback, Spread, Mix, and tempo sync. Tests verify all four tap positions, stereo separation, pattern regeneration, and smooth time changes. |
| Ducking delay | Tested | Breakwater exposes Time, Feedback, Duck, Release, Mix, and tempo sync. Tests verify matched stereo attenuation, release timing, unchanged feedback history, and the longest synced tap. |
| Modulated delay | Tested | Moonwake exposes Time, Feedback, Rate, Depth, Mix, and tempo sync. Tests verify opposing stereo sweeps, the longest synced tap at full depth, and smooth changes at full feedback. |
| Shimmer delay | Tested | Starfall exposes Time, Feedback, Shimmer, Mix, and tempo sync. Tests verify octave-up pitch, stereo separation, the unshifted synced tap at 0% Shimmer, and smooth changes at full feedback. |
| Room reverb | Tested | Stillroom exposes ten controls for early-reflection timing, decay, damping, diffusion, modulation, output filtering, width, and mix. Tests measure reflection timing, decay, width, filtering, and automation. |
| Plate reverb | Tested | Silverline exposes ten controls with a 0.40–5.00 second decay. Tests measure wet onset, decay, high-frequency damping, stereo width, and automation. |
| Spring reverb | Tested | Twangline exposes ten controls with a 0.30–3.50 second decay. Tests measure pickup timing, dispersion, decay, stereo width, and automation. |
| Chamber reverb | Tested | Glasshouse exposes ten controls for a modeled chamber with a 0.35–4.50 second decay. Tests measure the first reflections at both microphones, decay, stereo width, and automation. |
| Cathedral reverb | Tested | Highvault exposes ten controls including a 0.60–9.00 second decay. Tests measure reflection timing at both virtual microphones, a multi-second tail, stereo width, and automation. |
| Ambient reverb | Tested | Nightbloom exposes ten controls including a 0.90–14.00 second decay. Tests measure the delayed buildup, long-tail energy, stereo width, and smooth control changes. |
| Shimmer reverb | Tested | Prismveil has eleven controls including a dedicated Shimmer knob. Tests measure the original pitch and the first two added octaves, live automation, and bypass spillover. |
| Reverse reverb | Tested | Backwash has eleven controls including a 120–1600 ms Length knob. Tests measure the backward buildup, stereo width, automation and bypass spillover. |
| Convolution reverb | Tested | Stonefield uses a built-in modeled chamber or a per-slot mono or stereo WAV up to two seconds. Tests cover impulse timing, channel separation, pre-delay, decay, resampling and spillover. |
| Five-band graphic EQ | Tested | Terrace has five ±12 dB faders and a response plot. Tests measure band gain and automation from 22.05 to 192 kHz, and REAPER recalls each instance independently. |
| Ten-band graphic EQ | Tested | Ridgeline has ten octave-spaced ±12 dB faders and a live response plot. DSP tests cover gain and sample-rate changes, the standalone verifies disabled-band recall at 32 kHz, and REAPER restores the duplicate's automation. |
| Parametric EQ | Tested | Vector has independent Frequency, Gain and Q controls and a live response plot. Measured impulse responses match the plot at 22.05–192 kHz. |
| High-pass filter | Tested | Airlock has a 20 Hz–2 kHz cutoff, 12 and 24 dB/octave Butterworth slopes, and a live response curve. Tests measure both slopes, cutoff automation and independent project recall. |
| Low-pass filter | Tested | Dusk has a 120 Hz–10 kHz cutoff, 12 and 24 dB/octave Butterworth slopes, and a live response curve. Tests measure both slopes and verify hardware interaction, independent project recall and version 34 state migration. |
| Wah pedal | Tested | Cinder sweeps a resonant band-pass from 350 Hz to 2.2 kHz. DSP and standalone tests verify the treadle and live response. REAPER recalls independent automation and migrates version 35 projects. |
| Volume pedal | Tested | Headland applies a smoothed stereo audio taper from mute to unity. Both slots support independent treadle automation, effect-preset recall, and standalone MIDI expression. Tests cover version 82 migration. |
| Downward expander | Tested | Breakline has a soft knee, stereo-linked detection, adjustable attenuation range, and independent attack and release. Tests cover the gain curve, timing, gain-reduction meters, duplicate slots, and version 83 preset migration. |
| Peak limiter | Tested | Stonewall limits stereo sample peaks with Drive, Ceiling, and Release. Tests cover the peak ceiling, release timing, duplicate slots and meters, effect preset recall, and version 84 state migration. |
| Auto-wah | Tested | Glint opens a resonant filter in response to picking level. Four pedal knobs set sensitivity, range, attack and release. The live plot follows the active sweep. |
| Envelope filter | Tested | Kestrel offers low-pass, band-pass, and high-pass modes with adjustable resonance and a bidirectional sweep. Standalone and audio tests verify the live cutoff, and REAPER recalls both copies independently. |
| Resonant filter | Tested | Aperture offers four filter modes, adjustable resonance, and dry/wet mix. Tests verify the filter response, notch depth, and independent mode automation. |
| Acoustic simulator | Tested | Larkspur gives recorded electric-guitar DI two modeled body voicings with adjustable Body, Air, and Mix. Measured response matches the plot, and each instance supports independent automation. |
| Transparent overdrive | Tested | Lucent preserves quiet transients at neutral settings and compresses louder notes with adjustable Drive, Treble, Blend, and Level. Each instance has independent controls. |
| Blues overdrive | Tested | Briar follows picking strength with envelope-dependent drive and asymmetric soft clipping. Body, Tone, and Level act at separate points in the signal path. |
| Mid-boost overdrive | Tested | Keystone sweeps the boosted mids from 450 to 1,600 Hz. Drive saturates the added mid band, and the two instances retain independent Focus and Level settings. |
| British distortion | Tested | Redcrest combines a biased preamp and a harder diode stage. Tight cuts low frequencies before clipping, and Tone filters the resulting treble. |
| Classic hard-clipping distortion | Tested | Rivet has a linear region below the clipping threshold, adjustable asymmetry, and a post-clipping low-pass. Both instances retain independent settings. |
| Modern high-gain distortion | Tested | Gravemark limits the bass separately from upper-band saturation. Tight, Contour, and Presence adjust the measured low-end intermodulation, midrange, and treble response. |
| Metal distortion | Tested | Slagline filters bass before clipping and sweeps a midrange cut from 300 to 1,800 Hz at depths up to 18 dB. Two instances retain independent controls and automation. |
| Silicon fuzz | Tested | Quill models signal-dependent bias recovery and an adjustable conduction cutoff. Its Bias control changes the note decay from sustained fuzz to gated breakup. |
| Germanium-style fuzz | Tested | Patina passes quieter notes through a smooth transfer and changes the harmonic balance with modeled temperature. Sustained playing shifts the bias gradually. |
| Octave fuzz | Tested | Halation blends a symmetric fuzz voice with a full-wave upper-octave path. Tests measure the octave on single notes and the rectifier products from two notes. |
| Tube saturation | Tested | Filament uses a loaded triode curve and a recovering supply. Bench tests measure the Bias harmonics, compression from Sag, and recovery after a loud note. |
| Tape saturation | Tested | Oxide adds magnetic saturation with per-channel memory. Bench tests measure compression, head bump, playback loss, and the effect of prior polarity on a quiet note. |
| Clean-to-crunch drive | Tested | Daybreak keeps soft notes clean and rounds off harder attacks. Headroom changes the clipping onset while preserving clean gain. |
| Optical compressor | Tested | Phosphor uses stereo-linked optical gain reduction with fast and slow recovery, parallel Mix, and independent live metering for both slots. |
| FET-style compressor | Tested | Latch uses a stereo-linked feedback detector and a nonlinear shunt gain stage. Attack, Release, Ratio, and both rack meters are covered by tests. |
| Guitar sustainer | Tested | Longleaf lifts the tail of a note with adjustable onset and noise floor. Tests verify decay extension, unity on hard picks, and independent boost meters. |
| Tail spillover | Tested | The nine delays, Stillroom, Silverline, Twangline, Glasshouse, Highvault, Nightbloom, Prismveil, Backwash, and Stonefield retain their tails on pedal bypass and clear their history when removed. A standalone JACK loopback captured both behaviors with Crosswind. |
| Individual effect presets | Tested | All 59 module types round-trip their settings, including circuit model selection for the amp. The Linux standalone copied and pasted Ember controls, rejected their use on Vesper 50, and saved and loaded `.cyfrinfx` files while preserving Ember bypass. |
| Shared real-time engine | Tested | 44.1/48/88.2/96 kHz, changing block sizes, latency-aligned bypass, finite stereo output and meters |
| Standalone virtual I/O | Tested | At 48 kHz, five minutes of playback with amp and pedal Gain sweeps across 128- and 256-frame buffers produced zero JACK xruns. A separate 60-second idle baseline at 128 frames recorded a single 128-frame gap. See [performance](PERFORMANCE.md). |
| Standalone recorder | Tested | Paired 24-bit DI and processed WAV capture, backing playback linked to record, pause, resume and stop, and waveform previews with selectable colors. The disk writer uses a bounded queue and preserves completed audio on a device change. |
| Saved-take browser | Tested | Asynchronous scan of the chosen folder, previews and audition of either stem, and access to the selected take’s files. The scan skips incomplete or mismatched WAV pairs. |
| Take export | Tested | Worker-based 16- or 24-bit WAV and FLAC export of either stem or both. Outputs retain sample rate and channel layout, and repeat exports get separate folders. |
| In-app reamping | Tested | Recorder renders saved DI to an aligned stereo 24-bit WAV with four seconds for tails. Reamped versions can be selected and auditioned alongside the original stems, and links are kept with the take. |
| Standalone backing tracks | Tested | MP3, WAV, AIFF, FLAC, and Ogg Vorbis import, waveform seeking, A/B looping, 50%–150% speed, optional pitch preservation, and transposition by up to 12 semitones in either direction. Recorder and Practice share the backing track and its settings. Audio streams through read-ahead and mixes after the guitar recording taps. |
| Practice metronome | Tested | Four-beat click, accented downbeat, shared standalone BPM and Tap, and an independent monitor level. Audio tests verify beat timing across variable callback sizes and isolation from both captured WAVs. |
| Recorder count-in | Tested | Optional one- or two-bar lead-in at the Practice tempo. Recorder and linked backing playback start at the same sample, and Stop cancels the lead-in without replacing the previous take. |
| Practice mix recording | Tested | Optional stereo 24-bit WAV of the processed guitar and backing monitor audio, captured before the click and aligned with the original guitar stems. Recorder can audition the mix from a saved take. |
| Editable Practice sessions | Tested | Save and open `.cyfrinpractice` files with the backing track reference, playhead, loop, speed, pitch options, and monitor levels. Reopening leaves playback paused and restores the backing settings in Practice and Recorder. |
| Relink Practice backing audio | Tested | Locate a moved or renamed backing file, restore its session settings, and save the new path. Missing, unreadable, and too-short replacements preserve the current session. |
| Standalone performance looper | Tested | Record, Play, Stop, and Clear for up to 30 seconds of stereo rig output. Includes bar quantization, tempo sync, playback level, overdub with undo and redo, stereo 24-bit WAV export, and opt-in MIDI footswitch control with MIDI Learn. |
| Practice chromatic tuner | Tested | Note, frequency, and cents from the dry input. Analysis runs on a worker and monitoring stays active. Tests cover harmonic guitar and bass tones, noise, and isolation from backing playback and click. |
| VST3 | Validated | Tracktion pluginval strictness level 5 passed on Linux. |
| Physical audio and sound quality | Pending | USB interfaces, physical round-trip measurement and human listening |
| Windows/macOS | Configured | Native builds, packages, signing and DAW tests require their corresponding environments |

## Staged for later UI work

The DSP library provides the custom cabinet IR loader and bounded mono LSTM NAM loader. The offline CLI can render the full legacy reference rig.

See the [feature tracker](docs/FEATURE_STATUS.md) for the current backlog and next milestone.
