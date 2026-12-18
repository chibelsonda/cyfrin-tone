# Testing

Run `ctest --preset core` for the portable suite and `ctest --preset desktop` for the NAM-enabled build. The suite checks FFT partition boundaries, latency-aligned bypass, mono/stereo behavior, meters, delay timing, cabinet replacement, WAV limits, bounded parameters and a generated LSTM capture. The factory rigs render at 44.1, 48, 88.2 and 96 kHz under changing buffer sizes. The AudioProcessor wrapper is exercised by pluginval.

The `dsp` target runs feature suites in `tests/dsp/effects`, `tests/dsp/cabinets`, `tests/dsp/amplifiers`, and `tests/dsp/core`. Put new cases with the feature they exercise and keep `DspTests.cpp` as the suite runner. [Suite entry points](tests/dsp/TestSuites.h)

Run `ctest --preset core -R '^amp-playing-response$' -V` to check the circuit amps independently of the cabinet and pedals. The suite exercises each model at 44.1, 48, and 96 kHz. It measures dynamic cleanup on a volume ramp, mute decay and open-note sustain, spectral differences between two pickup-like inputs, separate notes in a chord, and pitch during bends and vibrato. It also checks clipping, nonfinite output, and stereo isolation.

```sh
pluginval --strictness-level 5 --validate-in-process --validate \
  "build/desktop/CyfrinTone_artefacts/Release/VST3/Cyfrin Tone.vst3"
python3 tools/blender/validate_assets.py
```

Debug NAM builds enable Eigen's per-call allocation check during inference. The AddressSanitizer/UndefinedBehaviorSanitizer preset tests the portable build. On restricted environments where LeakSanitizer cannot inspect the process, run `ASAN_OPTIONS=detect_leaks=0 ctest --preset sanitized` and report that limitation.

## Recording alignment and hardware quality verification

The December 17, 2026 Linux Release build passed 17 portable tests and 48 desktop tests, including the NAM-enabled standalone processor. The desktop suite ran under an isolated X display. The Linux standalone, VST3 and LV2 targets built successfully.

### Capture and reamp

[Recording project tests](tests/recorder/RecordingProjectTests.cpp) compare the processed output with a live factory rig through the last accepted input frame. The two-rig test preserves both 2,048-frame clips. Loop recording includes the final partial pass. A timestamp fixture changes delay mid-block from 280 to 605 frames and back across a pause and a FIFO wrap. A stalled overdub discards its new samples while retaining earlier delayed output. A simulated device stop during finalization preserves every DI sample, zeroes only the missing processed suffix and checks the warning.

[Recorder tests](tests/recorder/RecorderTests.cpp) verify that a 30 BPM paired repeat survives six seconds after its source. The [reamp worker](src/features/recorder/TakeReamp.cpp) checks both channels at whole-second boundaries after four seconds of decay. Three seconds at or below −90 dBFS end the render. The 90-second cap bounds sustained or self-oscillating returns. Earlier four-second renders remain readable.

### Gain and hardware controls

The [gain audit](tools/audio-analysis/GainStageAudit.cpp) checked 16 amps and 16 drives. The table compares the previous 4× Redvale circuits with 8× at maximum Drive. Values show non-harmonic energy relative to total power in dBr for a 7,001 Hz sine at 0.25 peak. They include aliasing and other residue. Both stages retained the same reported latency.

| Stage | 44.1 kHz before → after | 48 kHz before → after | 96 kHz before → after |
| --- | ---: | ---: | ---: |
| Drive I | −23.64 → −32.82 | −26.55 → −29.79 | −30.06 → −42.79 |
| Drive II | −16.52 → −24.81 | −18.79 → −22.68 | −22.72 → −32.29 |

With protection bypassed, the hottest reference DI run at +6 dB input previously crossed full scale on three Alder samples. The 2 dB output trim reduced that peak from +0.06 to −1.94 dBFS. The reference and neck humbucker runs had zero full-scale samples across all 32 stages at −6, 0 and +6 dB input. A separate bridge stress recording peaked at −0.4 dBFS before trim. At unity input all stages stayed below full scale. Adding 6 dB with protection off drove Alder, Mid Boost and Clean Crunch above full scale. Repeating the stress audit with `--protected` produced zero full-scale samples and a maximum sample peak of −0.56 dBFS. The output ceiling cannot repair an overloaded interface input.

[Chorus tests](tests/dsp/effects/ChorusAndFlangerTests.cpp) check the 9.74 and 24.34 ms tap positions around 17.04 ms. [Compact panel tests](tests/presets/OversamplingRecallTests.cpp) check the knobs on all three Redvale pedals, Hi Peak and Wide, independent Wide recall in version 120 and the standard range in earlier rigs. [Asset validation](tools/blender/validate_assets.py) covers the Gear catalog and verified 128 entries, 548 rotary controls, 15 faders, three treadles and 40 toggles.

The local comparison used the 48 kHz reference DI and nine factory presets. A was built from `c0cfc65` and B from this checkout. All 18 stereo 24-bit clips measured −23 LUFS over the input phrase. These measurements prepare the listening comparison. Human listening and new physical reference captures remain open. Earlier Redvale reference results below describe the versions originally tested.

### Interface and timing

Linux reported the connected UMC204HD as two inputs and four outputs, 24 valid bits in 32-bit samples, with 44.1, 48, 88.2, 96, 176.4 and 192 kHz available. These are reported capabilities. No signal went through the physical interface during this check. A cabled line-level loopback, pickup gain and noise checks, and playback listening remain open. The [diagnostic readout](apps/standalone/AudioDeviceStatus.cpp) uses a valid measured round trip plus rig latency. The project offset applies only the hardware portion when selected.

Two Redvale Stacked Drive rigs ran in series on one callback thread at 48 kHz. Across 12,000 stereo blocks per buffer size the 99th-percentile processing times were 318, 638 and 1,151 μs at 64, 128 and 256 frames respectively. No block exceeded its deadline. This offline benchmark excludes the driver, UI, file writer and device conversion.

## macOS standalone launch

On December 15, 2026, the NAM-enabled Release standalone built with AppleClang 21 and Eigen 3.4.1 on Intel macOS 26.7.3. Launch Services opened the app bundle, and the bundled executable was still running after launch. The `tone-rig-ranking` test passed on the same build. [Standalone entry point](apps/standalone/Standalone.cpp) · [Rig ranking test](tests/analyzer/ToneRigRankingTests.cpp)

```sh
cmake --preset desktop -B build/mac-standalone
cmake --build build/mac-standalone --target CyfrinTone_Standalone cyfrin-tone-rig-ranking-tests
ctest --test-dir build/mac-standalone -R '^tone-rig-ranking$' --output-on-failure
open "build/mac-standalone/CyfrinTone_artefacts/Release/Standalone/Cyfrin Tone.app"
```

## Redvale Default and SLO Lead verification

Load **Redvale Default** in Factory to recall the dry Overdrive rig. The reference is the installed non-artist factory **Default**. In the fitted native preset, the repo DI and GuitarJam 001 had level-matched octave-band differences of 0.70 and 0.64 dB. Their raw RMS output differences were +0.37 and −0.23 dB. The complete native render peaked at −7.26 dBFS. [Factory presets](src/core/parameters/Preset.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

**Redvale SLO Lead** is the calibrated Redvale Lead factory rig under its reference name. Its factory identifier is `redvale-lead`. The render matched the previous Redvale Lead WAV sample for sample at 48 kHz. The earlier version 116 export imported successfully, and new exports of Default and SLO Lead restored their routes, the Overdrive channel, and SLO Lead's paired quarter-note timing in fresh processors. The macOS Standalone and VST3 builds succeeded, and the `dsp` suite passed.

## Redvale Lead verification

Load **Redvale SLO Lead** from Factory. Earlier exports use the name Redvale Lead. The signal chain contains Hush, Redvale 100, Redvale 4×12, Crosswind, and Silverline. The cabinet uses its factory mic mix. The synchronized delay repeats every quarter note. Export the rig as a `.ct` and import it into a fresh instance to check the native amp and cabinet selections and the effect order.

The local Soldano reference uses the non-artist SLO Lead preset's saved parameters, restored through the licensed VST3's host state. At 48 kHz, compare the complete presets on the same dry guitar passage and compare amp-only and cab-only renders to isolate differences. Use the impulse response for the cabinet and stepped tones at two input levels for the amp. The reference amp and cabinet have separate renders for comparison with the full rig.

On Intel macOS, the Standalone and VST3 Release builds succeeded. The `dsp` and `amp-playing-response` suites passed. The Redvale response test covers independent channel volume, Normal Bright and Crunch, and standby muting. A fresh processor imported the exported Redvale Lead rig, recalled its two time effects and cabinet, and restored a changed Normal gain from a second state export. Studio snapshots verified the interactive faceplate labels and the matching cabinet artwork. [Response test](tests/dsp/AmpResponseTests.cpp) · [Artwork inputs](docs/HARDWARE_ART_PROMPTS.md#redvale-hardware)

Retuning the Overdrive low mids reduced the 160–320 Hz excess on the repo DI from 5.73 to 2.18 dB at the amp output. The level-matched, reference-energy-weighted octave-band difference fell from 1.38 to 0.99 dB for the amp and from 1.97 to 0.99 dB for the full rig. On the last 3.8 seconds, reserved during the initial fit, the full-rig difference fell from 1.64 to 1.14 dB.

A second recording, GuitarJam clip 001, was held back until the filter was selected. At 48 kHz its full-rig difference fell from 3.04 to 1.46 dB. The two full-rig guitar renders had no full-scale samples and were 3.04 and 3.96 dB quieter than their respective references before level matching. During the Overdrive retune, the cabinet-only render and all four Normal switch combinations matched their previous renders sample for sample. [Overdrive implementation](src/features/amplifiers/RedvaleAmplifier.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

## Redvale Normal verification

Compare the isolated Normal channel with the cabinet, gate and effects bypassed. The 48 kHz calibration covers Clean and Crunch, each with Bright off and on, at 20%, 50% and 80% Normal gain. The reference's shared tone controls and Normal master are at noon. The native comparison uses 0 dB on the shared tone controls and −4 dB on the Normal master. The fit uses stepped tones from −60 to −14 dBFS peak. Check the result on the repo guitar DI and GuitarJam clip 001 at their original recorded levels and again with 14 dB of input attenuation. The circuit response test checks that a tenfold input increase at 220 Hz produces less output growth in Crunch than in Clean at noon gain. [Response test](tests/dsp/AmpResponseTests.cpp) · [Normal implementation](src/features/amplifiers/RedvaleAmplifier.cpp)

Across the 12 settings, the mean RMS error of tone fundamental levels fell from 5.49 to 1.35 dB. On the two guitar takes at their original levels, the mean level-matched, reference-energy-weighted octave-band differences fell from 2.21 to 0.54 dB and from 1.47 to 0.52 dB, respectively. With Bright off at noon gain, a 22 dB increase in the 220 Hz test tone produced a 20.82 dB increase in Clean and 5.57 dB in Crunch. The reference increased by 21.22 and 6.81 dB. Hard-input harmonic balance at 20% Clean gain still differs from the reference. The rendered Redvale Lead preset matched the previous build sample for sample. [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

## Redvale post-effects verification

At 48 kHz and 120 BPM, run an impulse through the isolated Crosswind and Silverline stages and through the licensed reference with the gate, cabinet, amp, and EQ bypassed. Use the bypassed impulse to measure each stage's dry level. Compare the wet echo levels at 500 ms intervals and the plate's late decay. Then render both full rigs on the repo DI and GuitarJam clip 001 at their native input levels and measure the output level before level matching. [Crosswind response test](tests/dsp/effects/DelayTests.cpp) · [Effect preset compatibility](tests/dsp/core/EffectPresetTests.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

The reference's first two echoes were within 0.02 dB of each other, with the next pair about 20 dB quieter. Crosswind's paired mode produced equal left and right echoes with a 20.07 dB drop to the next pair. The plate's estimated decay fell within 0.06 s of the 2.05 s reference. The time to reach half the plate's accumulated wet energy moved from 87 to 164 ms, compared with 159 ms in the reference. Its earliest reflections and upper-band decay still differ.

With both effects engaged, the two full-rig RMS level errors moved from −3.05 and −3.97 dB to +0.40 and −0.39 dB. The updated renders stayed below full scale. At unity output with the effects bypassed, the amp-and-cab render was sample-identical. The updated version 116 preset recalled paired repeats and the plate settings in a fresh processor. Version 115 restored ordinary repeats, and effect preset transfer retained the new switch on the duplicate delay slot.

## Redvale drive verification

Capture the isolated Drive I and Drive II references at 48 kHz with the amp, cabinet, and time effects bypassed. Use stepped tones from −65 to −10 dBFS peak for the fit, varying Drive, Tone, Level, and Drive II's Hi Peak setting. Check the two isolated pedals on both guitar recordings separately from the fit. The circuit test checks Hi Peak, Level at zero, and sample agreement between direct processing and the rack with both native overdrives in series. [Drive circuits](src/features/effects/drive/RedvaleDrive.cpp) · [DSP tests](tests/dsp/effects/FuzzAndSaturationTests.cpp)

Redvale Neck Crunch and Redvale Low Rhythm were fitted on the repo DI and GuitarJam 001 through the full rigs. The level-matched, reference-weighted octave-band differences were 0.41 and 0.67 dB for Neck Crunch and 0.37 and 0.49 dB for Low Rhythm. The corresponding output level errors before matching were +0.53, −0.65, +0.45, and −0.51 dB. The newly fitted rhythm rig uses a different amp gain and the factory cabinet blend to reproduce the measured response. Both rigs retain differences in the top octave.

Version 117 exports restored both presets in fresh processors. Effect presets retained the settings when transferred to a duplicate slot, including Hi Peak on Drive II. A version 116 Redvale Lead export recalled its original routing and paired delay. The current Redvale Lead factory render was sample-identical to the earlier post-effects verification render. [Factory rigs](src/core/parameters/Preset.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

## Redvale Stacked Drive and preamp effects verification

At 48 kHz and 120 BPM, compare Redvale Stacked Drive with the non-artist Stacked ODs rig. The native route runs Drive I into Drive II, Normal Clean, the cabinet, Driftwood, Silverline and ten-band EQ. The impulse measurement put the first reference echo at 166.88 ms and the native echo at 166.69 ms. Both were 25.62 dB below the dry impulse. The native plate's estimated decay was 0.94 s, compared with 0.91 s for the reference.

On the repo DI and GuitarJam 001, the calibrated full rig had level-matched octave-band differences of 0.45 and 0.87 dB. The raw RMS level errors were −0.20 and +0.24 dB, and the native output stayed below full scale. A fresh processor imported the factory preset with both drive stages in order and recalled the eighth-note triplet. The current Redvale Lead rendered sample for sample as before. [Preset](src/core/parameters/Preset.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

Use the stepped 400 Hz probe to fit Relay against the isolated Clean Chorus compressor in Slow and Fast modes and the higher-gain Single Coil Clean setting. Relay's gain-envelope differences were 0.42, 0.52, and 0.74 dB RMS over the measured steady and transient windows. The Fast and Single Coil versions were also within 0.68 dB RMS output level on both recorded guitars. All three effect files imported into Relay. [Compressor](src/features/effects/dynamics/Compressor.cpp)

The pulse train showed two oppositely moving chorus taps in each return for the mono test signal. On Clean Chorus, the measured center was 10.43 ms with a 1.44 Hz sweep and a 0.71 ms fitted half-excursion. Tidelight came within 0.70 dB on the level-matched octave-band metric, while its single tap per channel gave a different impulse response. [Tidelight](src/features/effects/modulation/StereoChorus.cpp)

## Redvale Chorus verification

At 48 kHz, drive Redvale Chorus with a pulse train and compare the center of the delayed tap pairs with the isolated Clean Chorus and Single Coil Clean references. The measured centers were 10.43 and 7.63 ms in the reference and 10.42 and 7.62 ms in Cyfrin. The DSP test verifies unity dry gain, both taps, and channel isolation at 44.1, 48, 96, and 192 kHz. [Chorus implementation](src/features/effects/modulation/RedvaleChorus.cpp) · [DSP test](tests/dsp/effects/ChorusAndFlangerTests.cpp)

The two full factory rigs use Relay before Redvale Chorus and the Normal amp channel. On the repo DI and GuitarJam 001 at 120 BPM, the level-matched octave-band differences were 0.45 and 1.02 dB for Redvale Clean Chorus and 1.08 and 0.27 dB for Redvale Single Coil Clean. The largest absolute raw RMS level difference was 0.33 dB. The wet chorus waveforms still differ from the reference. [Factory presets](src/core/parameters/Preset.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

The built-in Redvale Lead and Stacked Drive audio rendered sample for sample as before. A version 117 Stacked Drive preset imported in the current processor, and both version 118 clean presets restored Relay, Chorus, and the amp in order. Their chorus effect settings transferred to a duplicate slot.

## Redvale dotted-eighth rig verification

At 48 kHz, the isolated Ambient Clean reference starts its alternating echoes at 260.33 ms at both 120 and 93 BPM. Redvale Ambient Clean starts at 260.00 ms at both tempos. Clean Dot8 starts at 375.15 and 483.94 ms in the reference, compared with 375.00 and 483.88 ms in Redvale. The native timings were measured through the processor with a host playhead after saving and reimporting each factory rig. A previous Redvale Clean Chorus export also recalled its controls, and its full-rig render matched the earlier build sample for sample.

The macOS Release Standalone and VST3 builds succeeded, and the `dsp` suite passed.

The long Ambient Clean reverb measured 5.38 s in the reference and 5.46 s with Highvault, estimated from the −5 to −25 dB section of the integrated impulse decay. The corresponding short Clean Dot8 tails were 1.43 and 1.38 s. Both rigs share a measured chorus tap center of 17.05 ms, compared with 17.04 ms in Cyfrin. The original sweep reached ±3 ms. The Wide range now reaches the measured ±7.3 ms. The Clean Dot8 first echo has more high-frequency energy in the isolated Cyfrin impulse. The delay mix was fitted to guitar returns.

Across the repo DI and GuitarJam 001, the full Redvale Ambient Clean rig had level-matched octave-band differences of 0.58 and 1.76 dB, and raw RMS errors of −0.13 and +0.46 dB. Redvale Clean Dot8 measured 0.85 and 0.86 dB, with raw RMS errors of −0.01 and +0.02 dB. The native renders stayed below full scale. The factory output trims account for the dry attenuation of the time effects in the complete rigs. [Factory presets](src/core/parameters/Preset.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

## Redvale bright clean rig verification

At 48 kHz, Soft Repeats' first echo measured 347.02 ms in the reference and 347.06 ms with Driftwood. The reference used the same interval at 120 and 93 BPM. The native first echo measured 24.66 dB below the direct impulse per channel, compared with 24.60 dB in the reference. Driftwood had less energy near 4 kHz in the first echo. Redvale Chorus reached a tap center of 17.39 ms and an excursion of ±0.53 ms, compared with 17.40 ms and ±0.54 ms.

Relay reproduced the stepped-tone gain curves within 0.20 dB RMS for Soft Repeats and 0.27 dB RMS for Warm & Clean. Highvault's estimated impulse decays were 5.28 and 4.71 s, compared with 5.13 and 4.79 s in the respective references. Both native rigs use the Redvale factory cabinet blend. Warm & Clean's full-rig stereo correlation was 0.92–0.94, compared with 0.90–0.91 in the reference.

On the repo DI and GuitarJam 001, the full Redvale Soft Repeats rig had level-matched octave-band differences of 1.23 and 0.59 dB. Redvale Warm & Clean measured 0.95 and 0.99 dB. Raw RMS differences remained within 0.29 dB across all four renders, and the native output stayed below full scale. The previous Redvale Ambient Clean factory render matched sample for sample. [Factory presets](src/core/parameters/Preset.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

Both presets restored their signal chains, Normal Bright channel, compressor attack, and reverb decay in fresh processors. Soft Repeats, which includes Redvale Chorus, exported as version 118. Warm & Clean exported as version 115. The restored Soft Repeats echo measured 347.06 ms through the processor at both 120 and 93 BPM. The macOS Standalone and VST3 Release builds succeeded, and the `dsp` suite passed.

## Redvale Plain Clean and Pedal Crunch verification

At 48 kHz, the Redvale factory mic blend gave the closest cabinet-only match among the nine native mic voicings tested. The level-matched RMS differences across the eight measured bands were 0.92 dB for Plain Clean and 0.81 dB for Pedal Crunch. The native plate decays measured 1.05 and 1.24 s, compared with 1.02 and 1.20 s in the respective references.

Pedal Crunch routes Relay first, then Drive II with Hi Peak, then the Bright Normal channel in Clean mode. Relay followed the reference stepped-tone gain curve within 0.52 dB RMS. On the repo DI and GuitarJam 001, the isolated pair of pedals had level-matched octave-band differences of 1.72 and 1.20 dB. Reversing the native pair in the probe increased the raw level differences from +0.58 and +0.84 dB to −1.74 and −2.84 dB.

On those same guitar takes, the full Plain Clean rig measured 0.58 and 0.75 dB of level-matched octave-band difference. The full Pedal Crunch rig measured 1.06 and 0.82 dB. All four raw RMS differences were within 0.43 dB and all native renders stayed below full scale. Some differences remain at the top of the audible range, especially in Plain Clean on the repo DI. [Factory presets](src/core/parameters/Preset.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

Both presets restored the intended signal chain, clean channel, and plate decay in fresh processors. Pedal Crunch also restored both pedal stages and Hi Peak. Plain Clean exported as version 115 and Pedal Crunch as version 117. The Soft Repeats factory render matched the earlier render sample for sample. The macOS Standalone and VST3 builds succeeded, and the `dsp` suite passed.

## Redvale Crunch and Dirty Arpeggios verification

At 48 kHz, both rigs use Bright Normal Crunch and the factory cabinet blend. The cabinet-only level-matched differences were 0.62 dB for Crunch and 1.84 dB for Dirty Arpeggios across the eight measured bands. Silverline decays measured 1.57 and 2.65 s, compared with 1.55 and 2.62 s in the respective references.

Dirty Arpeggios' native chorus and reference both measured a tap center of 11.19 ms and an excursion of ±0.67 ms. At 120 BPM, the first isolated native echo measured 17.03 dB below dry, compared with 16.89 dB in the reference. The fourth echo was 33.58 dB below dry, compared with 33.36 dB in the reference. The first native echo had about 2 dB less energy in the 4 kHz octave.

On the repo DI and GuitarJam 001, Redvale Crunch measured 0.66 and 0.61 dB of level-matched octave-band difference. Redvale Dirty Arpeggios measured 0.37 and 0.78 dB. Raw output RMS errors were +0.45 and −0.34 dB for Crunch, and +0.06 and −0.22 dB for Dirty Arpeggios. All native renders stayed below full scale. The previous Pedal Crunch preset matched its earlier render sample for sample. [Factory presets](src/core/parameters/Preset.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

Both factory presets restored the signal chain and Bright Normal Crunch controls in fresh processors. Crunch exported as version 115 and Dirty Arpeggios as version 118. The restored Dirty Arpeggios produced a left and right echo pair at 500.00 and 1000.00 ms at 120 BPM, and at 645.17 and 1290.33 ms at 93 BPM. The macOS Standalone and VST3 builds succeeded, and the `dsp` suite passed.

## Redvale Far Far Away and Korny Shoegaze verification

At 48 kHz, Far Far Away's first isolated echo measured 173.58 ms in the reference and 174.00 ms in the restored native preset at both tested tempos. Korny Shoegaze's first echo measured 749.94 and 967.79 ms in the reference at 120 and 93 BPM. The restored preset measured 750.00 and 967.75 ms, with the opposite-channel echo at 1500.00 and 1935.48 ms. The impulse regression test also checks paired dotted-quarter taps at 30 BPM and verifies that free time still follows the millisecond control. [Delay tests](tests/dsp/effects/DelayTests.cpp)

The Crosswind menu selected dotted quarter in both slots, followed host parameter changes, and restored the original division when the dotted-quarter control was cleared. Each original division still maps to its previous normalized automation value. A version 118 Dirty Arpeggios export recalled paired quarter notes, and its full factory render matched sample for sample. Far Far Away restored its fully wet reverb from version 116. Korny Shoegaze restored version 119 and transferred dotted-quarter sync to a duplicate Crosswind effect. [Effect preset compatibility](tests/dsp/core/EffectPresetTests.cpp)

The native Highvault decays measured 6.76 s for Far Far Away and 5.70 s for Korny Shoegaze, compared with 6.83 and 5.72 s in the references. Far Far Away's isolated reverb return is quieter. The amp, EQ and output settings set the level for the complete rig. Korny Shoegaze's chorus tap center was 19.16 ms in both renders.

On the repo DI and GuitarJam 001, level-matched octave-band differences were 1.31 and 1.47 dB for Far Far Away and 1.08 and 0.99 dB for Korny Shoegaze. Raw RMS output differences were within 0.6 dB across all four renders. Native output stayed below full scale, and the fully wet Far Far Away rig had a wider stereo image on the two takes. The macOS Standalone and VST3 builds succeeded, and the `dsp` suite passed. [Factory presets](src/core/parameters/Preset.cpp) · [GuitarJam dataset](https://huggingface.co/datasets/Julian-br/GuitarJam)

## Gain stage quality verification

Use the renderer to audit all 16 circuit amps and 16 drive pedals. The command runs each stage on its own with unity Output and protection bypassed by default. Append `--protected` to repeat the audit with the engine’s output ceiling enabled. It probes amps at 85% Gain and drive pedals at maximum Drive, then applies −6, 0, and +6 dB Input trims to the same dry phrase. Peaks and RMS are sample measurements. The 7,001 Hz stress probe runs at 44.1, 48, and 96 kHz. Its last second reports energy outside DC and the in-band harmonics, relative to the total. That measurement includes folded harmonics and any other non-harmonic energy. The report also lists the engine's declared latency and the 99th-percentile render time of stereo 128-frame blocks. [Audit implementation](tools/audio-analysis/GainStageAudit.cpp)

```sh
cmake --build --preset core --target cyfrin-render
mkdir -p out/reports/gain-stage-audit
build/core/cyfrin-render --audit-gain tests/fixtures/audio/reference-di.wav > out/reports/gain-stage-audit/response.csv
```

The first sweep identified Slagline, Redcrest, Gravemark, and Quill as the largest contributors to non-harmonic energy under this probe at 48 kHz. Their nonlinear stages now run at 8×. The four-pole decimation cutoff remains tied to the device rate. The declared latency remained 280 samples for the Standard cabinet mode in this audit, about 5.83 ms at 48 kHz. The RMS change on the FreePats DI was at most 0.013 dB. The new regression covers all four pedals and checks their high-drive alias residue. [Oversampler](src/core/dsp/CausalOversampler.h) · [Aliasing regression](tests/dsp/effects/DriveAliasingTests.cpp) · [FreePats recording source](https://github.com/freepats/electric-guitar-FSBS-direct)

| Stage | 4× residue | 8× residue | Reduction | 128-frame p99 before and after |
| --- | ---: | ---: | ---: | ---: |
| Slagline | −18.51 dBr | −29.84 dBr | 11.33 dB | 208 to 220 μs |
| Redcrest | −24.12 dBr | −32.74 dBr | 8.62 dB | 200 to 220 μs |
| Gravemark | −24.26 dBr | −30.63 dBr | 6.36 dB | 202 to 231 μs |
| Quill | −22.74 dBr | −28.64 dBr | 5.89 dB | 202 to 245 μs |

The timing readings are from a single pinned core on an AMD Ryzen 9 9900X at 48 kHz. The four updated stages took at most 9.3% of a 128-frame deadline in these isolated renders. The machine, host setup, and rest of the rig affect live callback time.

Two Guitar-TECHS direct-input excerpts exercised the same 29 stages at all three input trims. The Wolfgang neck humbucker used channel 1 of Player 2's single notes, trimmed to five seconds and raised by 20.2 dB. The Sire T7 combined single coils used channel 1 of Player 3's excerpt 06, trimmed to four seconds and lowered by 1.7 dB. Each source peaked near −8.4 dBFS before the audit's trim sweep. Across 174 guitar renders on those two inputs, the highest peak was −1.61 dBFS and no sample reached full scale. Before the Alder output trim, the hot FreePats run crossed full scale on three samples of the unprotected Alder DI output. In a separate Alder Direct stress render at 85% Gain, +6 dB Input and unity Output, the built-in output protection limited the peak to −0.47 dBFS with zero full-scale frames. [Guitar-TECHS recording setup and attribution](https://guitar-techs.github.io/) · [CC BY 4.0 dataset](https://zenodo.org/records/14963133) · [Sire T7 pickup specifications](https://www.sire-usa.com/products/t7)

The audition files pair each earlier 4× render with the current 8× render, using the same FreePats phrase, Vesper 50 and Foundry 4×12. Both clips in each pair measure −23 LUFS. Listening comparisons and physical reference measurements remain open.

### Ember oversampling verification

The DSP test checks the measured alias-power ordering at 48 kHz, the six-frame impulse peak in every mode, stereo isolation, and a second quality change during the first crossfade. The standalone test selects the ratios on both Ember slots in a compact editor, verifies version 109 and 110 rig recall, transfers an effect preset, and rejects a fractional ratio in an effect preset. A benchmark compared the Standard 4× output against the previous build at 48 and 192 kHz. [DSP tests](tests/dsp/effects/DriveAliasingTests.cpp) · [Preset and editor tests](tests/presets/OversamplingRecallTests.cpp) · [CPU and alias results](PERFORMANCE.md#ember-oversampling-modes)

### Circuit amp oversampling verification

Run `ctest --preset desktop --output-on-failure -R '^(dsp|amp-playing-response|looper|nam-a2-size)$'`. The amp suite checks all 16 circuits in all three ratios at 48 and 192 kHz. A rapid ratio and model change checks the outgoing transition and final response. Vesper's impulse peak lands at frame six in every mode. A 48 kHz sine probe measures alias residue on Vesper, Ironwake and Orison.

The compact hardware editor test changes both amp slots, verifies version 110 and 111 rig recall, checks effect preset transfer, and rejects a fractional ratio. Linux Studio screenshots at 900 × 640 and 1380 × 850 show the selector beside Parameters without clipping. The NAM test checks that a loaded A2 capture hides the circuit quality control. A separate sample-hash comparison matched the previous fixed 4× build for the 15 circuits available then at 48 and 192 kHz. Live pickup listening, physical reference comparisons, and native Windows and macOS plug-in verification remain open. [Response tests](tests/dsp/AmpResponseTests.cpp) · [Recall tests](tests/presets/OversamplingRecallTests.cpp) · [Benchmark](PERFORMANCE.md#circuit-amp-oversampling-modes)

Linux standalone, VST3 and LV2 built successfully. All 46 desktop tests passed across runs. Recorder and Recording Project passed serially after timing out in the parallel run. The synthetic camera cadence test passed on retry.

### Selectable drive oversampling verification

Run `ctest --preset desktop --output-on-failure -R '^(dsp|looper)$'`. The DSP suite checks a reduction of at least 3 dB in the 48 kHz alias probe on each of the six selectable drives. The transition case reverses a 4× to 8× fade, then re-enters 8× after it becomes dormant. The compact hardware editor test changes both slots of each pedal, checks the reported latency, verifies version 111 and 112 rig recall and legacy defaults, and transfers effect presets while rejecting fractional choices.

A separate sample-hash comparison used a 110 Hz and 7,001 Hz stereo probe at maximum Drive. For all six pedals, the stock ratio produced the same samples as the previous fixed implementation at 48 and 96 kHz. Linux Studio screenshots verified the selector at 900 × 640 and 1380 × 850. The Linux standalone, VST3 and LV2 builds succeeded. All 46 desktop tests passed with the recording and camera tests run serially. Live guitar listening and native Windows and macOS host verification remain open. [DSP tests](tests/dsp/effects/DriveAliasingTests.cpp) · [Recall tests](tests/presets/OversamplingRecallTests.cpp) · [Benchmarks](PERFORMANCE.md#high-gain-and-fuzz-oversampling)

### Cabinet room ambience verification

Run `ctest --preset desktop --output-on-failure -R '^(dsp|cabinet-room)$'`. The DSP tests check that every modeled cabinet has a delayed reflection response and compare the return against an independent impulse reference in all three convolution modes at 48 and 192 kHz. They also verify the automation ramp, stereo isolation, reset after muting, and unchanged output for imported IRs. The editor test checks distinct values for both slots, version 112 and 113 rig recall, cabinet effect presets, host latency, and Room control visibility for imported IRs.

Linux layouts at 900 × 640 and 1380 × 850 show the Room knob with both microphones active. The reference DI through Vesper Lead measured peak levels of −9.99 dBFS at 0% Room, −9.98 dBFS at 35%, and −9.76 dBFS at 100%. Linux standalone, VST3 and LV2 built successfully, and all 47 desktop tests passed with recording and video tests run serially. Live listening and native Windows and macOS checks remain open. [DSP tests](tests/dsp/cabinets/RoomAmbienceTests.cpp) · [Editor and preset tests](tests/presets/CabinetRoomRecallTests.cpp) · [Performance](PERFORMANCE.md#cabinet-room-return)

### Fine cabinet microphone placement verification

Run `ctest --preset desktop --output-on-failure -R '^(dsp|cabinet-mic-position|cabinet-room)$'`. DSP checks cover fine placement on the modeled cabinets at 48 and 192 kHz, directional pickup loss on a single-driver cabinet, both mic positions in the actual asset builder, and invalid offsets. The desktop test applies a position from the Studio callout, checks independent settings on both mics and both cabinet slots, verifies version 113 and 114 rig recall, and round-trips Recorder asset events. Linux offscreen verification covered the callout at 900 × 640 and 1380 × 850. A compact-view drag changed the first microphone's lateral offset by 41 mm and preserved its distance and the second microphone. The reference Vesper Lead WAVs at 0%, 35%, and 100% Room matched the previous build byte for byte with nominal mic settings. [DSP tests](tests/dsp/cabinets/MicrophoneTests.cpp) · [Studio and recall tests](tests/presets/CabinetMicPositionTests.cpp)

Linux standalone, VST3, and LV2 built successfully. All 48 desktop tests passed with recording and video tests run serially. Native Windows and macOS verification and physical reference listening remain open.

## Desktop control sizing verification

At 100% UI scale on Ubuntu, the Recorder button measured 28 pixels high at 900 × 640 and 1850 × 1050 in windowed mode and at 2560 × 1440 and 3840 × 2160 in fullscreen. The 1440p run checked the Studio, Practice, Looper, and Live layouts. The 4K run started and stopped a guitar take with virtual ALSA.

With 100% system scaling in isolated Linux X11 displays, fullscreen Auto set the editor to 125% at 2560 × 1440 and 150% at 3840 × 2160. At 4K, the Recorder Record button measured 28 pixels at 100%, about 42 at Auto, and 49 at 175%. At the minimum window width the editor fit the controls at 100% and restored the 175% preference in fullscreen after relaunch. On an isolated 4K display with GNOME scaling set to 200%, the standalone app used 100% UI scale in Auto, preserving the system-rendered size.

In REAPER 7.86 on Linux, the VST3 editor used 100% UI scale in Auto on an unscaled 4K display. Selecting 150% enlarged the controls within the floating window. Shrinking the window capped the scale at 124%, and expanding it restored 150%. The scaled **Spectrum** button opened the analyzer. The desktop build and all 15 tests passed. Native Windows and macOS display-scaling checks remain open.

## Single-line text input alignment

Linux offscreen renders of the Presets, Gear, and NAM search fields placed both placeholders and typed text within two pixels of the vertical centre at 100% and 125% UI scale. The same check confirmed centred alignment on the Tone Match range input. Full-window Linux checks and native Windows and macOS checks remain open.

## Modal dialog layout

Linux X11 verification at 125% UI scale covered Recorder Track and Project settings, Remove Track, the Recorder mixer, Audio/MIDI Settings, and both a preset name form and its validation alert. Enter saved the Track settings from the focused name field and Escape dismissed the Remove Track confirmation without removing the track. [Shared dialog layout](src/ui/theme/StudioAlertWindow.cpp)

On a 540-pixel-tall X11 display, tabbing to the last capture options scrolled Project settings to reveal the focused field. The heading and Save and Cancel buttons stayed in place.

Linux Standalone, VST3, and LV2 built successfully, and all 48 desktop tests passed with the video timing test run separately. Native Windows and macOS dialog layout checks remain open.

## Stereo footer meters

The engine tests measure separate peak and RMS readings with unequal left and right impulses, then check that switching to mono clears the right meter. The standalone tests compare both output readings with the actual backing-track mix, check loop playback and monitor mute, and verify that a mono guitar input only registers on the left. In an isolated Linux standalone session, unequal input levels lit different numbers of segments in each input and output row. With one input selected and the rig bypassed, only the left input lit while both output rows showed the centered signal. The rows remained legible at 1380 × 850 and 905 × 665. Native Windows and macOS footer layout checks remain open.

The 42-logical-pixel footer was checked in Linux standalone editor renders at 900 × 640 (100%), 1400 × 850 (125%), 1920 × 1080 (150%), and 3840 × 2160 (200%). The controls fit within the reduced vertical padding. Both gain knobs kept their sizes, accessible names, and hover values. The stereo meters showed unequal channel levels, and the missing-input status remained visible. [Footer layout](src/ui/components/studio/MonitorView.cpp)

GNOME X11 screenshots at 920 × 680 (100%) and 1450 × 880 (125%) placed both stereo LED pairs within half a rendered pixel of the gain-knob centerline. The peak readouts fit below the LEDs with clearance from the bottom-right resize grip.

## Standalone window controls

On isolated GNOME X11, the 44-logical-pixel header fit at 920 and 1450 client pixels wide at 100% scale. The settings gear opened Audio/MIDI Settings from Studio and Recorder at the narrower width. F11 maximized both axes, the window could be minimized and reactivated while maximized, and Esc restored the original bounds. The client size updated as the native frame was dragged and held after release and the next click. Alt+F4 closed the app. Native Windows and macOS checks remain open. [Standalone window](apps/standalone/Standalone.cpp) · [Studio toolbar](src/ui/components/studio/StudioToolbar.cpp)

Before the switch to native window decoration, the standalone app maximized on a 3840 × 2160 Linux display under GNOME to the desktop work area with all three title-bar buttons visible. The window manager reported both maximize axes. The test minimized and reactivated the app in windowed and maximized states, restored the original size and position, and verified the title-bar buttons, Studio toolbar control, F11, and Esc. Closing from the maximized title bar exited the test app cleanly.

With the former custom frame in an isolated GNOME X11 session, the standalone window grew from 1160 × 750 to 1300 × 850 during a corner drag, then snapped to 908 × 674 on the next click. The rebuilt window applied the new size during the drag and kept it through release and the next click. Right-edge dragging stopped at the minimum width, a left-edge drag kept the right edge anchored, and the editor corner grip kept its final size. The title-bar button maximized and restored on the first click. [Standalone window](apps/standalone/Standalone.cpp)

### Standalone preference restore

An isolated GNOME X11 test opened a generated take and backing track, chose Blue waveforms and 4× take waveform height, hid the separate take lanes, and enabled Mirror preview. After closing and relaunching the app, Recorder and Practice both drew the waveforms in Blue. Recorder showed 4× height, kept the extra lanes hidden, and retained Mirror preview while video was off. The Looper restored −18 dB, Bar quantize, and Tempo sync. The waveform save preserved the existing UI scale and Gear view in the shared preference file. [UI preferences](src/ui/screens/Editor.cpp) · [Recorder preferences](src/ui/components/recorder/RecorderView.cpp) · [Standalone preferences](apps/standalone/Standalone.cpp)

## App logo and desktop icon

A staged Linux install launched from its desktop entry and advertised a 128 × 128 window icon. The Studio and compact Recorder headers showed the gold waveform on the toolbar surface. The JUCE icon generator preserved the transparent background in Windows ICO sizes from 16 to 256 pixels and a macOS ICNS up to 1024 pixels. Native Windows and macOS icon display remains unverified.

## Studio workspace layout

In the Linux standalone, the grouped toolbar preset selector fit at 1380 × 850 with 125% UI scale and at 905 × 665 with automatic fit. The right chevron advanced from Vesper Lead to Vesper Clean, the left chevron restored Vesper Lead, and opening the preset name and navigating with the keyboard selected Ember Crunch. Native Windows and macOS selector layout checks remain open.

In the Linux standalone at 125% UI scale, resizing from a 1380 × 845 window to 1240 × 845 hid Presets and let the rig editor use the space. The toolbar button reopened Presets in the narrow window. Resizing back to 1380 × 845 restored the saved choice for both a visible and a hidden panel. The next resize to 1240 × 845 hid the panel again. Native Windows and macOS resize checks remain open.

At both sizes, the compact Presets header menu opened above the list with search directly below the header. The ellipsis showed a highlight on hover and keyboard focus. The **Preset actions** tooltip appeared on hover in regular-weight text at 125% scale. Keyboard selection opened the import and export file choosers and reached the chooser for MIDI program 24 through **MIDI preset assignments**. Native Windows and macOS menu checks remain open.

At 125% UI scale on GNOME X11, the enlarged favorite stars rendered directly on Factory and Favorites rows. Clicking the outline added the factory preset, and clicking its filled amber star in Favorites removed it from the saved index. [Preset row](src/ui/components/presets/PresetRow.cpp)

At 1380 × 845 and 125% UI scale, the Linux standalone showed **Parameters** beside **Capture** and **Enabled** on Vesper 50 and beside **Enabled** on Ember. Opening the numeric controls on the amp kept them open when switching to the pedal. Closing them on the pedal kept them closed when switching back. At 910 × 685, the toggle still opened the controls, and Afterimage moved its timing controls to a second row when Presets was open. Native Windows and macOS device header checks remain open.

On Linux at 2560 × 1440 and 125% UI scale, a seven-module rig showed its pedal, amp, and cabinet previews in the taller signal chain with the Presets panel open and closed. The split layout showed the branch tiles and dry path. At a compact editor size, the signal chain could scroll sideways with Presets open. The cabinet cut controls remained readable with the taller split chain. Hiding Presets reclaimed its width, kept the active search when reopened, and survived a switch to Live and back. Relaunch restored the hidden panel and preserved the existing UI scale preference. Native Windows and macOS layout verification remains open.

The signal line showed the A/B split and merge with a dry branch, followed the route after a pedal was dragged to that branch, and returned to a straight line after joining. At 908 × 704, scrolling showed the Input and Output labels at the corresponding ends.

Before-and-after Linux captures at 2560 × 1440 and 125% UI scale showed the Fieldnote 25 editor gaining 108 pixels in the straight chain and 121 pixels with an A/B split. Selecting Ember opened its controls in the same larger editor. The Foundry handle and badge, cabinet filter values, and both routing lanes remained visible. At 908 × 704, the editor gained 14 pixels with Presets and Gear open, and the cabinet controls and signal chain scrollbar remained visible. Native Windows and macOS layout checks remain open.

The complete Foundry 4×12 enclosure fits the Cabinet preview at 1728 × 960 and 908 × 704 on Linux, including the handle, grille, and feet. The Factory mic preview and modeled mic share the same cabinet bounds. Dragging the Coil D1 moved it from angled to on-axis on the fitted artwork. [Cabinet preview](src/ui/hardware/CabinetPanel.cpp)

### Flat workspace layout

The Linux standalone editor rendered offscreen at 900 × 640 and 1380 × 850 at 100% UI scale, and at 3840 × 2160 at 125%. The check verified that the Studio regions meet at their boundaries, hiding Gear adds its width to the hardware stage and saves the preference, and reopening Gear restores its original width. The compact Presets dock reopened from its toolbar button. Recorder used the full interior width, opened a disposable project, and showed the mixer below the timeline. Practice, Looper, and Live opened under the shared toolbar. Returning from Live restored the Studio docks. The renders are in `build/ui-flat-verification`. Native Windows and macOS checks remain open. [Workspace layout](src/ui/screens/Editor.cpp) · [Design](UI_DESIGN_SYSTEM.md)

Linux offscreen checks of the compact Live, Looper, and Practice layouts verified toolbars at 900 × 640 and 3840 × 2160. Live populated the preset list and footswitches and toggled mute and tuner. Looper recorded and stopped with generated audio callbacks. Practice imported a generated backing WAV, started and stopped playback, and opened its tuner. Native menu interaction and native Windows and macOS layout checks remain open for this revision. [Live](src/ui/components/live/LiveView.cpp) · [Looper](src/ui/components/looper/LooperView.cpp) · [Practice](src/ui/components/practice/PracticeView.cpp)

## Performance Studio on Windows, macOS, and Linux

With FFmpeg and ffprobe available, run `ctest --preset desktop -R '^(recorder|performance-video|practice)$'`. The desktop CI matrix installs both tools and runs these tests on all three systems. Generated-media tests cover timestamp alignment, cancel and retry, backing in reamped exports, and camera list parsing. On Linux, a generated camera feed verifies the preview-to-recording handoff and ends the video stream mid-take. The recorder preserves the footage and timing, continues capturing guitar, and reopens the idle preview. The test reads the WAV to confirm it includes audio from after camera loss. Physical USB disconnect testing remains open.

The Recorder suite checks 16-bit and 32-bit float take compatibility, interrupted WAV recovery, microphone isolation from the guitar rig, parameter automation across a pause, and non-destructive take edits. Its audio export test checks progress through publication and cleanup when the second stem is canceled. The video suite checks capture-mode parsing, framing and frame-rate persistence, delivery settings across export and cancel, thumbnails, and the FFmpeg-backed review frames. The reamp test compares picture packets for an untouched timeline and measures trim duration, fades, gain, and the video offset for an edited timeline. Practice tests check mixer gain, pan, limiting, metering, and snapshot restoration.

On December 14, 2026, Ubuntu reported the Logitech webcam configured for 720p YUYV at 5 FPS and advertised 720p MJPEG at 30 FPS. The Recorder selects the advertised 720p30 mode if 1080p30 is unavailable.

On December 15, 2026, the Recorder selected 1280 × 720 MJPEG at 30 FPS on a physical Logitech C310. With the camera's dynamic frame rate enabled, FFmpeg measured 15.1 FPS after startup and the Recorder preview delivered 45 updates in three seconds both idle and during recording. The Recorder saved an MP4 and both WAV stems with three seconds of generated input audio. Temporarily disabling dynamic frame rate raised raw capture to 29.8 FPS and the settled idle preview to 89 updates in three seconds. The camera's original exposure setting was restored. Sync using a physical transient and native macOS and Windows camera checks remain open.

On December 16, the generated-media suite exported 720 × 1280 H.264 at 24 FPS with 44.1 kHz AAC on an AMD GPU on Linux. FFmpeg rejected the NVENC attempt and completed the export with VAAPI. The output reported `h264_vaapi` as its encoder. The suite passed independently without access to a GPU, exercising software encoding. Native hardware encoder verification on macOS and Windows remains open.

The generated-camera regression checks first-frame delivery separately. Both before and during recording, it observes a 30 FPS feed for up to four seconds and requires at least 40 preview updates in a two-second window. This gives the decoder time to settle after its first image. The fixture keeps the 30 FPS frame timestamps and offsets them to the wall clock for recording. In a controlled FFmpeg test with three induced 230 ms pauses, arrival-time stamping produced 18 duplicate timestamps in 90 frames. The preview filter accepted all 90 frames with either relative or wall-clock-offset source timestamps. A deliberately slowed 12 FPS feed delivered 24 updates in two seconds, below the acceptance threshold. Linux CTest runs `performance-video` separately from the other suites because the preview assertion measures wall-clock cadence. External disk or CPU load can still affect the result.

In an isolated Linux X11 standalone session, the moving camera feed filled Recorder inside the original window before and during recording. The preview followed a resize from 1380 × 850 to 1120 × 690. Escape and Exit fullscreen returned to the inline preview. Stopping the take saved the guitar stems and an MP4 with H.264 video and AAC audio. Physical webcam and native macOS and Windows fullscreen checks remain open.

For hardware verification, record the OS, camera, FFmpeg version, interface, sample rate, and buffer size. Check preview and the saved MP4 on that OS before recording a 30-minute take. Use a visible and audible transient near both ends to measure startup offset and drift. Check for audio dropouts, dropped video frames, and timing discontinuities at pause and resume. Exercise camera and audio-interface disconnection, check that completed WAVs remain available, and verify camera permission prompts on a fresh macOS setup. The generated-media suite and the hardware checks measure different parts of the recording path.

Run `build/desktop/cyfrin-recorder-tests --long-video` for the opt-in 30-minute generated-media fixture on Linux. It introduces camera drift, a paused interval, and 200 ms of processed soundtrack delay. Acceptance is a full-length video, less than 50 ms of start and end offset, and drift within one 30 fps frame. The test also seeks the saved video preview between the first flash, the final second, and an unlit part of the take. For physical acceptance, measure the same offsets from a real take after applying any manual correction. Record audio underruns and camera frame drops separately.

The Linux low-storage check uses a private 24 MiB memory-backed filesystem. It crosses the 16 MiB reserve during recording, verifies that both captured WAVs are readable, checks that the next start is refused while space is low, and saves another take after freeing space. On Linux with user and mount namespaces enabled, reproduce it with this command.

```sh
unshare --user --map-root-user --mount sh -eu <<'SH'
volume=$(mktemp -d /tmp/cyfrin-storage-test.XXXXXXXX)
trap 'umount "$volume" 2>/dev/null || true; rmdir "$volume"' EXIT
mount -t tmpfs -o size=24m,nosuid,nodev tmpfs "$volume"
TMPDIR="$volume" build/desktop/cyfrin-recorder-tests --low-storage
SH
```

The Ubuntu desktop suite passed all nine tests with camera microphone recovery and mixing, reamp routing and asset replay, and both DI taps. The 30-minute fixture measured −0.125 ms at both ends and 0 ms of drift. Linux install staging produced the Standalone, VST3, and LV2 builds and their license notices. FFmpeg 6.1.1 advertised ALSA, V4L2, libx264, AAC, and libmp3lame on the test host. Physical webcam, microphone, encoder, and sustained performance checks remain open.

The Ubuntu standalone UI smoke test used an isolated X display and a silent virtual ALSA device. It reopened a generated four-second take, saved a 0.5-to-3.5-second edit with a fade, played the video inline, and exported a 1080 × 1920 MP4 at 30 fps and exactly three seconds. The source MP4's SHA-256 was unchanged. The capture controls saved aligned 32-bit float Dry DI, Processed, and Input Gain DI WAVs. A relaunch restored the test destination and format and wrote the same three stems again. All nine desktop tests passed after the preferences change.

After the delivery and reamp changes, the Ubuntu UI exported the reopened take through YouTube Shorts and loaded Portrait 9:16, 1080 px, and 30 fps in the Custom video dialog. FFprobe confirmed the portrait dimensions and frame rate. All ten desktop tests passed after adding audio export progress and cancellation. The video test verified a reamped export that applied a 0.7-second selection, a 125 ms video offset, both fades, and individual stem gains.

The full-width Recorder layout was checked in the Ubuntu standalone at 900 × 640 and 1800 × 980. The check moved the shared playhead from the ruler, opened and resized the saved video preview, hid it to reclaim timeline space, and imported a backing track through the collapsed row. The Settings menu retained the configured 32-bit float capture format. A record, pause, resume, and stop pass with the virtual ALSA device produced three aligned WAV stems. All eleven desktop tests passed.

A follow-up Ubuntu standalone check imported a generated WAV and saw its waveform with the detail controls collapsed. After a relaunch, Recorder loaded the same file paused. Record advanced the backing playhead and showed Playing with Record. After pause, resume, and stop, the backing stem and practice mix contained the generated tone and matched the guitar WAVs' frame count. The virtual guitar input was silent throughout.

The Recorder icons were checked at 900 × 640 and 1800 × 980 in the Ubuntu standalone. The record dot lit red during capture, dimmed on pause, and returned to red when Enter activated the focused Resume control. Enter also toggled the backing transport between its play and pause icons. The video, settings, and files buttons retained their labels. All twelve desktop tests passed, and the Linux runtime staging contained the original Lucide license notice.

Manual acceptance includes the hardware knob and footswitch hit areas, parameter entry, persistence, compact layout, keyboard operation, real guitar monitoring and loudness-matched listening. The Linux fullscreen check covers the toolbar button, F11, Esc and restoration of window size and position at 2560×1440 and 800×600. See [implementation status](IMPLEMENTATION_STATUS.md) for which gates ran here.

The stacked layout was exercised at default and compact window sizes and at 2560×1440 fullscreen. The standalone check covers preset search and navigation, exclusive Gear filters, device selection, Vesper Gain, Ember bypass, cabinet bypass and Low cut, and restoring the compact window with Esc.

The serial routing checks cover moving visible modules around hidden effects, undo and redo bounds, compatibility with existing preset order encoding, and the DSP transition while changing order. The Linux standalone check exercised drag-and-drop, undo, redo, tile bypass, keyboard access and factory reset. The VST3 regained the reordered chain after a Linux REAPER project was saved and reopened in an isolated profile.

Module editing tests cover membership, anchored insertion, in-place replacement, removal, duplicate rejection and dry-path latency with an empty chain. The standalone UI smoke test added Relay, replaced Ember with Afterimage, removed the cabinet, and used undo and redo. The compact view was checked with all eight modules inserted. An isolated REAPER project recalled a newly inserted delay, and a legacy project preserved its order and parameter values when saved in the new format.

Effect preset tests cover all eight module types, text round-trips, misplaced, missing and duplicate parameters, invalid values, unknown versions and the file size limit. The standalone test used the system clipboard and native dialogs to copy and paste Ember, reject a cross-type paste and save and load a `.cyfrinfx` file. It compared the resulting settings and confirmed that Ember stayed bypassed.

Duplicate slot tests check separate echo timing, fixed latency, reordering and undo. The standalone test duplicated Ember, changed the copy's Gain and checked both slots by copying their settings before and after a drag. The isolated Linux REAPER check created an automation envelope for Ember 2, saved and reopened that project, and migrated version 1 and 2 sessions. The five new pedal renders were checked for front-facing controls, plugs and both cable paths.

All seven factory presets produced byte-identical WAV renders of the reference DI before and after the per-pedal source split.

Parallel tests round-trip the supported branch shapes and check edit history, branch insertion and replacement, dry branches and joining. Stereo impulses verify that unequal branch latencies stay aligned to 280 samples at 0%, 50% and 100% blend. Separate delays produce two echoes without an extra serial echo. A test that changes the topology while processing audio checks that the fade and warm-up preserve dry alignment.

The standalone test split the chain, dragged the cabinet to branch B, changed the blend and checked undo, redo and join in exported presets. REAPER reopened a saved split with its blend value and automation envelope. A version 3 project reopened as a serial rig with its original order, module membership and parameter values. All seven serial factory presets rendered byte-identical audio with parallel routing available.

Dual rig tests compare both branches against independently rendered amp and cabinet chains, check the 50% blend, replace the second cabinet's IR during processing, and verify the second amp's NAM output trim. A concurrent writer and reader exercise the routing handoff. The seven serial preset renders stayed byte-identical after compensating for the new reported latency.

The Linux standalone loaded two different cabinet IRs and a capture on the second amp through the native file pickers. REAPER restored both branches, the three asset paths, and separate automation for the second amp's capture output and the second cabinet's low cut. A version 4 project retained its previous branch assignments, settings and blend automation after migration.

Tidelight tests cover cubic interpolation at the ring wrap, the 14 ms tap, channel isolation, stereo width, and live automation at sample rates from 22.05 to 192 kHz. Independent chorus slots keep their own Mix settings when routed on separate branches. The standalone test added Tidelight, adjusted its mounted Rate knob, changed the copy's Mix and bypassed the copy with its footswitch. All seven existing factory presets still produce byte-identical renders.

REAPER reopened both chorus instances with independent settings and a Rate envelope for the second instance. A version 5 dual rig retained its routing, asset paths and automation after migration. Image checks measured two straight 31-pixel cable jackets in the full and panel renders for all seven pedals.

The Gear browser displayed all seven pedal cards on the starter preset. The standalone test added Tidelight from **Pedals**, selected it again, and checked that undo and redo removed and restored a single instance.

Slipstream tests measure the 3 ms tap, comb-filter notch, channel isolation, signed regeneration and decay after live feedback changes. The standalone test turned the mounted Feedback knob through zero and adjusted the duplicate's Mix independently. REAPER recalled both flanger slots and their independent Feedback settings and automation. A version 6 project retained both chorus slots and its Rate envelope. The Gear thumbnail checks verified cable-free silhouettes for the amp and all eight pedals.

Sundrift tests measure both notches at 50% Mix and the fixed wet-only level at zero Feedback. They check channel isolation, stereo sweep, signed feedback automation and tail decay from 22.05 to 192 kHz. The standalone test turned the mounted Feedback knob through zero and gave the copy its own Mix. REAPER recalled both phaser slots and independent Feedback automation. A version 7 project retained both flanger slots and the existing envelope. All seven earlier factory presets rendered byte-identical WAVs.

Lumenfall tests check pulse timing, all three Shape landmarks, opposite channel phases, smoothed automation and independent Depth on parallel branches. The standalone test selected the triangle with the mounted Shape knob and changed the duplicate's Depth. REAPER recalled both tremolo slots and the copy's Shape automation. A version 8 project retained both phaser slots and its Feedback envelope. All seven factory preset WAVs matched the previous build byte for byte.

Splitbeam tests measure the alternating bass and treble response, crossover accuracy, stereo phase and smoothing from 22.05 to 192 kHz. The standalone test moved the mounted Crossover from 620 Hz to 901 Hz and set the duplicate's Depth to 34% while the original stayed at 65%. REAPER recalled both slots and the copy's Crossover envelope. A version 9 project retained its settings and the second Lumenfall's Shape envelope. All seven factory preset WAVs matched the previous build byte for byte.

Parallax tests measure the pitch excursion of a 400 Hz tone, the 4 ms center tap and the two opposite stereo taps. They check channel isolation and live automation from 22.05 to 192 kHz. The standalone test turned the mounted Rate, changed the copy's Depth and bypassed the copy with its footswitch. REAPER recalled both slots and the copy's Width envelope. A version 10 project retained the two Splitbeam slots and their Crossover values and automation. All seven factory preset WAVs matched the previous build byte for byte.

Turntide tests measure the 3.9 Hz drum and 5 Hz horn envelopes separately. They cover stereo separation, continuous speed and width changes, the 2 ms tap and separate Mix values on parallel branches. The standalone test turned the mounted Rate knob, gave the copy its own Depth and bypassed it with its footswitch. REAPER reopened both copies with separate Mix values and retained both Parallax instances and their Width automation when importing a version 11 project. All seven factory preset WAVs matched the previous build byte for byte.

The category test inserted Afterimage from Gear's Delay filter, appended Atrium through **Add effect → Reverb**, and replaced Afterimage through **Replace with → Reverb**. Exported presets confirmed the resulting chain orders.

Aureole tests measure Chorus notches near 189 Hz and 2.01 kHz and compare them with the wet-only Vibrato response. They cover channel isolation, smoothed mode changes and independent modes on parallel branches. The standalone test changed the mounted Rate knob, switched the copy to Vibrato and bypassed it independently. It also imported a version 12 split and round-tripped all 32 rack slots in one branch. REAPER recalled both Aureole slots and the copy's Mode automation, then migrated a version 12 project with its Turntide Mix envelope intact. All seven factory preset WAVs matched the previous build byte for byte.

Meridian tests measure constant power for centered input, full left and right sweeps, and sine, triangle and softened-square landmarks. They cover channel isolation, live control changes from 22.05 to 192 kHz, independent copies and rack latency. The standalone test turned the mounted Rate knob, changed the copy's Shape and bypassed it with its footswitch. It imported a version 13 preset with all 32 slots on one branch and round-tripped a new 34-slot branch. REAPER recalled both Meridian instances and the copy's Shape envelope. The older Aureole session kept its routing and Mode envelope. All seven factory preset WAVs matched the previous build byte for byte.

Driftwood tests measure manual delay, all four beat divisions, and the two-second tap at 30 BPM. They compare the bandwidth of short and long echoes and check repeat darkening, stereo modulation, and continuity during rapid time changes at full feedback. The standalone test changed Time, tapped a tempo, synced dotted eighths, and adjusted the duplicate's Feedback independently. REAPER recalled both slots and the copy's Beat length envelope. The standalone also migrated a version 14 split and round-tripped all 36 slots on one branch. All seven factory preset WAVs matched the previous build byte for byte.

Windlass tests measure the echo tap, playback DC rejection, Drive compression, and the separate wow and flutter excursions. They cover time changes at full feedback from 22.05 to 192 kHz and independent manual and synced times on parallel branches. The standalone test changed Wow, selected dotted-eighth sync, and adjusted and bypassed the duplicate independently. REAPER recalled both slots and the copy's Beat length envelope. The standalone kept a version 15 split and round-tripped a full 38-slot branch. All seven factory preset WAVs matched the previous build byte for byte.

Crosswind tests measure five alternating repeats from each starting side. They cover stereo dry signal, time and side changes at full feedback from 22.05 to 192 kHz, and independent timing on two branches. The standalone test adjusted Time, selected dotted-eighth sync, and verified the duplicate's Right start and independent bypass. REAPER recalled both copies and the second copy's Start side envelope. The standalone imported a version 16 split and round-tripped all 40 slots in one branch. All seven factory preset WAVs matched the previous build byte for byte.

Spillover tests compare the bypass tails of all four delays with their enabled reference tails and verify that a later dry note creates no new echoes. They check stale-history removal, including a removal immediately followed by Undo before the audio thread reads the edit. A JACK loopback at 48 kHz captured a pending 900 ms Crosswind repeat after bypass and measured silence at the expected echo times of a later dry note and a note whose pedal was removed. REAPER still recalled both Crosswind instances and the existing Start side automation. All seven factory preset WAVs matched the previous build byte for byte.

Undertow tests verify backward sample order, overlap at unity gain for a constant signal, stereo isolation, and time changes at full feedback from 22.05 to 192 kHz. They check independent window lengths on parallel branches and include Undertow in the spillover tests. The standalone test changed the mounted Time knob, tapped a tempo, selected dotted-eighth sync and adjusted the copy's Tone and bypass independently. It imported a version 17 split and round-tripped all 42 slots in one branch. REAPER reopened both Undertow instances with the copy's Tone automation and retained the older project's Crosswind Start side envelope. The desktop, core and sanitizer test presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs matched the previous build byte for byte.

Waypoint tests measure the four tap positions, all four sync divisions, stereo spread, and feedback from the final tap. They check time changes at full feedback at 22.05, 48, and 192 kHz and include Waypoint in the spillover tests. The standalone test changed the mounted Time knob, tapped a tempo, selected dotted-eighth sync, and adjusted the copy's Spread and bypass independently. It imported a version 18 split and round-tripped all 44 slots on one branch. REAPER reopened both Waypoint copies with the second copy's Spread envelope and migrated the version 18 Undertow session with its Tone envelope intact. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs matched the previous build byte for byte.

Breakwater tests compare linked stereo attenuation and recovery at 60 and 800 ms Release. They verify dry gain, feedback history, the two-second quarter-note tap at 30 BPM, and bypass spillover. The standalone test changed Time, tapped a tempo, selected dotted-eighth sync, and adjusted the duplicate's Release and bypass independently. It imported a version 19 split and round-tripped all 46 slots on one branch. REAPER recalled the duplicate's Release automation and preserved the earlier session's Waypoint Spread envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs matched the previous build byte for byte.

Moonwake tests compare the stereo taps against the expected sweep at two modulation rates and at zero and full Depth. They verify the two-second synced tap with full modulation, channel isolation, bypass spillover, and live control changes at full feedback from 22.05 to 192 kHz. The standalone test changed Time, tapped a tempo, selected dotted-eighth sync, and adjusted the duplicate's Depth and bypass independently. It imported a version 20 split and round-tripped all 48 slots on one branch. REAPER recalled the duplicate's Depth automation and preserved the older session's Breakwater Release envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs matched the previous build byte for byte.

Starfall tests measure the original and octave-up voices at 50% and 100% Shimmer at 22.05, 48, and 192 kHz. They also cover stereo separation, the two-second synced tap at 0% Shimmer, live control changes at full feedback, and bypass spillover. The standalone test changed Time, tapped a tempo, selected dotted-eighth sync, and adjusted the duplicate's Shimmer and bypass independently. It imported a version 21 split and round-tripped all 50 slots on one branch. REAPER recalled the duplicate's Shimmer automation and preserved the older session's Moonwake Depth envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs matched the previous build byte for byte.

Stillroom tests measure the first reflection at different Size and Pre-delay settings, compare short and long decay, and verify mono width, the wet output filters, and bypass spillover. They exercise Size, Pre-delay, and Diffusion during playback at 22.05, 48, and 192 kHz. The standalone test added Stillroom from Gear's Reverb filter, turned the mounted Decay knob, and changed the duplicate's Width and bypass independently. It imported a version 22 split and round-tripped all 52 slots on one branch. REAPER retained the duplicate's Width automation and Pre-delay and migrated the earlier project's Starfall Shimmer envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs matched the previous build byte for byte.

Silverline tests measure the wet onset at both ends of the Size and Pre-delay ranges, compare short and long decay, and verify treble damping, stereo width, and bypass spillover. They exercise Size, Pre-delay, and Diffusion at full modulation from 22.05 to 192 kHz. The standalone test added Silverline from Gear's Reverb filter, turned the mounted Decay knob, and adjusted the duplicate's Width and bypass independently. It imported a version 23 split and round-tripped all 54 slots on one branch. REAPER retained the duplicate's Width automation and Pre-delay and migrated the previous Stillroom Width envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs matched the previous build byte for byte.

Twangline tests measure pickup timing at the Size and Pre-delay extremes, energy spread from the dispersive filters, short and long decay, stereo width, and bypass spillover. They exercise live Size, Pre-delay, and Diffusion changes at full modulation from 22.05 to 192 kHz. The standalone test added Twangline from Gear's Reverb filter, turned the mounted Decay knob, and adjusted the duplicate's Width and bypass independently. It imported a version 24 split and round-tripped all 56 slots on one branch. REAPER retained the duplicate's Width automation and Pre-delay and migrated the previous Silverline Width envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs matched the previous build byte for byte.

Glasshouse tests measure the first reflected path at both virtual microphones at the Size and Pre-delay extremes. They cover short and long decay, mono width, bypass spillover, and live control changes from 22.05 to 192 kHz. The standalone test added Glasshouse from Gear's Reverb filter, turned Decay, and adjusted the duplicate's Width and bypass independently. It imported a version 25 split and round-tripped all 58 slots on one branch. REAPER recalled the duplicate's Width automation and Pre-delay and migrated the previous Twangline Width envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. Stillroom renders with live changes and reset matched byte for byte at 22.05, 48, and 192 kHz after the tank extraction. All seven factory preset WAVs matched the previous build byte for byte.

Highvault tests measure the first reflections at both virtual microphones, compare short and multi-second decay, and check stereo width, automation, and bypass spillover. The standalone test added Highvault from Gear's Reverb filter, turned Decay, and adjusted the duplicate's Width and bypass independently. It imported a version 26 split and round-tripped all 60 slots on one branch. REAPER retained the duplicate's Width automation and Pre-delay and migrated the previous Glasshouse Width envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. Glasshouse renders with live changes and reset matched byte for byte at 22.05, 48, and 192 kHz after the reflection code moved into the shared implementation. All seven factory preset WAVs matched the previous build byte for byte.

Nightbloom tests measure the first wet arrival at the Size and Pre-delay extremes and compare early and late energy to verify the buildup. They cover short and long decay, stereo width, full modulation, and bypass spillover. The standalone test adjusted the mounted Decay knob and gave the duplicate its own Width and bypass state. It imported a version 27 split and round-tripped all 62 slots on one branch. REAPER recalled the duplicate's Width automation and Pre-delay and migrated the previous Highvault Width envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. Stillroom, Glasshouse, and Highvault renders matched byte for byte at 22.05, 48, and 192 kHz with live modulation changes and reset. All seven factory preset WAVs matched the previous build byte for byte.

Prismveil tests measure the original pitch and the first two added octaves, control changes at full shimmer and modulation, and bypass spillover. The standalone test turned the mounted Decay and Shimmer knobs and bypassed the duplicate independently. It imported a version 28 split encoded with six-bit fields and round-tripped all 64 slots on branch B with the seven-bit fields. REAPER recalled the duplicate's Shimmer automation and Pre-delay and migrated the previous Nightbloom Width envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. Starfall renders matched byte for byte at 22.05, 48, and 192 kHz after moving the octave processor into the shared DSP code. All seven factory preset WAVs matched the previous build byte for byte.

Backwash tests measure the wet onset, backward buildup, stereo width, smooth live changes, and spillover. The standalone test found Backwash in Gear's Reverb filter, turned its mounted Decay and Length knobs, adjusted the duplicate's Width, and bypassed the duplicate independently. Standalone import preserved a full 64-slot version 29 branch and round-tripped a 66-slot version 30 branch. REAPER recalled the duplicate's Length automation and Pre-delay and preserved the previous project's parameters, routing, and Prismveil automation. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. Undertow renders matched byte for byte at 22.05, 48, and 192 kHz after extracting the shared reverse playback. All seven factory preset WAVs matched the previous build byte for byte.

Stonefield tests verify sample alignment across the early and late partitions at 22.05, 48 and 192 kHz, stereo resampling, Decay, Pre-delay, replacement of a live IR, independent slot history, and spillover. The standalone accepted a two-second stereo WAV, kept that response when a silent WAV was rejected, and let the duplicate load its own WAV and return to the factory response independently. It also imported a full 66-slot version 30 branch and round-tripped a full 68-slot version 31 branch. REAPER restored both WAV paths and the duplicate's Decay envelope and Pre-delay. It also migrated the previous Backwash project, including the earlier routing, parameters, and Length envelope. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs matched the previous build byte for byte.

The Aureole regression test drags the physical Mode knob 24 pixels up, then 24 pixels left. Exported rigs recorded Chorus at the start, Vibrato after the first drag, and Chorus after the second. The old drag sensitivity left the selector in Chorus throughout the same test. The same gestures moved Crosswind's Start side from Left to Right and back to Left.

Terrace tests compare every band at ±12 dB against its plotted response at 22.05, 48 and 192 kHz. They verify unity at flat settings, stereo isolation and smooth gain changes. The standalone test dragged all five faders, captured the updated response curve, reset a band with a double-click and adjusted and bypassed the duplicate independently. The compact Parameters view set the duplicate's 630 Hz band to exactly +3.5 dB. A full 68-slot version 31 branch imported and all 70 version 32 slots round-tripped on branch B. REAPER restored the duplicate's 630 Hz envelope and 4 kHz gain and kept the previous Stonefield project's WAV paths, routing and automation. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs and the earlier Vector EQ renders matched byte for byte.

Ridgeline tests compare measured band gains with the plotted response at 22.05, 48 and 192 kHz and cover flat response, stereo isolation and gain automation. The 16 kHz stage passes signal through at 32 kHz and reapplies the stored gain after preparation at 44.1 kHz. The standalone test moved all ten faders, captured the changing curve, reset a fader and adjusted and bypassed the duplicate independently. With a 32 kHz JACK dummy device, the disabled 16 kHz fader kept its preset gain while the 8 kHz fader remained editable. The standalone also imported a full 70-slot version 32 branch and round-tripped all 72 slots on branch B. REAPER restored the duplicate's 1 kHz envelope and 16 kHz gain and migrated the earlier Terrace project and its automation. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. All seven factory preset WAVs and the Terrace renders matched byte for byte.

Vector tests compare the plotted biquad response with rendered impulses at 22.05, 48 and 192 kHz. The standalone test changed all three mounted knobs and captured the corresponding gain, centre and width changes. It also verified an independent cut and muted plot on the bypassed duplicate. REAPER restored both Vector slots and the duplicate's Q envelope, Frequency and Gain. The earlier Ridgeline project recalled its existing automation, and its standalone plot matched the previous screen capture pixel for pixel. Vector audio and all seven factory preset WAVs matched the previous build byte for byte. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5.

Airlock tests measure the cutoff, slope, passband and plotted response from 22.05 to 192 kHz. They also verify DC rejection, stereo isolation and smooth cutoff and slope changes. The standalone test moved the hardware cutoff from 80 to 425 Hz, changed the slope in both directions and verified the duplicate's independent 73 Hz setting and bypass. The app imported a full 72-slot version 33 branch and round-tripped all 74 slots on branch B. REAPER restored Airlock 2's slope envelope and cutoff and migrated a Vector project with its Q automation. The desktop, core and sanitizer presets passed, as did pluginval at strictness level 5. The seven factory preset WAVs and the Terrace and Ridgeline DSP regression renders matched byte for byte.

## Standalone audio continuity

Use a named JACK dummy server at 48 kHz and an isolated standalone configuration with input monitoring enabled. Select Vesper Lead. Route a continuous 110 Hz test tone with harmonics to the guitar input and capture both app outputs with a separate JACK client. Run a 60-second idle baseline at 128 frames, then run three minutes at 128 frames and two minutes at 256 frames with repeated Vesper and Ember Gain sweeps. Allow about ten seconds of idle playback before and after the sweeps.

```sh
jackd -r -n cyfrin_sustain -d dummy -r 48000 -p 128
```

Set `JACK_DEFAULT_SERVER=cyfrin_sustain` for the app and test clients. Repeat with `-p 256` for the second buffer size. Count JACK xrun notifications and frame-position gaps, and look for streaks with both stereo channels below −140 dBFS. Check both channels for nonfinite and full-scale samples, and compare output RMS across the control sweeps to verify that they reach the audio engine. The local run saves per-second capture statistics, UI event times, and server logs under `out/reports/standalone-sustain/`. See [performance](PERFORMANCE.md) for the measured results.

Dusk tests measure both Butterworth slopes, the −3 dB cutoff, unity passband, stereo isolation and smooth cutoff and slope automation from 22.05 to 192 kHz. The standalone test dragged the cutoff from 6.5 kHz to 1.078 kHz, switched slopes in both directions and confirmed that a second Dusk retained its own cutoff and bypass. The response plot moved with both controls. REAPER reopened Dusk 2 with its slope envelope and migrated a version 34 project with Airlock automation and its original routing. Standalone preset import preserved a full version 34 branch and round-tripped all 76 slots on branch B. Core, desktop and sanitizer suites passed, and the VST3 passed pluginval at strictness level 5. The seven factory preset renders and a stereo Airlock automation sweep matched the previous build byte for byte.

Cinder tests measure the resonant peak, out-of-band rejection, stereo isolation and automation smoothness at 22.05, 48 and 192 kHz. The standalone test dragged the treadle through both endpoints, checked that the plot moved with it, reset it to 50%, entered a precise value and verified the duplicate's independent bypass. The audio rack produced the expected response with either or both Cinder slots active. REAPER restored Cinder 2's two automation points and migrated a Dusk project with its routing and automation. Standalone preset import preserved the previous 76-slot branch and round-tripped all 78 slots in version 36. Core, desktop, sanitizer and pluginval level 5 passed. All seven factory preset renders matched the previous build byte for byte.

Glint tests measure soft and hard input response, sensitivity, range, attack, release, stereo isolation and the resonant peak at 22.05, 48 and 192 kHz. The standalone test adjusted all four hardware knobs and verified the duplicate's independent sensitivity and bypass. An isolated JACK test sent soft and loud signals through Glint and verified that its plot rose with the incoming level and returned to 350 Hz after release. A parallel rack test confirmed independent position readings for two instances. REAPER restored Glint 2's attack envelope and migrated a version 36 project with Cinder automation. The app imported a previous 78-slot branch and round-tripped all 80 slots in version 37. The core, desktop and sanitizer suites passed, and the VST3 passed pluginval at level 5. The seven factory preset renders and Cinder's automation sweep matched the previous build byte for byte.

Kestrel tests measure the low-pass, band-pass, and high-pass responses against the plotted curves at 22.05, 48 and 192 kHz. The suite checks stereo isolation, both cutoff limits, bidirectional sweep and release, and smooth changes in mode and resonance. The standalone test adjusted all seven physical controls and verified independent mode and bypass for Kestrel 2. Live JACK input moved the cutoff from 650 Hz to about 5.2 kHz or 81 Hz, depending on the depth setting, and the plot returned to 650 Hz after release. A parallel rack test verified independent cutoff readings for the same input signal. REAPER restored the second pedal's mode envelope and migrated the previous Glint project. Standalone preset import preserved all 80 previous slots and round-tripped an 82-slot version 38 rig. Core, desktop, sanitizer and pluginval level 5 passed. All seven factory preset renders and Glint's detector automation sweep matched the previous build byte for byte.

Aperture tests compare all four modes at 0%, 50%, and 100% Mix against the response plot at 22.05, 48 and 192 kHz. They verify stereo isolation, the notch depth and smooth frequency and mode automation. The standalone test dragged all four knobs through their controls and checked the duplicate's independent mode and bypass. A 700 Hz JACK test tone was rejected at full Mix and returned to about half its dry amplitude at 50% Mix. REAPER recalled Aperture 2's mode envelope and migrated a Kestrel project with its existing automation. Standalone import preserved the previous 82-slot branch and round-tripped all 84 slots in version 39. Core, desktop, sanitizer and pluginval level 5 passed. All seven factory preset renders and a Kestrel automation sweep matched the previous build byte for byte.

Larkspur impulse tests compare both voices at dry, blended, and wet settings to the displayed response at 22.05, 48 and 192 kHz. They verify the Body and Air ranges, stereo isolation, and smooth transitions during automation. The standalone test dragged all four hardware controls, verified that the plot followed Air, Voice and Mix, and kept the duplicate's voice and bypass independent. The recorded guitar DI passed through 0% Mix byte for byte after latency alignment, produced distinct Concert and Jumbo renders, and matched the expected blend when both instances ran in parallel. REAPER recalled the second pedal's voice automation and migrated an Aperture project with its original settings. Standalone preset import preserved the previous 84-slot branch and round-tripped all 86 slots in version 40. Core, desktop, sanitizer and pluginval level 5 passed. All seven factory preset renders matched the previous build byte for byte.

Harbor 40 tests measure clean headroom, Gain, all four tone controls, Sag, Master, stereo isolation, and continuity when switching models. The standalone test selected Harbor in Gear, moved its Gain knob, duplicated the amp and selected Vesper on the second slot. It also recalled the Harbor Clean factory preset with Ember bypassed. A recorded DI rendered the two amps independently in a parallel rack. Their sum matched the separate renders after applying the same branch blend. REAPER restored independent model selection and automation, and preserved the version 40 rig and its Larkspur automation when migrating to version 41. Older individual amp settings load as Vesper 50. The seven previous factory presets rendered byte for byte. The core, desktop and sanitizer suites passed, and the VST3 passed pluginval at level 5.

The three amplifier layouts use either one or two straight control rows, with separate renders for the bodies and moving controls. Standalone tests switched all three models, moved Vesper Depth and Harbor Headroom, toggled Sterling Bright, duplicated the amp settings, and recalled the Sterling Clean preset. DSP tests measured Depth's low-end boost, Headroom's effect on driven peaks, and Bright's high-band lift at low gain at 44.1, 48, and 96 kHz. They also checked stereo isolation and repeated model switches. REAPER restored Sterling on the second amp and migrated Harbor's existing automation without changing its normalized endpoints. All eight previous factory renders matched the previous build byte for byte. Core, desktop, sanitizer, and pluginval level 5 passed.

Fieldnote tests measure Bias-dependent harmonics, dynamic compression, continuity, and isolation between stereo channels. The standalone test clicked each of the four front-panel Power switches in both directions, switched Sterling Bright independently, and verified separate Power settings for two amp slots. It also changed Fieldnote Bias, recalled the Fieldnote Breakup preset, and toggled Power with a NAM capture active. REAPER recalled Fieldnote on the second amp with its model automation and preserved the version 42 rig's parameter values, module order, and Sterling automation when migrating to version 43. All nine earlier factory renders matched the previous build byte for byte. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries matched the tested build.

Ironwake tests measure the Tight bass cut, power-stage Resonance, input-dependent saturation, Sag, and live control changes. The standalone test operated Power and Tight in both directions, moved Resonance, and verified the second slot's independent Tight setting. REAPER recalled the second slot's model, Tight, and Resonance envelopes and preserved the version 43 rig's settings and Fieldnote automation. All ten prior factory renders matched the previous build byte for byte. Core, desktop, sanitizer, and pluginval level 5 passed.

For a recorded-input comparison, render the same DI through `vesper-clean`, `harbor-clean`, `sterling-clean`, `fieldnote-breakup`, and `ironwake-rhythm` with `build/core/cyfrin-render --render INPUT.wav OUTPUT.wav PRESET`. These rigs share the Foundry cabinet and have Ember bypassed. The comparison used hard- and soft-picked FreePats DI and Guitar-TECHS excerpts of palm mutes, chords, harmonics, bends, vibrato, and held notes. All 45 renders passed the clipping check. Match playback levels after rendering so the tests retain the original input and output levels. The FreePats takes are peak-normalized and the two pickup examples use different guitars. Live pickup switching on a single guitar, fingerstyle playing, and human listening remain manual acceptance checks. [FreePats direct guitar](https://freepats.zenvoid.org/ElectricGuitar/clean-electric-guitar.html) · [Guitar-TECHS](https://doi.org/10.5281/zenodo.14963133)

Crownline tests measure the high-frequency Chime boost, Cut with Chime enabled, bass preservation, stereo isolation, and sustained live changes at 44.1, 48, and 96 kHz. The standalone test clicked Power and Chime in both directions, dragged Cut, and verified independent settings on the second amp. REAPER restored the second amp's model, Chime, and Cut envelopes and migrated a version 44 Ironwake project with its state and automation points. All eleven earlier factory renders matched the previous build byte for byte. The core, desktop, sanitizer, and pluginval level 5 tests passed.

The flatter studio was checked at 960×680 and in 2560×1440 fullscreen. The standalone test toggled fullscreen from the toolbar and with F11, restored the original window with Escape, and exercised preset search and numeric parameters. The packaged standalone, VST3, and LV2 binaries match the final build.

Rookwell tests check both Channel mix endpoints and the midpoint, the level-dependent response to Boost, and smooth live changes. The standalone test moved the mounted Mix knob, clicked Power and Boost both ways, and verified independent Boost settings in two slots. REAPER restored the second amp's model, Mix, and Boost envelopes and migrated a version 45 Crownline project with its settings, routing, and automation points. All twelve earlier factory renders matched the previous build byte for byte. All seven amps passed the playing-response suite at 44.1, 48, and 96 kHz. Core, desktop, sanitizer, and pluginval level 5 passed, and the packaged standalone, VST3, and LV2 binaries match the tested build.

Northwick tests check that Damping affects the low band, Lead raises midrange drive, and both changes remain smooth. The standalone test adjusted Damping, switched Lead and Power in both directions, and verified independent Lead settings for two slots. The powered panel visibly lights each of the three heaters. The studio was checked at 960×680 and in 2560×1440 fullscreen, including preset search, compact scrolling, and keyboard focus. Horizontal color samples across the final header and footer were uniform. REAPER restored the second amp's model, Lead, and Damping envelopes and preserved the version 46 project's settings, rack order, and automation points. All thirteen earlier factory renders matched byte for byte. All eight amps passed the playing-response suite at 44.1, 48, and 96 kHz. Core, desktop, sanitizer, and pluginval level 5 passed, and the packaged standalone, VST3, and LV2 binaries match the final build.

Loxley tests measure Focus around 950 Hz and Cascade's larger effect on softly played signals. Both controls change smoothly and keep the channels isolated. In the standalone app, the mounted Focus knob, both positions of Cascade and Power, independent amp slots, and the Loxley Lead preset passed. All four heaters dim when Power is off. REAPER restored the new automation and preserved all parameter values, rack attributes, and amp envelopes from a version 47 project. All fourteen earlier factory renders matched byte for byte, and Loxley Lead peaked at −7.49 dBFS on the reference DI with zero full-scale frames. All nine amps passed the playing-response suite at 44.1, 48, and 96 kHz. Core, desktop, sanitizer, and pluginval level 5 passed. The standalone, VST3, and LV2 package binaries match the tested build.

Juniper tests measure Fat's low-mid lift and Bloom's brief compression after a hard attack. They also verify recovery, stereo isolation, and smooth control changes. The standalone test adjusted Bloom on the front panel, clicked both Fat and Power positions, verified independent amp slots, and recalled Juniper Blues. The editor was checked at 960×680 and 2560×1440. REAPER reopened Juniper's automation and preserved all 624 existing parameter values, routing attributes, and automation points from the version 48 Loxley project. All fifteen earlier factory renders matched byte for byte. Juniper Blues peaked at −7.01 dBFS on the reference DI with zero full-scale frames. All ten amps passed the playing-response suite at 44.1, 48, and 96 kHz. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Orison tests measure Sustain's quiet-note lift and compression, Silk's high-frequency attenuation, stereo isolation, and smooth control changes. The standalone test moved Sustain, clicked both positions of Silk and Power, verified independent amp slots, and recalled Orison Lead. The editor was checked at 960×680 and 2560×1440. REAPER reopened Orison's automation and preserved all 628 existing parameter values, routing attributes, and automation points from the version 49 Juniper project. All sixteen earlier factory renders matched byte for byte. Orison Lead peaked at −8.87 dBFS on the reference DI with zero full-scale frames. All eleven amps passed the playing-response suite at 44.1, 48, and 96 kHz. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Strata tests measure Low Drive's bass-band gain and compression, Contour's cut around 360 Hz, stereo isolation, and smooth automation. The standalone test adjusted Low Drive, clicked both positions of Contour and Power, verified independent amp slots, and recalled Strata Rhythm through preset search. The editor was checked at 960×680 and 2560×1440. REAPER reopened Strata's automation and preserved all 632 previous parameter values, routing attributes, and automation points from the version 50 Orison project. All seventeen earlier factory renders matched byte for byte. Strata Rhythm peaked at −11.40 dBFS on the reference DI with zero full-scale frames. All twelve amps passed the playing-response suite at 44.1, 48, and 96 kHz. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Marlow tests measure the Warmth tilt, 6 dB of input attenuation from Pad, clean headroom, and Pad's reduction of third-harmonic distortion with a hot input. They also check stereo isolation and smooth automation. The standalone test adjusted Warmth, clicked both positions of Pad and Power, verified independent amp slots, and recalled Marlow Clean through preset search. The editor was checked at 960×680 and 2560×1440. REAPER reopened Marlow's automation and preserved all 636 previous parameter values, routing attributes, and automation points from the version 51 Strata project. All eighteen earlier factory renders matched byte for byte. Marlow Clean peaked at −10.28 dBFS on the reference DI with zero full-scale frames. All thirteen amps passed the playing-response suite at 44.1, 48, and 96 kHz. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Alder tests measure over 30 dB of attenuation at selected frequencies across 75–800 Hz. They also verify the notch's off state, retention of frequencies outside the notch, smooth sweeps, and stereo isolation. The standalone test moved Notch Frequency, switched Notch and Power both ways, checked independent amp slots, and recalled Alder Direct. The editor was checked at 960×680 and 2560×1440. Switching the cabinet IR produced byte-identical Alder Direct renders and changed the Marlow Clean render, confirming Alder's cabinet bypass. REAPER reopened Alder's automation and preserved all 640 previous parameter values, routing attributes, and automation points from the version 52 Marlow project. All nineteen earlier factory renders matched byte for byte. Alder Direct peaked at −10.78 dBFS on the reference DI with zero full-scale frames. All fourteen models passed the playing-response suite at 44.1, 48, and 96 kHz. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Trestle tests measure low-B and low-E retention at full Drive Blend, the addition of upper harmonics, the Deep boost at 47 Hz, smooth automation, and stereo isolation. The standalone test moved Drive Blend, switched Deep and Power both ways, checked independent amp slots, and recalled Trestle Direct. The editor was checked at 960×680 and 2560×1440. Switching the cabinet IR left the Trestle Direct render byte-identical. The synthetic bass probe peaked at −12.09 dBFS with zero full-scale frames. REAPER reopened Trestle's automation and preserved all 644 previous parameter values, routing attributes, and automation points from the version 53 Alder project. All twenty earlier factory renders matched byte for byte. All fifteen models passed the playing-response suite at 44.1, 48, and 96 kHz. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Bedrock tests measure the low-frequency response at 44.1, 48, and 96 kHz and verify latency-aligned hot-swapping and stereo isolation. The standalone test selected Bedrock from Gear, duplicated it, selected Foundry on the copy, imported a custom WAV on the original, and recalled Trestle 8×10. Both compact and fullscreen views displayed the complete cabinet. REAPER saved and reopened the standalone rig with a custom WAV on the first cabinet, Bedrock on the second, and a Low cut envelope. Migration preserved all 648 parameter values, routing attributes, and automation points from the version 54 project. The Foundry IR and all twenty-one earlier factory renders matched byte for byte. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Bramble tests measure open-back low-frequency attenuation, midrange emphasis, and high-frequency roll-off at 44.1, 48, and 96 kHz. Hot-swapping preserves latency and stereo isolation. The standalone test selected Bramble through Gear and the IR menu, duplicated it, switched the second cabinet to Bedrock, and imported a custom WAV. Fieldnote Open Back recalled the expected amp, cabinet, and cuts. Compact and fullscreen views showed the whole cabinet. REAPER preserved the custom WAV, the second cabinet selection, all 648 parameter values, and two Low cut automation points in both Bramble and earlier Bedrock projects. Both earlier cabinet IRs and all twenty-two earlier factory renders matched byte for byte. Fieldnote Open Back peaked at −11.81 dBFS on the reference DI with zero full-scale frames. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Anvil tests measure sealed-box bass roll-off, low-mid retention, and the two-driver cancellation dip at 44.1, 48, and 96 kHz. Hot-swapping preserves latency and stereo isolation. The standalone test selected Anvil from Gear and the IR menu, duplicated it, switched the second cabinet to Bramble, imported a custom WAV, and recalled Rookwell Closed Back. REAPER preserved the custom WAV, cabinet model, 648 parameter values, and both Low cut automation points in Anvil and earlier Bramble projects. All three earlier cabinet IRs and all twenty-three earlier factory renders matched byte for byte. Rookwell Closed Back peaked at −12.61 dBFS on the reference DI with zero full-scale frames. The revised grille was checked at 960×680 and 2560×1440. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Windrow tests measure bass attenuation, upper-mid response, treble roll-off, latency, and stereo isolation at the cabinet level. Frequency checks run at 44.1, 48, and 96 kHz. The standalone smoke test used scripted file selections to verify Gear and IR menu selection, independent cabinet slots, a custom WAV, preset import and export, and Sterling Twin Ten. The cabinet fit at 960×680 and 2560×1440. REAPER preserved the custom WAV, cabinet model, all 648 parameter values, and both Low cut automation points in Windrow and earlier Anvil projects. The four earlier cabinet IRs and all twenty-four earlier factory renders matched byte for byte. Sterling Twin Ten peaked at −12.13 dBFS on the reference DI with zero full-scale frames. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Kindling tests measure the compact sealed cabinet's bass roll-off, midrange resonance, and treble roll-off at 44.1, 48, and 96 kHz. The cabinet switch test covers every modeled cabinet and verifies onset latency and stereo isolation. The standalone test used scripted file selections to verify Gear and IR menu selection, duplicate and independent cabinet slots, a custom WAV, preset import and export, and Fieldnote Practice. The cabinet fits at 960×680 and 2560×1440. REAPER preserved the custom WAV, independent cabinet model, 648 parameter values, and both Low cut automation points in Kindling and earlier Windrow projects. All twenty-five earlier factory renders and five earlier cabinet IRs matched byte for byte. Fieldnote Practice peaked at −10.94 dBFS on the reference DI with zero full-scale frames. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Lark tests measure low-end extension relative to Kindling, the broader midrange relative to Bramble, and treble roll-off at 44.1, 48, and 96 kHz. The all-model cabinet switch test checks onset latency and stereo isolation. The standalone smoke test used scripted file selections to verify Gear and IR menu selection, duplicate and independent cabinet slots, a custom WAV, preset import and export, and Harbor Single Ten. The cabinet fits at 960×680 and 2560×1440. REAPER preserved both cabinet slots, 648 parameter values, and both Low cut automation points in Lark and earlier Kindling projects. All twenty-six earlier factory renders and six earlier cabinet IRs matched byte for byte. Harbor Single Ten peaked at −14.99 dBFS on the reference DI with zero full-scale frames. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Crossbeam tests measure low-end extension relative to Windrow, the four-speaker interference response, and the treble roll-off at 44.1, 48, and 96 kHz. The all-model cabinet switch test checks onset latency and stereo isolation. The standalone smoke test used scripted file selections to verify Gear and IR menu selection, independent cabinet slots, custom WAV recall, and Juniper Four Ten. The cabinet fits at 960×680 and 2560×1440. REAPER preserved both cabinet slots, 648 parameter values, and both Low cut automation points in Crossbeam and earlier Lark projects. All twenty-seven earlier factory renders and seven earlier cabinet IRs matched byte for byte. Juniper Four Ten peaked at −7.40 dBFS on the reference DI with zero full-scale frames. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Coil D1 tests check near-driver weighting, upper-mid response, and treble roll-off at 44.1, 48, and 96 kHz. The cabinet hot-swap test verifies the close-mic impulse with unchanged onset latency and isolated stereo histories. The standalone test verified microphone selection, duplication, independent changes by slot, factory preset reset, and recall alongside a custom WAV. The overlay was checked at 960×680 and 2560×1440. REAPER preserved the mic selection, custom WAV path, 648 parameter values, and both Low cut automation points. The earlier version 55 Crossbeam rig preserved its original state and automation. All twenty-eight earlier presets and eight factory cabinet IRs matched byte for byte. Juniper Four Ten with Coil D1 peaked at −8.46 dBFS on the reference DI with zero full-scale frames. The CLI rejected unknown and unsupported microphone choices. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Coil D1 on-axis tests check the stronger direct arrival and the relative changes around 1.4 and 2.4 kHz at 44.1, 48, and 96 kHz. Both mic positions pass latency-aligned hot-swap and stereo isolation checks. The standalone test verified all three choices, using a different mic position in each slot, factory preset reset, and recall alongside a custom WAV. Both previews were checked in fullscreen, and the on-axis preview also fit the 960×680 layout. REAPER preserved both mic positions and the earlier angled rig with its custom WAV, including 648 parameter values and both Low cut automation points. All twenty-eight earlier preset renders, eight factory cabinet IRs, and the angled Coil D1 IR matched byte for byte. The on-axis render peaked at −8.34 dBFS on the reference DI with zero full-scale frames. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Weft R1 tests check the lower-mid response, treble damping, and the opposite-polarity rear reflection at 44.1, 48, and 96 kHz. The cabinet switch tests verify onset latency and stereo isolation for all supported microphone choices. The standalone app restored a ribbon in one cabinet slot and Coil D1 in the other, handled a custom WAV and factory preset reset, and displayed the ribbon at 960×680 and 2560×1440. REAPER retained both microphone choices, 648 parameter values, and both Low cut automation points in the new rig and the earlier two-Coil rig. All twenty-eight earlier preset renders, eight factory cabinet IRs, and both Coil D1 IRs matched byte for byte. The ribbon render peaked at −7.86 dBFS on the reference DI with zero full-scale frames. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Folio C1 tests measure its upper-mid response and extended treble relative to Weft R1 at 44.1, 48, and 96 kHz. The finite-diaphragm model and headbasket filter remain stable at 8 and 192 kHz. The all-mic cabinet switch test passes onset latency and stereo isolation checks. The standalone app restored Folio C1 and Weft R1 in separate slots and recalled a custom WAV alongside Folio C1. The condenser preview and selector were checked at 960×680 and 2560×1440. REAPER preserved both microphone selections, 648 parameter values, and both Low cut automation points in the new rig and the earlier ribbon rig. All twenty-eight earlier preset renders, eight factory cabinet IRs, and three prior mic IRs matched byte for byte. The condenser render peaked at −9.22 dBFS on the reference DI with zero full-scale frames. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the tested build.

Room 41 tests check the inverted rear-wall arrival and the later wall and ceiling reflections at 44.1, 48, and 96 kHz. They also verify stable responses at 8 and 192 kHz, aligned cabinet switching, and stereo isolation. The standalone app recalled Room 41 and Folio C1 independently, kept a custom WAV alongside Room 41, and displayed the room mic at 960×680 and 2560×1440. REAPER preserved both mic choices, all 648 parameter values, and both Low cut automation points in a Room 41 project and an earlier Folio C1 project. All twenty-eight factory preset renders, eight factory cabinet IRs, and four earlier mic IRs matched byte for byte. The room-mic render peaked at −11.17 dBFS on the reference DI with zero full-scale frames. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the verified build.

Dual-mic tests match both blend endpoints to the individual mic outputs and check linear mixing, stereo isolation, and live automation at 44.1, 48, and 96 kHz. Switching to the pair preserves the existing cabinet latency. The standalone app applied and recalled separate pairs and blend settings in both slots, restored the earlier single-mic state, rejected a blend on an unsupported cabinet, and displayed the controls at 960×680 and 2560×1440. REAPER preserved all 650 parameters and both Low cut and Mic Blend envelopes in the new project. It also preserved all 648 parameters and the Low cut envelope in the earlier project. All twenty-eight factory preset renders, eight cabinet IRs, and five single-mic IRs matched byte for byte. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the verified build.

The 25 cm Coil D1 tests measure increased pickup of neighboring speakers and the spectral changes from moving the mic to the cone edge at 44.1, 48, and 96 kHz. Both positions remain finite at 8 and 192 kHz and switch with the existing cabinet latency. The standalone app recalled both positions as single microphones and in pairs, verified custom WAV and factory preset behavior, and displayed the new overlays at 960×680 and 2560×1440. REAPER preserved all 650 parameter values and four automation points across the two envelopes in both the new project and the earlier dual-mic project. All twenty-eight factory preset renders, eight cabinet IRs, and five earlier microphone IRs matched byte for byte. Both Juniper Four Ten renders had zero full-scale frames. The CLI rejected both new microphone IDs with unsupported cabinets. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the verified build.

The mic polarity tests compare the inverted second path and the inverted blend against independent mic outputs at 44.1, 48, and 96 kHz. A latency-aligned reference verifies the gain transition in both directions. The standalone app recalled separate polarity states in both slots, copied the state on duplication, and restored older and custom WAV presets. The switch was checked at 960×680 and 2560×1440. REAPER preserved all 652 parameter values and six automation points across the Low cut, Mic Blend, and polarity envelopes in the new project. It also preserved all 650 parameters and four automation points in the earlier dual-mic project. All twenty-eight factory preset renders, eight cabinet IRs, and seven single-mic IRs matched byte for byte. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the verified build.

Mic positioning checks exercise actual mouse drags at 8.5 and 25 cm, release outside the preview, nearest-position distance changes, and independent movement when both mics share a projected position. The standalone app restored the chosen mic IDs, blend, and polarity in current and earlier preset files. A custom WAV hid the position controls. The preview was checked at 900×670, 960×680, and 2560×1440. The asset validator checks the four capsule anchors against the Crossbeam canvas. Core, desktop, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the verified build.

Mic delay tests compare positive and negative offsets against reference responses at 8, 44.1, 48, 96, and 192 kHz. They cover fractional taps, the maximum delay, stereo isolation, and queuing the latest automation target during a crossfade. The cabinet hot-swap test retains its onset with an active mic delay. The standalone run covered signed numeric entry, independent cab settings, double-click reset, mic dragging, and current and earlier preset recall at windowed and fullscreen sizes. REAPER preserved all 654 parameters and eight automation points in the new project and all 652 parameters and six points in the earlier project. All twenty-eight factory preset renders, eight cabinet IRs, and seven single-mic IRs matched byte for byte. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the verified build.

Cabinet level tests compare the stereo output during live gain changes at 44.1, 48, and 96 kHz with one and two microphones. The split-rig test checks independent levels and cabinet hot-swapping, and the bypass test checks the aligned dry signal at unity. The standalone app verified level entry, double-click reset, duplication, custom WAVs, and current and earlier rig recall at 900×670 and 2560×1440. REAPER preserved 656 parameters and ten automation points in the new project and 654 parameters and eight points in the earlier project. All twenty-eight factory preset renders, eight cabinet IRs, and seven single-mic IRs matched byte for byte. Core, desktop, sanitizer, and pluginval level 5 passed. The packaged standalone, VST3, and LV2 binaries match the verified build.

Cabinet pan tests check full left/right routing and live changes at 44.1, 48, and 96 kHz. The split-rig test checks separate, latency-aligned stereo outputs and centered mono output. The bypass test uses a hard-panned cabinet and verifies the original stereo dry signal. The standalone run verified text entry, center reset, custom IR panning, and recall of opposite pans in two split branches. The layouts were checked at 900×670 and 2560×1440. REAPER preserved the new split and its 658 parameters and twelve automation points. The earlier project retained 656 parameters and ten automation points. All twenty-eight factory preset renders, eight cabinet IRs, and seven single-mic IRs matched byte for byte. Core, desktop, and pluginval level 5 passed. The cabinet and split-rig tests passed directly in the debug sanitizer build, and the full sanitizer suite passed with `-O1`. The packaged standalone, VST3, and LV2 binaries match the verified build.

The cabinet microphone matrix checks that every supported mic move produces a distinct, finite response and preserves the aligned first arrival. The standalone run dragged a mic on all eight factory cabinets, moved one mic in an overlapping pair, and recalled both positions from an exported preset. It also checked an imported WAV and the 900×670 and 2560×1440 layouts. REAPER preserved a new Bramble mic pair through project save and reopen and retained the earlier Crossbeam split. The original eight cabinet IRs, seven earlier Crossbeam mic IRs, and twenty-eight factory preset renders matched byte for byte. A focused ASan and UBSan run rendered 528 cabinet responses from 8 to 192 kHz.

NAM cabinet tests verify metadata classification, manual bypass and override, sample-aligned serial and split output, capture replacement, and route changes before and after a split. The standalone app displayed the automatic bypass and independently recalled the override for either cabinet. REAPER preserved the override and capture path in both serial and split projects. All twenty-eight factory preset renders matched the prior build byte for byte, and the VST3 passed pluginval at strictness level 5.

The NAM library tests exercise the shared model parser, metadata, and sample-rate checks. The standalone run imported a batch, distinguished captures with identical filenames, rejected malformed and duplicate imports, and retained a favorite after restart. Search matched author metadata, the category filter exposed the rate mismatch, and both amp slots loaded from managed copies. One capture loaded with its original source temporarily moved. REAPER preserved both asset paths and the rig parameters across save and reopen. The portable and desktop suites passed, and all twenty-eight factory preset renders matched byte for byte.

NAM calibration checks covered captures with full, partial, and missing level metadata. The standalone app exported and recalled a split rig with both calibration directions enabled in the first amp and output-only calibration in the second. REAPER reopened the split and preserved its 666 parameters. An earlier version 62 project retained its previous trim behavior.

### NAM WaveNet

The `nam-wavenet` test checks a generated WaveNet's gated and ungated impulse responses, stereo isolation, 48 to 44.1 kHz conversion, and metadata. It rejects missing or extra weights, invalid coefficients, incompatible dimensions, and unsupported topologies. The same suite passed with Eigen's debug allocation guard active during inference. Both classic WaveNet examples supplied with NAM Core rendered finite stereo output with nonzero RMS at 44.1, 48, and 96 kHz. [WaveNet tests](tests/dsp/core/NamWaveNetTests.cpp)

The Linux standalone imported the NAM Core standard WaveNet example through **Add captures**, copied it to the managed library, and loaded it into a 44.1 kHz rig. The library showed **Converts 48 kHz to 44.1 kHz** and the rig reported 332 samples of DSP latency. Restarting the app restored the capture and the same latency. Native Windows, macOS, and other DAW hosts remain open. [REAPER verification](#reaper-wavenet-recall-and-latency)

### NAM A2

The `nam-a2` suite checks the impulse responses of generated Standard and Nano captures, stereo isolation, full-size selection in a two-model container, outer calibration and cabinet metadata, and rejection of malformed files. It also checks playback at 44.1 kHz with a 48 kHz source. Release and debug builds passed, including playback of NAM Core's `A2.nam` example with the debug Eigen allocation guard enabled. The upstream example produced finite stereo output at 44.1, 48, and 96 kHz in a separate inference check. For both submodels, the largest difference between Core's A2 and generic WaveNet engines stayed below 0.000001 over 16,000 input samples. [A2 tests](tests/dsp/core/NamA2Tests.cpp)

The Linux standalone imported the upstream A2 container through **Add captures**. It copied the file byte for byte, showed **Converts 48 kHz to 44.1 kHz**, and reported 332 samples of DSP latency after loading the capture. Linux REAPER 7.86 opened the same A2 file through VST3 at 44.1 kHz, retained the capture path in its plug-in state, reported 332 samples of latency, and rendered finite processed audio that differed from the dry reference. Native Windows and macOS checks remain open.

The `nam-a2-size` test switches the active amp to Nano while rendering host blocks, checks that latency stays fixed, and verifies that a duplicated amp gets its own selection. It recalls mixed sizes from a saved rig and restores Standard from an earlier rig without size metadata. A Recorder automation round trip preserves Nano and Standard events for the same capture path. The malformed-weight rejection case passed under AddressSanitizer. In the Linux standalone, the Nano selector stayed selected after restart and the 44.1 kHz rig continued to report 332 samples. Linux REAPER rendered distinct Nano and Standard audio from the same capture and source WAV at 44.1 kHz. [Size selection tests](tests/presets/NamA2SizeRecallTests.cpp)

### NAM capture preparation

Run `ctest --preset core -R '^nam-(capture-check|reamp-transport)$'` after building the core preset. The WAV checks cover signed offsets, inverted polarity, quiet DC offset, missing or disagreeing sync responses, a full-scale sample after the sync pulses, incompatible formats and lengths, and a corrupt or reused WAV. A generated take shifts the closing passage by 57 samples while its two early sync markers still agree. Transport tests verify selected-channel isolation, send attenuation, raw return, the partial final block, missing ports and device restart. [Capture check tests](tests/neural-modeling/NamCaptureCheckTests.cpp) · [Transport tests](tests/neural-modeling/NamReampTransportTests.cpp)

The file checker reported a two-sample offset and a peak of −2.9 dBFS for the original v3 WAV and the trainer's example hardware response. With the original source and a generated polarity-inverted return, the checker recovered the inserted 347-sample delay. In both cases the opening and closing passages aligned with no measured shift. These checks use local copies of the published example files. [NAM trainer examples](https://neural-amp-modeler.readthedocs.io/en/latest/tutorials/gui.html)

On Linux, the rebuilt standalone opened **Prepare NAM capture** from the amp's **Capture** menu. Both native file pickers loaded the published pair and **Check WAV pair** displayed the same offset and peak. **Back to Studio** restored the original rig view. In **Record hardware**, the send was blocked while app playback was unmuted. With both mutes set, a full capture on a virtual 48 kHz null device flagged the silent return. **Save response WAV** produced a mono 24-bit PCM WAV with 9,120,000 frames at 48 kHz. A physical amp or pedal reamp remains open.

The **Check return** case used the same virtual 48 kHz device. It refused to send with app playback unmuted and reported **Low or missing return** once both mutes were set. The transport suite runs the rehearsal through a simulated callback with a one-block delay and two known gains. It checks the raw return peak, dedicated-output isolation, phrase fades, stationary background rejection, and the near-full-scale warning. [Rehearsal implementation](src/features/neural-modeling/NamReampCheck.cpp) · [Transport tests](tests/neural-modeling/NamReampTransportTests.cpp)

The Linux standalone also completed the return check and the full 190-second capture on a private 48 kHz JACK dummy graph. A separate client returned the selected send at half amplitude with inverted polarity and 384 samples of fixture delay. The unused send remained at digital silence. The saved mono 24-bit WAV contained 9,120,000 frames. The checker measured the expected 896-sample offset, including one 512-sample JACK period, and zero closing-passage shift. All samples matched the expected delayed and attenuated signal within the PCM quantization tolerance.

With overrun reporting enabled in the rebuilt app, briefly suspending the private app during a return check produced two native driver events and displayed the dropout warning with the level readings. An uninterrupted check omitted the warning even though the driver had reported events during startup. [Device bridge](src/features/neural-modeling/NamReampDevice.cpp)

The USB-only UMC204HD opened in the Linux standalone app with input muted, at 48 kHz and a 256-sample period. The hardware capture workspace showed output channels 1 and 2 and input channel 1, matching the private test configuration. ALSA reported both streams running and closed them when the app exited. The send stayed disarmed. A cabled check of the return and the full take remains open.

### Local NAM training

Use **Capture → Prepare NAM capture → Training** in a NAM-enabled desktop build. Choose the original v3 training WAV, its recorded return, and the Python executable from a local environment with `neural-amp-modeler==0.13.0`. NAM imports Tkinter during initialization, including for this headless run. The tested Linux environment used Python 3.12 with Tk, CPU PyTorch 2.7.1, and Transformers 4.57.6. Set the epoch count, then select **Train model**. **Save .nam model** becomes available after Cyfrin can load and evaluate the export. [NAM installation guide](https://neural-amp-modeler.readthedocs.io/en/latest/installation.html)

Run `ctest --preset desktop -R '^nam-training-evaluation$'` for the native scoring regression. It evaluates a version 0.7.0 LSTM with a known delay and gain error, penalizes an incorrect alignment, and checks cancellation. A one-epoch CPU smoke run on NAM's published v3 pair exported a version 0.7.0 LSTM. The native evaluator reported an ESR of 0.9376 over 427,902 comparison samples. This run verifies the training pipeline. [Evaluation test](tests/neural-modeling/NamTrainingEvaluationTests.cpp) · [Published WAV pair](https://neural-amp-modeler.readthedocs.io/en/latest/tutorials/gui.html)

The Linux standalone Training tab reported the missing package in a Python interpreter without NAM. An interrupted run returned to idle with export disabled. A fresh one-epoch run on the published pair displayed the validation result and saved the model as `.nam`. **Capture → Load NAM capture** accepted that exact export and showed it enabled in the amp. The UI run used a virtual display and a null audio device.

After a completed training run, **Play A** auditions the aligned hardware return and **Play B** auditions the model over the same scored passage. The `nam-training-evaluation` test checks that the audition keeps the original scored samples. The `studio-tone-calibration` test checks mono monitoring, resampling and loudness matching at 44.1 kHz, playhead continuity, and isolation between workspace comparisons. [Native evaluation tests](tests/neural-modeling/NamTrainingEvaluationTests.cpp) · [Monitor tests](tests/analyzer/StudioToneCalibrationTests.cpp)

The Linux standalone trained on the published NAM pair and switched A/B while recording the monitor on a 44.1 kHz JACK dummy device. The captured output contained both sides, with identical left and right channels for the mono audition. Switching to **Check WAV files** stopped preview playback and the recorded monitor returned to silence.

To audition an existing capture, open **Training**, select its original NAM v3 WAV and recorded return, then choose **Audition saved .nam**. The saved-model regression evaluates a 44.1 kHz capture against a 48 kHz pair with a known offset, checks loudness matching, and tests cancellation and rejection of a reused WAV. The native evaluation suite checks delay compensation at both capture rates. [Saved-model comparison test](tests/neural-modeling/NamSavedComparisonTests.cpp) · [Sample alignment test](tests/neural-modeling/NamTrainingEvaluationTests.cpp)

The Linux standalone completed the saved-model path on a private display with a null audio device and the Python picker untouched. The report showed the selected model and return, the closing-passage score, and the expected +233-sample offset. A and B were available after evaluation. Selecting an incompatible `.nam` displayed the loader error and kept the prior comparison available.

The saved-model regression also exercises all seven standard capture type tags in the Training export API. It checks that the exported model reads back with its original weights, sample rate, name, and calibration. Native playback identifies the two cabinet-inclusive types. Uncategorized export retains the original bytes, and a rejected tag leaves the destination intact. [Export regression](tests/neural-modeling/NamSavedComparisonTests.cpp) · [NAM metadata schema](https://github.com/sdatkinson/neural-amp-modeler/blob/v0.13.0/nam/models/metadata.py)

On Linux, the Training panel evaluated a fixture model supplied by a simulated trainer, then saved it with **Amp + cabinet** selected. Comparing the saved JSON with the fixture verified that the export added only the cabinet-inclusive tag. The smoke test used a virtual display and a null audio device.

### NAM sample-rate conversion

DSP tests check impulse alignment at 44.1 and 96 kHz and both directions between 22.05 and 192 kHz. The converter preserved passband gain and phase within 0.002 RMS in the tested cases and held folded signals below 0.001 RMS for tones above the destination Nyquist rate. The tests also load a generated 48 kHz capture into the second amp at 44.1 and 96 kHz, verify the impulse timing through a parallel split, and confirm that clearing the capture removes conversion latency. [Converter tests](tests/dsp/core/NamRateConversionTests.cpp) · [Rack tests](tests/dsp/core/NeuralModelTests.cpp)

The Linux standalone NAM Library showed **Converts 48 kHz to 44.1 kHz** for the generated capture on virtual ALSA. Loading it raised reported rig latency from 280 to 332 samples. Switching back to the circuit amp restored 280 samples. Switching the device to 48 kHz with the capture loaded kept the capture selected and restored 280 samples. Native Windows, macOS, and other DAW hosts remain open. [REAPER verification](#reaper-wavenet-recall-and-latency)

### REAPER WaveNet recall and latency

REAPER 7.86 on Linux used the rebuilt VST3 and a private profile with Dummy Audio. A saved 44.1 kHz project restored the generated 48 kHz WaveNet capture and reported 332 samples of plug-in delay compensation. The same capture reported 280 samples at 48 kHz. During playback at 44.1 kHz with a 64-sample buffer, loading and clearing the WaveNet state changed the plug-in's reported latency from 280 to 332 and back to 280 samples. REAPER's block-rounded chain delay followed at 320, 384, and 320 samples while transport continued playing.

Offline stereo renders at 44.1 and 48 kHz placed both the positive and negative processed impulses at the exact sample positions of the no-FX reference. The 44.1 kHz render with Cyfrin's bypass engaged matched the no-FX reference sample for sample. These checks covered REAPER's compensation and project recall with a generated capture and virtual audio.

Lucent tests cover unity below the clipping threshold, harmonic generation above it, stereo isolation, the Treble shelf, Level, zero Blend, and independent instances at the existing rack latency. At 48 kHz with a 7 kHz input, the combined fourth through eighth aliased harmonics measured 12.4 dB lower than direct evaluation of the same curve. The standalone app verified all four knob drags, footswitch bypass, independent duplicate settings, and byte-identical preset recall. REAPER preserved the 676 parameters and routing for the two-instance project. Both CTest suites and pluginval level 5 passed. All twenty-eight existing factory renders matched byte for byte.

Briar tests check the difference between soft and loud attacks, even harmonics, Drive, Body, and Tone at 22.05, 48, 96, and 192 kHz. A stereo rack test checks independent Level and voicing across two instances at the existing latency. At full Drive with a 7 kHz input at 48 kHz, the combined fourth through eighth aliases measured 9.3 dB lower than direct evaluation of the same curve. The recorded DI produced distinct outputs for Briar, Ember, and Lucent. The standalone check verified four knob drags, bypass, duplication, and byte-identical recall. REAPER preserved both Briar instances and the earlier Lucent project's routing and parameter values. Both CTest suites, asset validation, and pluginval level 5 passed. All twenty-eight existing factory preset renders matched byte for byte on the recorded DI.

Keystone tests measure the mid-band centre at both Focus limits and verify that Drive compresses and adds harmonics to the selected band. They also check the dry path at 0 dB Mids, live automation, stereo isolation, and independent processing in two rack slots from 22.05 to 192 kHz. At full Drive with a 7 kHz input at 48 kHz, the summed fifth, seventh, and ninth aliases measured 12.6 dB lower than direct evaluation of the same curve. Standalone tests verified the Distortion filter, all four knobs, footswitch, independent duplicate, and preset recall. REAPER reopened both versions of the rig and restored two automation points on the second Keystone's Focus control. Both CTest suites, asset validation, and pluginval level 5 passed. All twenty-eight earlier factory presets rendered byte for byte on the recorded DI.

Redcrest tests measure the pre-clipping Tight cut, post-clipping Tone, and harmonics from both clipping stages at 22.05, 44.1, 48, 96, and 192 kHz. They cover live automation and two stereo-independent rack instances. At full Drive with a 7 kHz input at 48 kHz, the combined fourth through eighth aliases were 20.3 dB lower at 4× than with the same stages run directly at the host rate. The recorded DI measured 2.2 dB above bypass RMS at the default Level. Standalone tests verified all four knobs, footswitch, duplication, and byte-identical recall. REAPER preserved the 706-parameter Redcrest project and the earlier Keystone project, and it restored two automation points on the second Redcrest's Tight control. Both CTest suites, asset validation, and pluginval level 5 passed. All twenty-eight earlier factory presets rendered byte for byte on the recorded DI.

Rivet tests cover its linear region, symmetric and asymmetric harmonics, DC rejection, Filter range, live parameter sweeps, and stereo isolation from 22.05 to 192 kHz. A 7 kHz test at 48 kHz with Drive at 85% and Filter fully open measured 26.3 dB less combined fifth, seventh, and ninth alias energy than the same clamp and filters run at 1×. At default settings the recorded guitar DI measured 0.6 dB above bypass RMS. Standalone tests verified four knob drags, footswitch bypass, duplication, and byte-identical preset recall. REAPER preserved both Rivet instances and the previous Redcrest project, and recalled two Asymmetry automation points on Rivet 2. Both CTest suites, asset validation, and pluginval level 5 passed. All twenty-eight earlier factory presets rendered byte for byte.

Gravemark tests cover the Tight crossover, bass intermodulation, Drive harmonics, the Contour range at 820 Hz, and Presence from 22.05 through 192 kHz. They also check live parameter sweeps, stereo isolation, and independent rack instances. At 48 kHz, full Tight reduced the 80 Hz and 1.2 kHz intermodulation sidebands by 37.6 dB in the two-tone test. At full Drive with a 7 kHz input, the summed fourth through eighth aliases were 21.3 dB lower at 4× than with the same stages at 1×. The standalone app verified all five knobs, footswitch bypass, duplication and preset recall. REAPER preserved both Gravemark instances, the earlier Rivet project, and the second Gravemark's Contour automation. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight factory presets and an automated stereo Redcrest render at five sample rates matched the prior build byte for byte.

Slagline tests verify Drive harmonics, a selective low cut from Tight, the full 18 dB Scoop at both frequency limits, Edge, live parameter sweeps, and stereo isolation from 22.05 through 192 kHz. At full Drive and Edge with a 7 kHz input at 48 kHz, 4× processing measured 15.7 dB less combined fifth, seventh, and ninth alias energy than the same stages at 1×. The recorded DI measured 0.8 dB above bypass RMS at the default Level. Standalone tests verified all six knobs, footswitch bypass, independent duplicate settings, and byte-identical preset recall. REAPER preserved both Slagline instances and recalled Mid Frequency automation on Slagline 2. The earlier Gravemark project re-saved in version 71 with identical routing and parameter values despite host rounding of the new pedal's defaults. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight existing factory presets rendered byte for byte.

Quill tests measure gated and sustained note decays, bias recovery after a loud attack, Fuzz harmonics, Tone range, silent bias sweeps, and stereo isolation from 22.05 through 192 kHz. At 48 kHz, a 7 kHz input with full Fuzz and Tone and 72% Bias measured 18.0 dB less combined fourth through eighth alias energy at 4× than at 1×. The recorded DI measured 1.0 dB above bypass RMS at the default Level. Standalone tests verified all four knobs, footswitch bypass, independent duplicate settings, and byte-identical preset recall. REAPER preserved both Quill instances and the earlier Slagline project, and recalled Bias automation on Quill 2. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight existing factory presets rendered byte for byte.

Patina tests verify cleanup at quieter input levels, the second harmonic increase as Temperature rises, thermal recovery after sustained input, Tone, silent parameter sweeps, and independent stereo instances. At 48 kHz, a 7 kHz input with full Fuzz and Tone at 24 °C measured 23.3 dB less combined fourth through eighth alias energy at 4× than at 1×. The recorded DI measured 0.13 dB below bypass RMS at the default Level. Standalone tests verified four knob drags, footswitch bypass, duplication, and byte-identical preset recall. REAPER preserved both Patina instances and the earlier Quill project, and recalled Temperature automation on Patina 2. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight existing factory presets rendered byte for byte.

Halation tests verify the symmetric fuzz at 0% Octave, the even harmonics at 100%, and the equal midpoint blend from 22.05 through 192 kHz. The rectifier yields 160 and 780 Hz products from 310 and 470 Hz inputs. Tests also check Fuzz, Tone, continuous blend automation, stereo isolation, and independent rack settings. At 48 kHz, a 5.5 kHz input with Fuzz, Octave, and Tone fully open measured 27.6 dB less combined sixth, eighth, and tenth alias energy at 4× than at 1×. The recorded DI measured 1.5 dB below bypass RMS at default Level. Standalone tests verified the four knobs, footswitch bypass, duplication and byte-identical recall. REAPER restored both Halation instances, Octave automation on Halation 2, and the earlier Patina project. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight existing factory presets rendered byte for byte.

Filament tests measure increasing harmonics as input rises, both Bias limits, Tone, silent parameter sweeps, and independent stereo settings from 22.05 through 192 kHz. At 48 kHz, full Sag made a quiet note after a loud burst about 5.8 dB quieter before the supply recovered. Across the normalized plate-solver range, the maximum load-line residual was below 0.000005. A 7 kHz input at 48 kHz with full Drive and Tone measured 22.3 dB less combined fourth through eighth alias energy at 4× than at 1×. The recorded DI measured 1.5 dB below bypass RMS at default Level. Standalone tests verified five knob drags, footswitch bypass, independent duplicate settings, and byte-identical recall. REAPER restored both Filament instances, Sag automation on Filament 2, and the earlier Halation project. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight existing factory presets rendered byte for byte.

Oxide tests measure compression, odd harmonics, playback head bump, high-frequency loss, and history-dependent response from 22.05 through 192 kHz. At 48 kHz, full Bump added 8.0 dB at 95 Hz and full Wear reduced 5.5 kHz by 7.4 dB relative to minimum Wear. The recorded guitar DI measured 0.15 dB above bypass RMS at the default Level. Standalone tests verified all four knobs, footswitch bypass, independent duplicate settings, and byte-identical preset recall. REAPER restored both Oxide instances, Bump automation on Oxide 2, and the earlier version 76 Filament project. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight existing factory presets rendered byte for byte.

Daybreak tests cover quiet-note linearity, asymmetric clipping on stronger input, Headroom independent of clean gain, selective bass gain, Tone, and independent stereo instances from 22.05 through 192 kHz. At 48 kHz, a 7 kHz input with full Drive and minimum Headroom measured 22.6 dB less combined fourth through eighth alias energy at 4× than at 1×. The recorded guitar DI measured 0.26 dB above bypass RMS at the default Level. Standalone tests verified four knob drags, footswitch bypass, independent duplicate settings, and byte-identical preset recall. REAPER restored both Daybreak instances, Headroom automation on Daybreak 2, and the earlier version 77 Oxide project. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight existing factory presets rendered byte for byte.

Phosphor tests cover the soft knee, stereo-linked gain, Attack, Threshold, parallel Mix, and Makeup from 22.05 through 192 kHz. At 48 kHz, the compressor retained 3.09 dB of gain reduction 280 ms after a two-second burst and 0.51 dB after a 35 ms burst of the same level. The default Makeup brought the recorded DI within 0.05 dB RMS of bypass. The rig tests verified independent readings and clearing on bypass. A desktop test drove the actual hardware view with synthetic audio, read 12.0 dB on the gain-reduction meter, and verified the display reset on host bypass. Standalone tests verified all four knobs, footswitch bypass, duplication, and byte-identical preset recall. REAPER restored both Phosphor instances, Threshold automation on Phosphor 2, and the earlier version 78 Daybreak project. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight existing factory presets rendered byte for byte.

Latch tests cover linked stereo gain, the feedback compression ratio, Attack and Release at their limits, the 1:1 setting, parallel Mix, and Makeup from 22.05 through 192 kHz. At 48 kHz, a step to 0.5 at 20:1 and −25 dB Threshold produced 18.0 dB of reduction after 0.5 ms at minimum Attack and 2.76 dB at maximum Attack. The recorded DI measured 0.24 dB below bypass RMS at default settings. Rig tests verified separate Latch and Phosphor meter readings and clearing on bypass. A desktop test drove the meter with synthetic audio and verified its 14.3 dB reading and reset on host bypass. Standalone tests verified all six knobs, footswitch bypass, duplication, and byte-identical preset recall. REAPER restored both Latch instances, Ratio automation on Latch 2, and the earlier version 79 Phosphor project. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight existing factory presets rendered byte for byte.

Longleaf tests measure note extension, unity on strong attacks, Bloom timing, the gradual Floor transition, stereo linking, and Level from 22.05 through 192 kHz. At default settings, a 220 Hz tone with a 280 ms exponential decay stayed above −40 dBFS about 361 ms longer. Default Level measured 0.08 dB above bypass RMS on the recorded guitar DI. Rig tests verified independent boost readings and clearing on bypass. A desktop test fed synthetic audio through the actual view, checked the 18.4 dB Boost reading against the engine value, and confirmed that host bypass cleared it. Standalone tests verified all four knobs, footswitch bypass, duplication, and byte-identical preset recall. REAPER restored both Longleaf instances, Bloom automation on Longleaf 2, and the earlier version 80 Latch project. Core and desktop CTest, asset validation, and pluginval level 5 passed. All twenty-eight existing factory presets rendered byte for byte.

The Recorder test feeds the standalone processor at 48 kHz and compares both saved 24-bit WAVs against the input and output taps. It verifies that paused frames are omitted, mono DI plays on both outputs, and the processed take plays at a different device sample rate. It also exercises saving an in-flight block after a device disconnect, preserving a take after a buffer overrun, and preserving the last take when a new recording contains no audio. The Linux standalone smoke test used synthetic audio through a virtual ALSA device to record, pause, resume, save, and audition a matching WAV pair with waveform previews.

Live Recorder waveform tests verify peak accumulation during recording, frozen preview length on Pause, correct resumed samples, the count-in boundary, and compaction within fixed capacity. The Linux standalone smoke test saw both lanes grow, freeze, and resume, switched the waveform color during capture, and verified the handoff to previews of the saved Dry DI and Processed WAV pair.

Practice tests import WAV and FLAC, verify the independent guitar and backing levels, check mono downmix and stereo playback, and exercise pause, resume, seek, rewind, and end of file. An invalid import preserves the active track. A device change to 44.1 kHz preserves the loaded track and its position. A standalone processor test records guitar while the backing track plays and verifies that the monitor meter sees the backing track and that both guitar files exclude it. The Linux standalone smoke test imported a WAV, sought by clicking the waveform, played it, and checked the Practice workspace at normal and compact window sizes.

The A/B test verifies five sample-accurate stereo repeats across 257-frame callbacks, including the short edge fades. It checks marker validation, playhead wrapping after a change to 44.1 kHz, rewinding to A, clearing the marks, and importing a replacement track. The standalone recording isolation test uses a looping backing track. The Linux standalone smoke test exercised waveform dragging, Set A and Set B, toggling and clearing the loop, and reopening Practice at 905×665.

The linked recording test cues a synthetic stereo 44.1 kHz MP3 at 0.8 seconds and checks resampled output on the first captured block at 48 kHz. An invalid MP3 leaves the valid track loaded. Pause and stop hold the playhead, resume advances it on the first block, and a subsequent unlinked take keeps the backing track stopped. The saved DI and processed WAVs with silent guitar input have two captured blocks and contain no backing audio. The MP3 fixture contains 440 and 660 Hz tones encoded at 128 kbps. The Linux standalone smoke test imported an MP3 in Recorder, chose a blue waveform, recorded over a loop, paused and resumed, saved a matching WAV pair, and checked the shared markers and color in Practice and in Recorder at 905×665.

The metronome tests verify the four-beat accent, stereo centering, and click timing at 137.5 BPM with variable callback sizes at 44.1 and 96 kHz. They also cover mono playback, a mid-beat tempo change, tap intervals, mute and device release. The standalone processor test confirms the click reaches the output meter and stays out of both saved WAVs and take audition. The Linux desktop smoke test entered a BPM, changed it with Tap, and checked the metronome with a looping backing track at the default size and at 905×665.

The Recorder test verifies that a four-beat count ending 112 samples into a callback saves only the remaining 144 samples in each WAV. The standalone processor test measures all eight beats of a two-bar count with Practice click off, changes the standalone tempo during the count, and verifies that guitar capture and linked backing playback start on the same sample. It checks that both guitar files exclude the click and backing track and that canceling a subsequent count preserves the WAV pair. The Linux standalone smoke test canceled a two-bar lead-in, completed a new counted take with linked MP3 playback, and checked the saved WAVs and the Recorder layout at 905×665.

Run the tuner regression with `ctest --preset desktop -R '^tuner$'`. Harmonic probes spanning low B0 to E6 at input rates from 8 to 192 kHz resolve within three cents. Additional cases reject noise and silence, clear old readings across activation and device changes, and verify that the dry input is detected while the metronome and a looping MP3 play. The Linux smoke test displayed a synthetic low E at −17.5 cents with a looping WAV at normal size and at 905×665, then closed and reopened the tuner.

Synthetic open E2, A2, D3, G3, B3, and E4 with a dominant second harmonic resolve to the intended octave within one cent at 44.1 and 48 kHz. The earlier detector failed this regression by choosing the shorter period. A synthetic 110 Hz input in the Linux standalone displayed **A2**, **0.0 cents**, and **A4 = 440 Hz** at 1380 × 845 and 905 × 665. Physical guitar and audio-interface comparisons remain open.

The shared tuner regression checks that a second display preserves the current note and that closing one display keeps the remaining display active. In the Linux standalone, the footer tuner displayed an in-tune A2 at 110 Hz in Studio, Practice, Recorder, and Live. The panel and footer controls fit after resizing to 905 × 665. The Linux footer icon check verified the Spectrum analyzer, Oscilloscope, and Chromatic tuner tooltips and panel toggles at 1380 × 850, and confirmed the icons and adjacent controls fit at 905 × 720. Native Windows and macOS footer layout checks remain open.

Backing-track speed tests verify source-time advancement at 50% and 150%, a live stereo speed change after a seek, loop wraps at 150%, and preservation of speed when a device or file changes. The MP3 pitch fixture checks that 50% and 150% shift the 440 Hz channel to 220 Hz and 660 Hz within 2 Hz. The linked count-in test uses 75% speed and verifies that the backing and guitar take still start on the same sample. The Linux standalone smoke test changed a running loop to 75% in Practice, opened Recorder at the same speed, and verified the saved guitar WAV pair and the control at 905×665.

With Keep pitch enabled, the MP3 fixture retained its 440 Hz and 660 Hz channel tones within 2 Hz at 50% and 150% speed, including playback through 44.1 and 48 kHz devices. The tests also check end of file, loop timing, holding the playhead while changing pitch modes, and cue alignment on the first captured block after count-in. The Linux standalone smoke test enabled Keep pitch on a running loop at 90%, carried the setting into Recorder, and saved a linked take.

Transposition tests measure both stereo tones within 2 Hz of their targets, including a seven-semitone shift at normal speed and octave shifts at the 50% and 150% speed limits. They verify source-time progress, mode changes, loop wraps, and alignment with the first recorded sample after count-in. The Linux standalone smoke test played a loop at 75% with Keep pitch and +1 semitone, then opened Recorder, captured the guitar over the transposed backing, and checked the compact layout at 905×665.

The saved-take browser test scans two recordings after the writers have closed and checks their order, frame counts, and sample rate. It also checks an absent destination, a partial pair, mismatched lengths, a truncated WAV, and an unreadable stem. The Linux standalone smoke test recorded two takes, relaunched the app, reopened the folder, auditioned both stems of the older take, and verified that Refresh preserved the selection used by Show take files. The compact layout was checked at 905×665 with a backing track loaded.

The export regression decodes both 24-bit WAV and FLAC pairs and compares every sample to the saved take. It also checks 16-bit WAV and FLAC exports of individual stems, verifies file length, channels, and sample rate, and exercises repeated exports and cleanup when one stem is missing. The Linux standalone smoke test exported both stems as 24-bit FLAC and the DI as 16-bit WAV, inspected the exported headers, and used Show last export to reveal the WAV folder. The export controls were checked at 905×665.

The reamp regression compares a 44.1 kHz reamped WAV against the live processor at the same rate after compensating for latency. The rig includes a custom cabinet IR, Low Latency convolution, two parallel delay stages, and a through-zero flanger. The test changes the live rig and tempo after taking the snapshot, verifies the aligned tail, and checks cleanup when the IR is missing. The Linux standalone smoke test rendered the same take with the rig active and with global bypass, checked the bypassed output against the DI, revealed the second render, and checked the controls at 905×665.

Reamp audition tests check saved links to external folders, automatic discovery of older sibling renders, duplicate links, and handling of missing or truncated files. They verify session-only playback when link storage is unavailable and compare the audition audio with the selected WAV. The Linux standalone smoke test created two versions, linked an older render from another folder, relaunched, and auditioned a linked version. It also checked the version selector and aligned waveforms at 905×665.

Practice mix tests compare the saved stereo WAV with the monitor mix, verify independent guitar and backing levels, and check that the original guitar stems preserve their taps. They also cover the count-in boundary inside a block, pause and resume, metronome isolation, disabled mix saving, and preserving an in-flight block after a mono device disconnect. The Linux standalone smoke test recorded over a looping MP3, paused and resumed, verified three 24-bit WAVs at the same sample rate and length, and auditioned the saved mix after relaunch. The controls were checked at 905×665.

Practice session tests save while the backing track is playing, move the whole session folder, and restore the track, cue, active loop, speed, transposition, pitch mode, and monitor levels before an audio device is prepared. They verify paused reopening, playback after device setup, restoring disabled loop markers, and preserving the current session after malformed data, missing audio, or out-of-range loop marks. The Linux standalone smoke test reopened a moved session after relaunch, played from the restored settings, and verified the shared Recorder panel and compact Practice layout at 905×665.

The relink test moves only the backing audio. It verifies that an unreadable or too-short replacement leaves the active track playing and keeps the recovery action available. A valid replacement restores the saved cue, loop, playback settings, and levels. The Linux standalone smoke test exercised an invalid selection, relinked a renamed WAV, confirmed the session file stayed unchanged until Save session, and reopened the new link after relaunch. The missing-audio control was checked at 905×665.

The looper tests cover stereo capture and mixing across variable block lengths, exact wrap timing, seam fades, signal limiting, and automatic playback at the 30-second boundary inside a callback. They verify Stop, Clear, same-rate device reconnection, and clearing on a rate change. Processor tests verify that the click stays out of the loop, the loop enters the optional practice mix, and saved-take audition stops and preserves it. The Linux standalone smoke test recorded and played a loop, returned to the rig while it played, recorded its monitor audio into a practice mix, stopped, replayed, and cleared it. The Looper controls were checked at 905×665.

Overdub tests compare both audio channels through partial edits across storage pages and repeated loop wraps. They verify that Undo fades to the previous pass while preserving the playhead and restores the prior samples exactly. They also verify Undo on a stopped loop after a same-rate device reconnect. The Linux standalone smoke test committed and undid an overdub during playback, stopped and undid a second pass, and checked the transport at 905×665.

Redo tests verify the transition back to the restored pass, exact restoration of both channels, and unchanged playback position. They cover restoring a pass while stopped during saved-take audition, preserving history across a same-rate reconnect, and invalidating Redo after a new overdub or Clear. The Linux standalone smoke test verified the Undo and Redo buttons during playback and while stopped at 905×665.

Loop level tests verify independent stereo attenuation, smooth mute while the playhead advances, and overdubbing at the mute setting. A standalone routing test compares the selected playback level with the output meter and practice mix WAV. The Linux smoke test exercised numeric level entry and the mute endpoint while playing, including a compact window.

Bar quantization tests verify the standalone tempo handoff and sample-accurate switching from recording to playback inside an audio block. They cover fractional bar lengths, tempo changes after Record, Play at an exact boundary, immediate Stop while a bar end is queued, and the last whole bar within the recording limit. In the Linux standalone smoke test, setting Practice to 30 BPM queued an eight-second loop and the compact window showed it playing at the same length.

Tempo sync tests check stereo interpolation, playhead continuity across BPM changes, fractional timing across loop wraps, original-speed overdubs, and unchanged speed for an incomplete bar. The Linux standalone smoke test changed Practice from 30 to 60 BPM while an eight-second loop played, checked the four-second synchronized loop at 905×665, and toggled Tempo sync off to restore eight-second playback.

Loop export tests check that incomplete recordings and active overdubs cannot be copied, and that Undo and Redo select the right audio across storage pages. They verify the WAV's original sample rate, stereo channels, 24-bit depth, loop duration, and seam fades. The Linux standalone smoke test saved an audible WAV with the loop monitor muted during playback and checked the compact export controls at 905×665.

Footswitch tests send MIDI CC events through the standalone processor and verify opt-in behavior, precise event positions, ignored releases, record and playback, overdub commit, Stop, Undo, Redo, and queued bar ends. The Linux standalone smoke test used a temporary ALSA MIDI port and exported the resulting stereo WAV.

MIDI Learn tests check CC and Note On assignment, channel matching, reserved CC 102, duplicate reassignment, cancellation, and default reset. The learning press leaves playback and capture alone. Tests verify assignment serialization and rejection of malformed data. The Linux standalone smoke test learned CC 74 and CC 76 on a virtual ALSA controller and used both assignments after relaunch.

Rig MIDI tests verify that a learning press leaves bypass unchanged, learned presses update the existing parameters, and two queued presses cancel. They check independent duplicate effect slots, removal, and transfer of an assignment from the Looper to the rig. The Linux standalone smoke test learned rig bypass and Ember on a virtual ALSA controller, used both after relaunch, and verified migration of an older Looper binding.

Program Change tests verify factory rig recall outside the audio callback, restoration of cabinet selection and routing, continued loop playback, and unchanged plug-in program behavior. A Linux standalone smoke test sent programs 1, 17, and 23 over a virtual ALSA MIDI port and verified that unassigned program 127 preserved the selected preset.

User preset Program Change tests verify bounded file validation, restored settings, missing-file recovery, and recall of a rack with duplicate noise suppressors in its second membership word. The rack encoding suite checks migration from the previous layout and the full current slot mask. A Linux standalone smoke test assigned Sweet Child Lead to program 24, recalled it through virtual ALSA MIDI before and after restart, checked the on-screen failure and recovery when moving the preset file, and verified that clearing removed the assignment from settings.

Wah expression tests check learning from low CC values, channel filtering, coalesced updates outside the audio callback, full-range control, independent duplicate slots and bypass state, saved assignments, reassignment, and ignored movements after clearing an assignment or removing the wah. A Linux standalone smoke test imported Sweet Child Lead, learned CC 11 via virtual ALSA MIDI, restored it after restart, and checked the displayed sweep and saved Position at both endpoints. Clearing the mapping held Position at the last value.

Headland tests verify unity and mute, the halfway audio taper, smooth level changes at 44.1 and 96 kHz, and stereo tracking through two serial instances. State tests cover independent MIDI channels, effect-preset transfer, full rig recall, and version 82 compatibility when Headland is absent. The Linux standalone smoke test inserted Headland, dragged its treadle to heel, verified 0% in an exported preset, learned CC 7 through virtual ALSA MIDI, and swept both endpoints across an app restart.

Breakline DSP tests verify the soft-knee response, stereo linking, unity above threshold, ratio below threshold, attenuation cap, independent attack and release, and per-slot gain-reduction meters. State tests verify effect-preset transfer, independent controls and bypass in both slots, and version 83 migration. Stillwire DSP tests verify rejection of both mains frequencies and their first two harmonics, high-frequency hiss reduction, and preservation of 220 Hz fundamentals and strong attacks. A Linux standalone smoke test inserted both pedals, dragged Breakline’s Threshold and Range and Stillwire’s Hiss, checked the meters, toggled Breakline’s physical footswitch, and verified the settings in the exported rig.

### Stonewall verification

The limiter DSP tests check stereo linking, unity below the ceiling, immediate control of either channel's first over-ceiling transient, and release at 44.1, 48, and 96 kHz. The tests also check the level and gain-reduction meter of each slot in a two-limiter rack, plus meter reset during rig bypass. The processor suite checks independent parameter recall and effect preset transfer, preserves bypass, and reopens a version 84 rig containing Breakline.

The Linux standalone smoke test added Stonewall from Dynamics, dragged all three knobs, switched bypass from the physical footswitch, and checked all four values in the exported version 85 preset. The stage showed both vertical cables and the Gear tile showed the cable-free preview.

### Liftline verification

Clean boost tests check unity at 0 dB, linear gain through 24 dB, smooth automation at 44.1, 48, and 96 kHz, stereo balance, and independent gain and bypass for duplicate slots. Processor tests check effect preset transfer, an existing version 85 rig with both split branches in use, and a version 86 rig with all 128 positions saved in one branch.

The standalone smoke test added Liftline from Gear, dragged Boost, operated the physical footswitch, and verified both settings in the exported version 86 rig. The stage and preview used the compact photographic shell.

### Seaglass verification

The analog chorus tests measure its 8 ms centered tap, wet bandwidth, Tone control, and level-dependent peak rounding. They check independent channel history, moving delay, smooth automation from 22.05 to 192 kHz, and unity at zero Mix. Processor tests cover duplicate slots in a third rack membership word, state recall, and rejection of a third word in a version 86 rig.

The Linux standalone smoke test found and added Seaglass from Gear, dragged Rate and Tone, switched bypass using the hardware footswitch, and verified those changes in the exported version 87 rig. The stage showed both vertical cables and the Gear tile showed the cable-free preview.

### Halocline verification

Dimension chorus DSP tests cover the 6.75 ms and 11.25 ms taps, stereo spread from a mono input, invariant mono fold-down as Width changes, the dry signal at zero Mix, and smooth automation from 22.05 to 192 kHz. Processor tests cover separate settings and bypass for both slots, effect-preset transfer, and version 87 and 88 recall.

The Linux standalone smoke test found Halocline in Gear, added it, dragged Depth, Width, and Mix, and toggled bypass with the footswitch. All four changes were verified in the exported version 88 rig. The stage had straight cables and jack labels inside the faceplate, with a gap above the control legends. The Gear preview was cable-free.

### Nullwake verification

DSP tests measure the swept tap ahead of and behind the 2 ms dry tap from 22.05 to 192 kHz. They cover cancellation where the taps meet, channel isolation, continuous automation, and both bypass timing paths. Routing tests check compensation when splitting through-zero stages across branches and when inserting or removing a slot. Processor tests cover latency reporting, undo, per-slot effect presets, and version 88 and 89 recall. The Recorder regression compares a 44.1 kHz reamp through a low-latency split rig containing Nullwake against the live processor.

The Linux standalone smoke test found Nullwake in Gear, dragged all four knobs, switched its footswitch, and verified those changes in the exported version 89 rig. The footer rose from 280 to 368 samples at 44.1 kHz on insertion and retained 368 samples in pedal bypass. The stage showed both vertical cables, and the Gear tile showed the cable-free preview.

### Facet verification

Impulse spectra measure three, four, and six notches at equal Mix for the six-, eight-, and twelve-stage settings. DSP tests check stereo separation, smooth stage changes, feedback decay at both polarities, and exact dry output at zero Mix from 22.05 to 192 kHz. Processor tests cover discrete host choices, independent settings and bypass in both slots, effect-preset transfer, and version 89 and 90 recall. The phaser retains the existing rig latency.

The Linux standalone smoke test found Facet in Gear, dragged all six knobs, selected twelve stages, and toggled the footswitch. The exported version 90 rig contained all of those changes. The stage used the wide photographic shell with vertical cables, and the Gear thumbnail showed the cable-free preview.

### Daymark verification

DSP tests measure independent stereo first echoes at the same interval, four synchronized subdivisions, and the two-second quarter note at 30 BPM. They verify damping on later repeats, opposing modulation, and continuous time automation at maximum feedback from 22.05 to 192 kHz. The shared tail tests exercise footswitch spillover, removal, and immediate undo. Processor tests verify independent manual and synced timing, effect-preset transfer, and version 90 and 91 recall.

The Linux standalone smoke test found Daymark in Gear, dragged all five hardware knobs, selected dotted-eighth sync, tapped a new tempo, and switched bypass with the footswitch. The exported version 91 rig retained all of those settings. The stage showed both vertical cables, and the Gear thumbnail was cable-free.

### Crestline verification

DSP tests measure both shelves and the broad middle band, then compare the combined plotted response against rendered impulses at 22.05, 48, 96, and 192 kHz. They also check reciprocal cut and boost, stereo isolation, flat-state unity, and smooth gain automation. Processor tests cover independent gains and bypass, effect-preset transfer, and version 91 and 92 recall.

The Linux standalone smoke test found Crestline in Gear, dragged all three knobs, confirmed the plot changed, and toggled bypass from the footswitch. The exported version 92 rig retained the three gains and bypass. The front-facing stage kept both cables vertical, and the Gear preview was cable-free. The bypassed plot and hardware were also inspected at 960×680.

### Rootline verification

DSP tests measure both down-octave voices on harmonic-rich input between 22.05 and 192 kHz. They verify independent stereo tracking, immediate dry output, pitch changes from 41.2 to 880 Hz, quiet release, and the harmonic response of Tone. Processor tests verify independent voice levels, effect-preset transfer, latency reporting, and version 92 and 93 recall.

The Linux standalone smoke test selected the Pitch filter, found Rootline, moved all four knobs, and toggled the footswitch. The exported version 93 rig retained all the changes. The stage showed straight vertical cables, and the Gear preview was cable-free.

### Switchback verification

DSP tests measure upward and downward transposition and fine tuning from 22.05 to 192 kHz. They verify stereo phase preservation, a sample-accurate dry path, smooth live pitch changes, and attenuation above the wet anti-alias cutoff. Processor tests cover independent pitch and Mix settings, effect-preset transfer, validation of discrete controls, and version 93 and 94 rig recall.

The Linux standalone smoke test found Switchback under the Pitch filter, dragged Shift, Fine, and Mix, and switched bypass with the footswitch. The version 94 export retained those settings. The stage showed both vertical cables, and the Gear preview was cable-free.

### Twinrail verification

DSP tests measure the opposing pitches at 9 and 30 cents from 22.05 to 192 kHz and track one-cent offsets on sustained low E and A tones. They check the wet mono balance with a mono source, stereo isolation, exact dry output, and continuous automation. The Switchback pitch tests also exercise the shared fractional grain alignment. Processor tests verify independent tuning, Width, Mix, effect-preset transfer, and version 94 and 95 recall.

The Linux standalone smoke test selected Twinrail under Pitch, moved Detune, Width, and Mix, and switched bypass using the footswitch. The version 95 export retained those changes. The front-facing stage showed vertical cables, and the Gear preview was cable-free.

### Keyline verification

DSP tests verify scale intervals, octave wrapping, changes of key on a held note, natural minor tracking on a right-only input, and dry output on chromatic notes. Tests measure the resulting harmony from 22.05 to 192 kHz. A pre- and post-refactor comparison produced identical Rootline samples for 314,460 stereo frames at 22.05, 48, and 192 kHz. Processor tests cover independent keys and scales, effect-preset transfer, bypass, and version 95 and 96 recall.

The Linux standalone smoke test found Keyline under Pitch, selected a new key in the stage header, changed Scale, Interval, and Mix on the pedal, and toggled bypass using the footswitch. The exported version 96 rig retained those settings. The stage showed both vertical cables, and the Gear preview was cable-free.

### Switchyard verification

DSP tests measure both two-octave endpoints and intermediate treadle pitches from 22.05 to 192 kHz. They also check reversed travel, stereo separation, and exact dry audio at a neutral pitch or zero Mix. Processor tests exercise separate MIDI assignments for two treadles, effect-preset transfer, endpoint validation, and version 96 and 97 rig recall.

The Linux standalone smoke test found Switchyard under Pitch, adjusted Heel, Toe, Mix, and the treadle, and toggled the footswitch. Reopening and re-exporting the rig retained all five changes. The front-facing stage showed straight vertical leads, and the Gear and signal chain previews were cable-free.

### Chordline verification

DSP tests measure all six notes of two guitar chord voicings after shifts of −12, −5, +7, and +12 semitones at 22.05, 48, 96, and 192 kHz. They check stereo phase, dry and bypass latency, suppression of frequencies shifted above Nyquist, and alignment when two Chordline instances share parallel routing with a through-zero flanger. Processor tests exercise independent controls and bypass, effect-preset transfer, host latency on insertion and removal, and version 97 and 98 rig recall.

The existing 48 kHz direct guitar fixture rendered at all four intervals with the original frame count, finite stereo output, and peaks below 0.35. Real-time guitar listening and closer low-register voicings remain open.

The Linux standalone smoke test found Chordline under Pitch, moved the Shift and Mix knobs, and toggled bypass with the footswitch. The displayed latency stayed fixed during bypass, and reopening and re-exporting the rig restored both settings and bypass. The stage showed vertical leads and the Gear preview was cable-free.

### Frostline verification

DSP tests arm Hold in silence, capture a three-note stereo chord, and compare each held note at the start and after several seconds at 22.05, 48, 96, and 192 kHz. They check that later notes stay outside a latched capture, that release reaches exact dry output, and that rearming can take a new note. Parallel routing and bypass tests verify immediate dry audio with the existing rig latency. The Chordline suites also exercise the shared spectral frame processing.

With the existing 48 kHz direct guitar fixture, a held passage sustained for three seconds after input stopped. The first- and third-second RMS values were 0.113 and 0.110, with a peak of 0.270.

Processor tests simulate MIDI Learn, check two independent Frostline instances, preserve transient Hold during effect-preset transfer, and round-trip version 98 and 99 rigs. The Linux standalone smoke test fed a virtual audio device after arming Hold, verified the capture LED and sustained output after the source stopped, and released the hold. It also verified both knobs, independent bypass, and that the exported rig reopened ready for a new capture.

### Dawnrise verification

DSP tests check 30 ms, 350 ms, and 2 s attack ramps at 22.05, 48, 96, and 192 kHz. They also test stable gain on a sustained chord, retriggering after an accent or short gap, stereo linking, threshold behavior, and dry and bypass latency through the parallel rack. Processor tests check independent settings and bypass, effect-preset transfer, and version 99 and 100 rig recall.

On the existing 48 kHz guitar DI fixture, the default swell reduced the first 50 ms of the measured attack by 31.7 dB RMS relative to dry. The Linux standalone smoke test adjusted all three hardware knobs, verified the footswitch and fixed rig latency, and reopened and re-exported the version 100 preset with those settings. The front-facing stage showed vertical cables, and the Gear preview was cable-free.

### Howlback verification

DSP tests measure the fundamental, octave, and octave-plus-fifth feedback from a synthesized guitar note at 22.05, 48, 96, and 192 kHz. They check gradual onset, pitch following through a bend and a newly picked note, release after muting, stereo isolation, a bounded wet peak, and the dry path and latency through a parallel rack. Broadband noise stays dry in the test. Processor tests cover independent settings, effect-preset transfer, harmonic validation, and version 100 and 101 rig recall.

With the existing 48 kHz guitar DI fixture, the added feedback voice peaked at 0.081 full scale at the default settings and returned to silence after muting the input. The Linux standalone smoke test adjusted all three knobs, selected octave plus fifth, toggled bypass, and confirmed unchanged DSP latency. Reopening and exporting the preset preserved the Howlback settings.

### Wireform verification

DSP tests check low-E acquisition within 50 ms on a synthesized guitar note at 22.05, 48, 96, and 192 kHz. They distinguish the three waveforms by harmonic content, check cutoff and attack ranges, and verify picking dynamics, bends, new pitches, smooth waveform changes, release, and channel isolation. The parallel rack test checks dry transients and latency. Processor tests cover host automation, independent slots, effect-preset transfer, rejection of fractional waveforms, and version 101 and 102 rig recall.

All three waveforms processed the existing 48 kHz guitar DI fixture and returned to silence within 250 ms after muting. At 100% Mix, peaks were 0.268 for sine, 0.244 for saw, and 0.277 for pulse. The Linux standalone smoke test found Wireform under Pitch and added it before the other devices. It adjusted all four hardware knobs, switched to Pulse, toggled bypass, and verified unchanged latency and identical Wireform settings after re-exporting the recalled preset. The stage and cable-free Gear thumbnail were reviewed at 1248×824 and 1500×965.

### Gear search verification

The Linux standalone smoke test searched by name and description, checked case and spacing, and found Crossbeam using `4x10`. It checked mixed amp and cabinet results in All, query retention across tabs, the pedal type filter, the empty state, and Clear. It selected Loxley 90, Crossbeam 4×10, and Stonewall from the results and verified the exported rig. The search field and results were also checked at 960×680.

At 2560 × 1440 and 125% UI scale, the Gear panel showed the enlarged List previews and two columns of pedal tiles. At a 908 × 704 window size, Tiles used a single column. The Linux test kept a search and the Pedals filter across view changes, added Stonewall from its tile, and checked the empty results state. Relaunch restored Tiles and the existing UI scale. Native Windows and macOS layout verification remains open.

On GNOME X11, the six Gear icons fit at 920 and 1450 client pixels wide at 100% scale. Both view controls and all four category filters were exercised. The active view and filter used amber styling, and hovering over the cabinet icon displayed **Show cabinets**.

The `gear-browser` desktop test verifies that **All** contains every factory amp, cabinet, and pedal in List and Tiles when the search field is empty. It checks the six icon controls' titles, tooltips, and selected states, plus category retention when switching views. It also checks factory amp selection, the Amps, Pedals and Cabs filters, a search that matches both amp and cabinet models, and access to imported NAM captures, custom IRs, and a second amp slot.

### Spectrum Analyzer verification

The spectrum suite checks frequency and dBFS calibration at 8, 44.1, 48, 96, and 192 kHz, with a 440 Hz tone at −6.02 dBFS on opposite-polarity channels and a second tone on the right channel. It checks the Nyquist limit, silence and nonfinite samples, queue overrun recovery, and stale frame rejection after reopening or changing the sample rate. The standalone processor test confirms monitor mute clears the output trace while the dry input remains visible.

The Linux standalone smoke test used a paced virtual audio input. It checked the silent state, the Input and Output views, the overlaid Compare plot, and Back to Studio. It exercised the full layout at 1248×824 and the compact layout at 910×671. The standalone, VST3, and LV2 targets built. [REAPER stereo utility and analyzer verification](#reaper-stereo-utilities-and-analyzers)

### Oscilloscope verification

The oscilloscope suite checks all four time windows from 22.05 to 384 kHz. It exercises fractional rising-edge alignment at different starting phases, chooses the stronger stereo channel for the trigger, and preserves opposite-polarity waveforms and short transients. It also checks free run on silence and DC, interpolation between samples, and rejection of nonfinite input.

The Linux standalone smoke test displayed both channels from a paced virtual stereo input and the processed output. It checked time and level changes, confirmed that Freeze held the plot while the input meter kept updating, and verified that Resume showed the new signal. It also checked navigation between Spectrum and Scope, Back to Studio, and the 910×671 compact view. The standalone, VST3, and LV2 targets built. [REAPER stereo utility and analyzer verification](#reaper-stereo-utilities-and-analyzers)

### Spanline verification

DSP tests measure channel separation and mono sum from 0% to 200% width, including exact unity and centered input. They check smooth automation, an opposite-polarity signal collapsing at 0%, a stereo impulse through both parallel slots, and unchanged mono output after an upstream stereo effect. Processor tests cover independent automation and bypass, effect-preset transfer, and version 102 and 103 rig recall.

The Linux standalone smoke test found Spanline under Utility, adjusted the hardware knob, and checked the coincident output traces at minimum width and separated traces at maximum width in the oscilloscope. It verified bypass, unchanged rack latency, and identical Spanline settings after re-exporting the recalled rig. [REAPER stereo utility and analyzer verification](#reaper-stereo-utilities-and-analyzers)

### Counterphase verification

DSP tests check exact channel polarity in all four switch combinations and 5 ms full reversals at 22.05, 48, 96, and 192 kHz. They verify that reversing a switch mid-transition continues from its current gain, that a mono output follows the left switch, and that opposite polarities can cancel in parallel without moving the dry impulse. Processor tests verify boolean automation, independent bypass, effect-preset transfer and validation, and version 103 and 104 rig recall.

The Linux standalone smoke test used an in-phase stereo signal on a paced virtual input. The scope showed opposing waveforms after one inversion and aligned waveforms after both inversions. The test checked both hardware switches, bypass, unchanged latency, and preset recall. Sterling 65’s Bright switch was rechecked after sharing the mounted-switch code with Counterphase. [REAPER stereo utility and analyzer verification](#reaper-stereo-utilities-and-analyzers)

### Branch mixer verification

DSP tests compare the default mixer against the original crossfade, measure independent gain and stereo pan, verify that mono output ignores pan, and check smooth mute. An impulse test mixes branches with different processing delays and verifies both channels stay aligned at the existing rig latency. Preset tests cover version 104 compatibility and independently saved level, pan, mute, and blend in version 105.

The Linux standalone smoke test adjusted both strips and verified that muting both produced a flat output trace while the input meter kept moving. Exporting, changing, and reopening the preset restored both strips and the existing blend. The mixer remained usable at 910×671. [REAPER automation and recall](#reaper-utility-automation-and-recall)

### ABY verification

DSP tests verify A and B isolation, Y at the stored blend, exact fade endpoints, repeated automation, and retargeting mid-fade at 22.05, 44.1, 48, 96, and 192 kHz. Rack tests check branch latency, mixer interaction, serial processing, and a live switch into a running branch. Preset tests cover versions 105 and 106 and the A, B, and Y host choices. Simulated MIDI verifies learning without switching, named assignment recall, repeated presses, last-command priority, CC release, and serial-rig behavior.

The Linux standalone smoke test compared the A and B output waveforms using a virtual input, returned to the saved 37% blend from Live with Y, and verified that the exported rig restored B and retained the same blend after recall. The selectors and Blend readout were checked at 910×671. Physical MIDI controller testing remains pending. [REAPER automation and recall](#reaper-utility-automation-and-recall)

### Clean Blend verification

DSP tests check the fully dry and processed endpoints, the level of a 35% mix, and dry output under both global and host bypass. Stereo impulses verify alignment through a split rig with added pedal latency. Mono automation tests check that changes stay smooth at 22.05, 48, and 192 kHz. [DSP coverage](tests/dsp/core/CleanBlendTests.cpp)

The Linux standalone test typed 37%, dragged toward dry, compared the dry and fully processed output traces using a virtual input, and double-clicked to reset the slider to 100%. Preset export and import restored 37%. The control and neighboring meters were checked at 910×671. [REAPER automation and recall](#reaper-utility-automation-and-recall)

### Centerline verification

DSP tests check unity at center, channel isolation at both endpoints, full-range automation at 22.05, 48, 96, and 192 kHz, and a mono output at an extreme setting. Impulse tests check independent settings and bypass in a parallel route with no added delay. Processor tests cover positional text in host automation, effect-preset transfer and validation, and version 106 and 107 recall. [DSP tests](tests/dsp/effects/StereoBalanceTests.cpp) · [Preset tests](tests/presets/StereoBalanceRecallTests.cpp)

The Linux standalone test found Centerline under Utility, dragged the mounted Balance knob to both endpoints, and verified that the opposite channel was flat in Scope while the favored channel continued playing. It checked the footswitch, DSP latency, preset export and recall, and layout at 910×671. The asset validator passed all 116 entries. [REAPER automation and recall](#reaper-utility-automation-and-recall)

### REAPER utility automation and recall

REAPER 7.86 on Linux loaded the VST3 in an isolated profile. A version 107 split rig used one Centerline on each branch. The test saved 13 automation envelopes, reopened the project in a fresh REAPER process, and verified all 208 points, parameter values, rack order, and branch membership.

The reopened project rendered a 48 kHz stereo reference through 16 automation segments. Measurements from the settled part of each segment matched the expected channels and gains for A, B, both Y blend positions, independent branch level, pan and mute, both Centerline positions and bypasses, and 40% and 0% rig Clean Blend. The 0% rig segment matched the source samples exactly. Across all segments the largest steady-state error was 0.00000145 full scale. Native host checks on macOS and Windows remain pending.

### REAPER stereo utilities and analyzers

REAPER 7.86 on Linux reopened a version 104 rig with two Spanlines and two Counterphase pedals. All ten VST3 automation envelopes retained their 120 points, and both projects retained the rig order and parameter values. The render matched the expected stereo matrix in all twelve segments, including width from 0% to 200%, independent copies, polarity reversal, and bypass. The largest settled sample error was 0.00000286 full scale.

Live playback used REAPER's Dummy Audio device at 48 kHz and 256 samples. Spectrum showed the 375 Hz and 750 Hz input tones and the expected 6 dB reduction at both output peaks. Scope showed the distinct input channels and the opposite-polarity processed channels. Freeze held the plot while the rig and meter changed, and Resume showed the new signal. Back to Studio returned from both analyzers in the rebuilt VST3. The desktop test preset passed all nine suites. macOS and Windows host checks remain pending.

### Photographic hardware verification

These earlier checks refer to the artwork and model counts available at the time. See the [Studio hardware review](#studio-hardware-review) for current portrait panels and dial families.

Redvale 100 was rendered offscreen on macOS at 1120 × 400 and 760 × 270, with the smaller view also checked in bypass. The right-angle plug seats over the input socket and the cable leaves the stage at its lower edge. All nine mounted controls select the brushed-brass cap, and the Normal Gain control updates the processor parameter. The macOS Standalone and VST3 targets rebuilt successfully. [Stage rendering](src/ui/hardware/HardwareStage.cpp) · [Redvale artwork](docs/HARDWARE_ART_PROMPTS.md#studio-input-cable-and-knob-cap)

The macOS stage renders also covered Redvale's five fitted switch collars. The Channel, Bright, and Crunch levers use black tips, and Standby and Power use nickel tips. All five buttons reflected the preset, updated the corresponding processor parameters, and rendered both lever positions around the fixed collar. Switching from Redvale to Sterling restored the shared switch artwork. [Toggle anchors](assets/hardware/manifest.json) · [Switch collar](docs/HARDWARE_ART_PROMPTS.md#studio-switch-collar)

Redvale's nine mounted knobs show 0–10 numerals and one tick per number. macOS renders at 1120 × 400 and 760 × 270 confirmed all 99 marks. The Normal Gain pointer lined up with 0, 5, and 10 at minimum, midpoint, and maximum travel. [Dial scale rendering](src/ui/hardware/HardwareStage.cpp)

The Gear regression renders bypassed pedal, amp, and cabinet tiles against contrasting colors in the signal chain and both Gear layouts. The casing stays opaque while transparent edges retain their alpha. Linux offscreen captures of Cinder, Sterling 65, and Foundry 4×12 show the routing line outside their silhouettes. The Sterling face darkens while the room backdrop retains its original color. [Shared artwork rendering](src/ui/theme/StudioTheme.cpp)

Harbor 40's revised panel places the plugged cable over the original socket. The native controls use the measured shaft, switch collar, and pilot light centers. In a 1728 × 960 Linux window, all eight knobs changed the expected parameters and the power switch turned off and on at its collar. The exported rigs confirmed the changes. The corrected hardware was also inspected at 1920 × 1080 with the window maximized.

Harbor 40's lower input strip centers the INPUT and POWER lettering, the toggle mount, and the pilot light in Studio and the cable-free Gear preview. The toggle lever pivots about the aligned mount. Linux captures at 1728 × 960 and 1920 × 1080 confirmed the alignment. Preset exports confirmed that the former switch position leaves power on and that the lower toggle switches it off and back on. [Stage panel](assets/hardware/harbor_amp_panel_power_strip.png)

The rebuilt Linux standalone showed Harbor 40's standard-size lever seated in a metal ball joint centered in its Sterling-style hex collar. Windowed and fullscreen captures covered the pivot alignment, and preset exports confirmed that the switch turns off and back on. [Toggle rendering](src/ui/hardware/HardwareStage.cpp#L141) · [Power switch anchor](assets/hardware/manifest.json)

All 29 mounted metal lever toggles share the ball-pivot rendering, including amplifier power, voicing switches, and Counterphase polarity. Linux standalone captures showed the pivot on Sterling 65 Power and Bright and both Counterphase levers. Exported presets confirmed the Sterling switch changes and independent left and right polarity switching. [Shared toggle renderer](src/ui/hardware/HardwareStage.cpp#L121)

Fieldnote 25's eight rotary centers, power switch, and pilot light were measured on the front panel artwork. The Linux standalone test dragged each knob at its corrected center, confirmed the exported values changed, and verified the switch and indicator. The fittings stayed aligned at 1600×1050 fullscreen.

The Linux standalone smoke test displayed all 15 amp models and eight cabinet models. It dragged Vesper Gain and Ember Gain, toggled the Vesper power switch and Ember footswitch, selected Aureole’s fourth knob, moved a Ridgeline fader and Cinder’s treadle, and dragged a Coil D1 on the new Crossbeam body. The exported rig retained the changes. The artwork review checked vertical nameplate spacing in stage art and cable-free previews. The validator checks all 115 manifest entries, including 464 rotary anchors, 15 faders, three treadles, and 29 toggle anchors.

The Sterling 65 control row was aligned to the photographed shaft and collar centers. The Linux standalone smoke test moved all seven knobs, switched Bright and Power, checked the pilot light, and verified the changed parameters in the exported preset. The row was also inspected in fullscreen at 1600×1050.

The Linux standalone smoke test checked that hovering and operating Sterling 65 Power and Howlback's knobs and footswitch left the hardware free of orange control rings. Sterling Power also responded to Return. The cabinet dials showed no orange arcs, and the Coil D1 microphone could still be dragged between modeled positions with no capsule outline.

Jack label checks covered Hush, Filament, and Silverline for the three shared shells, plus Ember, Terrace, Ridgeline, Cinder, Headland, and Stonewall for the dedicated panels. The standalone views were checked for matching margins, jack centerline alignment, and separation from fader legends and the treadle. Filament was also inspected at 1520×1010.

Live workspace tests verify Program Change selection, monitor fade and silence, continued loop playback and recording while muted, and mute persistence across preset recall. The Linux standalone smoke test used factory and MIDI-assigned presets, toggled and learned an effect switch, checked the shared Live and Practice tuner while muted, and exercised tap tempo, compact layout, and fullscreen.

### Back to Studio verification

REAPER's Linux VST3 editor returned from Spectrum and Scope to the active rig during playback. [REAPER stereo utility and analyzer verification](#reaper-stereo-utilities-and-analyzers)

The Linux standalone smoke test returned from Recorder, Practice, Looper, and Live to the previously selected pedal. It checked the control at the default size and at 900×670. With a paced virtual audio input, a take recorded across the transition and saved both WAVs. Looper and backing track playback were still active when their workspaces were reopened.

The Recorder, Looper, and Practice suites each passed six consecutive runs after making Play wait for read-ahead at the cue. The Practice regression checks for audible output on the first block after reopening a session and starting playback at its saved position.

## Saved preset favorites verification

The `preset-favorites` desktop suite verifies an empty index, duplicate additions, Unicode paths, distinct presets with the same filename, edits from two library instances, and recall with the existing rig loader. It also verifies that invalid rig validation leaves the active preset in place, missing favorites can be removed, and a malformed index survives a rejected edit. [Test cases](tests/presets/PresetFavoritesTests.cpp)

With a temporary Linux configuration profile, the standalone app added Sweet Child Lead, reopened it after restart, and found it by name. The VST3 in REAPER opened the same favorite from that profile. The exported rigs from both editors retained the expected routing, Loxley model and gain, Redcrest distortion, and Silverline reverb. The smoke test also checked the compact layout, rejection of a corrupt preset, missing-file feedback, and an unchanged source checksum after removal. All ten desktop suites passed.

The suite also reads a version 1 index with saved favorites, adds factory IDs without changing the saved references or order, rejects a duplicate factory ID in a damaged index, and retains version 1 compatibility for saved-only lists.

The Linux standalone check starred a factory preset while a different rig was active, removed and restored the star, and reopened the mixed list after restart. It covered search and the compact sidebar. Standalone and REAPER's VST3 editor both recalled Ember Crunch and the original Sweet Child Lead file from the same list. Removing the factory favorite in REAPER left the saved favorite and its source file intact. All twelve desktop suites passed. Native macOS and Windows UI verification remains pending.

## Managed user preset verification

The `user-presets` suite verifies that browsing an empty folder leaves it empty, duplicate names create separate UUIDs and files, the first file survives a second save, and recalling the saved rig preserves its routing and name. It also covers Unicode names, rejection of invalid names and malformed snapshots, and exclusion of temporary and effect files from the browser. New saves and duplicates use `.ct`. The suite opens, classifies, renames, favorites, duplicates, and recalls an older `.cyfrin` preset via a saved MIDI assignment. The recorder test checks that a new take writes **Rig.ct** and that partial audio recovery reads an older **Rig.cyfrin** and copies its bytes into the recovered take’s **Rig.ct**. [Recorder tests](tests/recorder/RecorderTests.cpp) [Test cases](tests/presets/UserPresetsTests.cpp)

The Linux standalone check saved two different rigs under the same requested name, canceled a third save, and verified both files after restarting. It copied an existing rig into the folder, refreshed the User tab, searched and recalled the copied rig, and checked the compact layout. REAPER's VST3 editor found the same managed folder. Both editors recalled and exported the same numbered preset with its expected routing and controls. All eleven desktop suites passed. Native macOS and Windows UI checks remain pending.

Rename tests verify title collisions, stable paths and UUIDs, renaming older files, and recalling the result through a saved standalone MIDI assignment. The Linux standalone smoke test renamed a bookmarked preset, duplicated it, and compared the stored rig fields and UUIDs. The favorite recalled the renamed rig, the duplicate reopened after restart, and REAPER's VST3 editor found and recalled the renamed original. [Test cases](tests/presets/UserPresetsTests.cpp)

The Linux standalone import dialog displayed both `.ct` and `.cyfrin` presets and recalled each one. The export dialog wrote a `.ct` file when the entered name had no extension. Its rig fields and parameters matched the imported preset. All 36 desktop tests passed. Native Windows and macOS dialog checks remain open.

## User preset classification verification

The `user-presets` suite covers Unicode labels, whitespace and case-insensitive duplicate tags, invalid input leaving the file intact, and presets saved before classification was added. It checks that classification preserves the rig data and UUID, survives rename and duplicate, and round-trips through export and host session state. [Test cases](tests/presets/PresetMetadataTests.cpp)

The Linux standalone smoke test edited a saved rig's category and tags, confirmed its UUID and audio settings stayed intact, and combined both filters with search. It also checked the empty search result and recalled the classified rig after restarting. The VST3 editor in REAPER recalled and exported the same rig with its category and tags. All eleven desktop suites passed. Native macOS and Windows UI verification remains pending.

## Recent preset verification

The `recent-presets` suite checks factory IDs, Unicode file paths, recall order, duplicate suppression, the 24-entry limit, updates from two library instances, and preservation of malformed indexes. It verifies that assignment, validation, failed recall, and DAW session restore leave the history intact. Successful standalone MIDI recalls of saved and factory rigs enter the history. [Test cases](tests/presets/RecentPresetsTests.cpp)

The Linux standalone smoke test recalled factory and imported presets, searched the Recent tab, reopened the history after restart, and confirmed missing files were hidden. It also checked the two-row tabs at the minimum editor width. REAPER's VST3 editor reopened the same saved rig from the shared history. Both exports retained the expected routing, amp gain, distortion drive, and reverb mix. All twelve desktop suites passed. Native macOS and Windows UI verification remains pending.

## Live setlist verification

The `setlists` desktop suite covers named lists, duplicate-name rejection, repeated rig references, active selection, reordering, rename, deletion, entry limits, malformed indexes, and two editors attempting to edit the same setlist. It also verifies that a saved rig renamed in User presets retains its path, and that a failed recall leaves the active rig reference intact. [Test cases](tests/presets/SetlistTests.cpp)

An isolated Linux standalone run created a setlist from a factory rig and a saved file, reordered and renamed it, stepped forward and backward, and reopened it after restart. Both navigation buttons stopped at the ends. The exported saved rig kept its routing and amp, distortion, and reverb settings. Moving the saved file displayed a warning and preserved the active rig. Direct recall then loaded the remaining factory rig. The setlist also fit the compact window. Native macOS and Windows UI verification remains pending.

The `setlists` suite sends simulated MIDI messages through the standalone audio callback to verify Learn, channel matching, release filtering, ordered presses within one block, queue limits, and cancellation on leaving Live. It also checks that MIDI Program Change still recalls its own preset, clearing a binding drops its queued steps, and both bindings round-trip through settings. [MIDI test cases](tests/presets/LiveNavigationMidiTests.cpp)

An isolated Linux standalone run learned Next from a virtual ALSA CC and Previous from a note at the start of a setlist. It checked both endpoints, the unchanged rig during learning and outside Live, and reuse of both bindings after restart. Removing Next retained the Previous assignment. A physical foot controller remains untested.

The `setlists` suite reads an original setlist without cue labels, then checks that song and section text can be added, reordered with the corresponding preset, and cleared. It checks Unicode and confirms that invalid multiline text preserves the stored list. In the Linux standalone app, virtual MIDI advanced from Verse to Chorus while both entries used the same factory rig. The cue changed above the rig name, and the next press recalled the saved rig. Editing labels preserved the current position, and the labels survived restart. All thirteen desktop suites passed.

The `setlists` suite also verifies that Live prepares a saved rig’s cabinet IR, NAM capture, and convolution reverb IR without changing the playing rig. It checks that recall claims the prepared assets, repeated cues get fresh instances, and a changed file, device rate, or cabinet partition mode prevents reuse. In the Linux standalone, a factory → saved → factory setlist displayed **Assets ready** before the saved cue. **Next** recalled the correct rig and cue each time, and the indicator cleared at the end of the setlist. This used generated assets and a null audio device. [Lookahead tests](tests/presets/SetlistTests.cpp)

## Live scene verification

The `live-scenes` suite checks independent primary and duplicate switches, high-index effects, new and removed effects, scene clearing, and rig save and recall. It verifies that scene recall preserves routing, tempo, global bypass, and the preset reference. An audio test renders during the first host switch update while a second volume pedal is still enabled in host state. The output follows the complete scene target. [Test cases](tests/presets/LiveScenesTests.cpp)

The Linux standalone check switched Ember with two scenes and compared exported rig data. Other controls, signal order, and the setlist cue stayed in place. Next recalled the following cue. Import restored both scene slots, and clearing one left the other available after restart. All fourteen desktop suites passed. Native macOS and Windows UI verification remains pending.

The `setlists` suite sends CC and Note On through the standalone audio callback and checks that preset steps and scene presses retain arrival order. It verifies channel matching, no recall on the learning press, empty-slot handling, cancellation outside Live, and round-trip persistence of the named scene bindings. [MIDI regression](tests/presets/LiveNavigationMidiTests.cpp)

On Linux, a virtual ALSA controller learned a CC for Scene A, a note for Scene B, and a CC for empty slot C. A and B recalled opposite Ember states after learning and after an app restart. An input on the wrong MIDI channel, a press for the empty slot, and a press in Studio left Ember unchanged. The shutdown settings retained all three assignments. Physical MIDI footswitch verification remains open.

### Live preset tail policy

Serial recalls with Daymark and Atrium now exercise both effect orders at 48 and 192 kHz, with a boost upstream of the time effects. The tests compare the stereo output against separate uninterrupted-tail and new-note renders. Saved Live presets cover matching settings, an edited Atrium, and **Clear tails**, measuring the late field between dry delay repeats. Recorder reamp replays the same decisions. A fully engaged Atrium produced identical sample hashes to the earlier processor at 44.1, 48, 96, and 192 kHz. The Linux standalone, VST3 and LV2 built and all 48 desktop tests passed. [Serial DSP tests](tests/dsp/effects/SerialTailTests.cpp) · [Saved presets](tests/presets/LiveScenesTests.cpp) · [Reamp tests](tests/recorder/LiveTailReampTests.cpp) · [Timing](PERFORMANCE.md#serial-atrium-preset-switching)

The convolution regression compares the 128- and 1024-sample real FFT paths against a direct FIR. It exercises dense partitions, a silent impulse partition, a silent input block, partition decay, a nonzero FFT phase, and a wrapped history. The 192 kHz Stonefield benchmarks measure callback cost separately. [DSP test](tests/dsp/core/EngineTests.cpp) · [Benchmark results](PERFORMANCE.md#stonefield-convolution)

Matching Stonefield presets are tested with the reverb on either side of a removed post-join stage. Stereo DSP checks run at 48 and 192 kHz and compare the tail and new-note reflections against separate reference renders at the original sample positions. The recall falls between FFT boundaries. The tests also check tail resets and an IR publication during a detached tail. Saved-preset recall covers **Keep matching tails**, **Clear tails**, and an incoming preset with a different custom IR. Recorder reamp verifies the panned reflection through both layouts. [DSP tests](tests/dsp/effects/ConvolutionTailTests.cpp) · [Saved presets](tests/presets/LiveScenesTests.cpp) · [Reamp tests](tests/recorder/LiveTailReampTests.cpp)

A native JUCE ALSA callback rendered the standalone Ironwake rig and its two Stonefield instances at 192 kHz. With a 256-frame period, separate Live recalls removed the two post-join delays as the synthetic input stopped. The peak in the rendered stereo buffer from 0.75 to 1.25 seconds after recall was 0.03937 of full scale with **Keep matching tails** and 2.32 × 10⁻⁸ with **Clear tails**. The driver reported zero playback underruns in both runs. The hardware endpoint received digital silence while the test measured the processed buffer. [Device and timing results](PERFORMANCE.md#native-alsa-live-verification)

The render-order comparison used recorded guitar DI at 192 kHz, active amp and cabinet stages, a bypassed latency-bearing flanger, a balance pedal enabled during playback, and a Live recall that retained two Stonefield instances. Fixed 128-frame blocks and variable blocks from 64 to 517 frames produced identical stereo PCM before and after the optimization. Two native ALSA pairs used the same recorded DI and verified callback cost separately. [Rack processing](src/core/audio/Engine.cpp) · [Recorded guitar timing](PERFORMANCE.md#recorded-guitar-callback-comparison)

The desktop `live-scenes` suite renders a Daymark repeat through saved-preset recalls. A matching delay retains its tail with **Keep matching tails**. **Clear tails** removes it even on the same route. A changed delay control or synced tempo clears the old tail under the matching policy. Recall outside Live retains its usual behavior. The DSP suite checks that a shared Stonefield reverb reset survives an intervening publication of the same route. [Desktop tests](tests/presets/LiveScenesTests.cpp) · [DSP tests](tests/dsp/effects/TailTests.cpp)

The saved-preset test also checks that only **Keep matching tails** in Live carries a removed Daymark repeat. A 48 kHz DSP fixture compares a detached Daymark and Silverline against the uninterrupted serial response, verifies the four-second limit, and checks recalls with downstream processing, rapid replacement, and reinsertion. Recorder reamp verifies a saved off-block recall preserves the first repeat with the outgoing delay time and suppresses it after an explicit clear or repeated removal. [Desktop tests](tests/presets/LiveScenesTests.cpp) · [DSP tests](tests/dsp/effects/TailTests.cpp) · [Reamp tests](tests/recorder/LiveTailReampTests.cpp)

The split-route regression checks serial-to-split, split-to-split, and split-to-serial recalls at 48 kHz. With a latency-bearing flanger in one branch, the post-join repeat keeps its sample position while the incoming rack changes upstream latency. A matched retained delay receives both the branch repeat at its original time and a new note, and both follow the incoming output gain. Resetting the retained delay blocks the branch return. Separate stereo fixtures compare two detached branch delays and a detached branch feeding a removed common delay and plate against uninterrupted renders. They cover unequal branch latency, a fixed bypass delay between common effects, and outgoing mix, pan, mute, and ABY settings. Saved-preset recall verifies the branch-to-reverb path with an unchanged retained reverb, changed reverb settings and bypass, and **Clear tails**. Offline reamp compares the saved branch's gain, pan, blend, and both removed and retained common delay timing against the resulting stereo WAV. [Routing tests](tests/dsp/effects/TailTests.cpp) · [Branch tests](tests/dsp/effects/BranchTailTests.cpp) · [Desktop tests](tests/presets/LiveScenesTests.cpp) · [Reamp tests](tests/recorder/LiveTailReampTests.cpp)

The mixed post-join test compares a removed delay feeding an unchanged plate and an unchanged delay feeding a removed plate against the same uninterrupted stereo render. Both cases run with a branch removed and with both branches retained. A new note passes through the fresh delay without appearing in the old plate's return. Saved-preset recall verifies both common effect orders and **Clear tails**. Recorder reamp compares both mixed orders with a render that detaches both common effects. [DSP tests](tests/dsp/effects/BranchTailTests.cpp) · [Desktop tests](tests/presets/LiveScenesTests.cpp) · [Reamp tests](tests/recorder/LiveTailReampTests.cpp)

Four-stage alternating paths match their uninterrupted stereo renders, both with a final shared stage and with a final removed stage. The added-note response matches a separate render with spillover cleared, and a skipped removal protects against restoring stale history. A saved-preset recall and an offline reamp also verify a retained effect between removed effects and a removed effect between retained effects, respectively. [DSP tests](tests/dsp/effects/BranchTailTests.cpp) · [Desktop tests](tests/presets/LiveScenesTests.cpp) · [Reamp tests](tests/recorder/LiveTailReampTests.cpp)

Sparse stereo IR fixtures verify that a Stonefield replacement and a Live removal preserve the original reflection at the same sample. Sign and timing checks show that new notes use the incoming IR. Rapid replacements are tested with 128- and 512-frame callbacks. A saved .ct recall compares **Keep matching tails** and **Clear tails** with a different IR. Recorder reamp checks both old and new reflections from a recorded IR change. [DSP tests](tests/dsp/effects/ConvolutionTailTests.cpp) · [Desktop tests](tests/presets/LiveScenesTests.cpp) · [Reamp tests](tests/recorder/LiveTailReampTests.cpp)

On Linux, the standalone showed **Keep matching tails** by default. Selecting **Clear tails** saved the preference on shutdown, and Live showed the saved choice after a restart. The UI check used a null audio device.

### Live spillover through Vector EQ

The DSP fixture compares both stereo channels sample for sample against the sum of an uninterrupted repeat through Vector and a separate render of the new note. At 48 and 192 kHz, it checks a serial delay and plate, a delay after a parallel join, and a branch delay feeding a shared Vector. It covers primary and duplicate EQ slots, **Clear tails**, a changed EQ during and after recall, an EQ removed and reinserted between callbacks, and the earlier recall policy. Saved-preset recall verifies both EQ bypass and frequency changes. Recorder reamp verifies that the optional routing field carries the filtering into the WAV and preserves the previous policy for older routing events. [DSP tests](tests/dsp/effects/SerialTailTests.cpp) · [Saved preset tests](tests/presets/LiveScenesTests.cpp) · [Reamp tests](tests/recorder/LiveTailReampTests.cpp)

## Reference audio analysis

The `tone-reference` suite uses separate known frequencies and stereo relationships in adjacent passages to verify range boundaries, band energy, levels, and phase handling. It also covers active dynamics, full-scale samples, silent and invalid input, and selecting a short passage in a file longer than 60 seconds. The `tone-reference-cli` test selects seconds 1–2.5 from the original dry guitar WAV and checks that the report contains 72,000 frames at 48 kHz. The same range in a stereo Melodic Lead render reported a different spectral profile and valid stereo readings. [Analysis tests](tests/analyzer/ToneReferenceTests.cpp) · [Command](tools/audio-analysis/ToneReferenceCommand.cpp)

### Dry guitar preset calibration

The `tone-calibration` suite renders the recorded dry guitar fixture through Melodic Lead, compares it with an EQ and output variant, and re-renders the suggested values to confirm the reported result. It checks the trial budget, unrelated parameters, cancellation, and leaving an already matched preset alone. The selected 1–3.5 second passage dropped from 0.19 to 0.07 dB weighted spectral error. The calibrated render reached −28.16 dBFS RMS against the reference's −28.11 dBFS, with zero full-scale frames. The `tone-calibration-cli` test exercises both range options. The ordinary Melodic Lead and Vesper Clean WAV renders were byte-identical before and after sharing the offline render path. [Calibration tests](tests/analyzer/ToneCalibrationTests.cpp)

The `tone-comparison` tests check mono and stereo K-weighted loudness at 44.1, 48, and 96 kHz, shared gain reduction when a tail peak needs headroom, and rejection of a silent phrase. `tone-comparison-cli` checks the exported WAV lengths and verifies that a retry preserves both existing files. FFmpeg independently measured −23.0 LUFS for both copies of the 2.5-second Melodic Lead phrase at 44.1 and 48 kHz. Each stereo file lasted 6.5 seconds with the effect tail. [Loudness tests](tests/analyzer/ToneComparisonTests.cpp) · [CLI test](tests/analyzer/ToneComparisonCli.cmake) · [ITU-R BS.1770-5, Annex 1](https://www.itu.int/dms_pubrec/itu-r/rec/bs/R-REC-BS.1770-5-202311-I%21%21PDF-E.pdf#page=4)

### Amp and cabinet ranking

The `tone-rig-ranking` suite starts with Vesper Clean and uses its settings on Crownline 30 and Bramble 1×12 to generate a known reference from the dry guitar fixture. The search recovers both models, sorts valid candidates by spectral error, stays within the render budget, rejects a missing cabinet stage, and propagates cancellation. The CLI run scored 48 unique combinations on the 1–1.7 second phrase. It reduced the reported spectral error from 0.96 dB to below 0.01 dB. `tone-rig-ranking-cli` checks that the printed overrides recreate the reference WAV byte for byte and that both A/B clips are written. [Ranking tests](tests/analyzer/ToneRigRankingTests.cpp) · [CLI test](tests/analyzer/ToneRigRankingCli.cmake)

### Harmonics and saturation

The `tone-harmonics` suite checks known even and odd overtone ratios at 22.05, 44.1, and 96 kHz, including opposite-polarity stereo. A volume-only change leaves the comparison error near zero. Symmetric soft clipping increases measured odd overtones by more than 25 dB while leaving even overtones at the measurement floor. The suite also checks insufficient sustained material, a two-note mixture, and passages with different pitches. The rig fixture confirms that overtone evidence can reorder a close spectral match without changing the winner or moving distinct frequency balances ahead of the close group. [Harmonic tests](tests/analyzer/ToneHarmonicsTests.cpp) · [Ranking tests](tests/analyzer/ToneRigRankingTests.cpp) · [Harmonic ratios as audio descriptors](https://pmc.ncbi.nlm.nih.gov/articles/PMC9007158/)

The harmonic tests also passed with AddressSanitizer and UndefinedBehaviorSanitizer. Leak detection was disabled for that run because LeakSanitizer could not run under the sandbox.

### Reference delay timing

The `tone-delay` tests cover 337 and 574 ms stereo repeats across source sample rates and polarity changes, a 1,640 ms mono repeat, positive and negative trim offsets, an unrelated take, a missing direct signal, and a sustained sine. The CLI test renders the recorded guitar fixture through Melodic Lead with Stereo Echo set to 347 ms and verifies both estimated channels. Manual checks measured 347.0 ms on the left and 406.0 ms on the right with reference audio at 44.1 and 48 kHz. The render with only plate reverb and the render with both time effects bypassed returned no estimate. The timing search uses a regularized frequency-response estimate from the dry and reference signals. [Delay tests](tests/analyzer/ToneDelayAnalysisTests.cpp) · [CLI test](tests/analyzer/ToneDelayAnalysisCli.cmake) · [Frequency-response estimation](https://www.mathworks.com/help/signal/ref/tfestimate.html)

The delay unit tests also passed with AddressSanitizer and UndefinedBehaviorSanitizer. Leak detection was disabled for the sandbox run.

### Reference reverb decay

The `tone-reverb` tests recover 0.65, 2.4, and 4.8 second exponential decays within 8%, with 44.1 kHz stereo reference audio and a 48 kHz mono DI. They cover opposite channel polarity, a quiet noise floor, truncated tails, loud background noise, continuing dry notes, and sparse echoes. The CLI test renders the recorded guitar fixture through Melodic Lead with delay bypassed and Plate Decay set to 2.6 seconds. The final isolated tail measured 2.33 seconds. Manual renders with Plate Decay at 1.2 and 4.2 seconds measured 1.26 and 3.44 seconds. Bypassing both time effects yielded no estimate. The delay CLI test also verifies that a resolved repeat leaves reverb decay unresolved. The fit uses the 20 dB measurement interval and 60 dB extrapolation used in reverberation-time analysis. [Reverb tests](tests/analyzer/ToneReverbAnalysisTests.cpp) · [CLI test](tests/analyzer/ToneReverbAnalysisCli.cmake) · [Reverberation-time measurement method](https://www.nti-audio.com/Portals/0/data/en/NTi-Audio-AppNote-Reverberation-Time.pdf#page=4)

The reverb unit tests also passed with AddressSanitizer and UndefinedBehaviorSanitizer. Leak detection was disabled for the sandbox run.

### Studio Tone Match

On an isolated Linux standalone display, Tone Match loaded an 11.60-second stereo Melodic Lead render and a 7.60-second mono DI. Selecting 1–2.5 seconds on the reference produced a 1.50-second analysis and moved the waveform range markers. An out-of-bounds range produced a validation message. Replacing the reference with an invalid WAV preserved the loaded file and its analysis. Back to Studio returned to the rig, and reopening Tone Match restored both recordings and their ranges. Both source panels and report bars fit at 904 × 704. [Tone Match view](src/ui/components/tone-match/ToneMatchView.cpp) · [WAV import and analysis](src/ui/components/tone-match/ToneMatchSourceJobs.cpp)

The Linux standalone accepted a stereo VBR MP3 reference with a mono WAV DI, then a stereo WAV reference with a 22.05 kHz mono CBR MP3 DI. Both pairings showed waveforms and analysis. The 22.05 kHz import reported a duration of 1.855 seconds, matching the encoded file. An unreadable MP3 preserved the previous reference and its analysis. Applying each calibration and choosing **Save rig…** created `.ct` presets with the approved Output values of −9.1 and −6.4 dB. Native Windows and macOS MP3 import checks remain open. [Tone Match audio import](src/ui/components/tone-match/ToneMatchSourceJobs.cpp)

With a 1.80-second DI and a reference rendered from it, canceling calibration kept both source analyses available. The Vesper Lead review showed spectral error decreasing from 0.18 to 0.10 dB and rendered RMS moving from −22.3 to −27.6 dBFS. Switching to Vesper Clean before applying caused the review to reject the old suggestions. After recalibrating Vesper Lead, Apply changed the rig Output from −3.0 to the suggested −7.3 dB. The desktop regression covers cancellation, stale settings, applying only the approved controls, and preservation of duplicate controls and routing. Native macOS, Windows, and plug-in host UI checks remain open. [Calibration review](src/ui/components/tone-match/ToneMatchReview.cpp) · [Studio regression](tests/analyzer/StudioToneCalibrationTests.cpp)

The A/B regression renders a 48 kHz DI for 44.1 kHz playback and checks that both clips retain the phrase duration and four-second tail, with less than 0.05 LU between them. It checks synchronized switching and both stereo channels at the processor output, Stop, replay from the start, automatic end, and exclusion from offline host renders. The isolated Linux standalone review showed playback on the output meters, stopped when returning to Studio, and still applied the reviewed settings. Listening on physical outputs and playback in a plug-in host remain open. [A/B transport](src/features/analyzer/ToneComparisonPlayback.cpp) · [Studio regression](tests/analyzer/StudioToneCalibrationTests.cpp)

### Studio amp and cabinet ranking

On an isolated Linux standalone display, ranking the selected 1.80-second DI against its Crownline 30 and Bramble 1×12 reference put that pair first out of the five shown. The Vesper 50 and Foundry 4×12 starting rig measured 1.19 dB spectral error and the known reference pair measured 0.00 dB at display precision. Cancel preserved both sources. Selecting Orison 55 and Bramble let A and B play through the output meters. Switching presets blocked Apply until ranking was run again. Applying Crownline and Bramble updated both hardware panels while keeping the other blocks in place. The desktop regression also covers cancellation, custom cabinet rejection, loudness matching, and preserving the other controls and routing. Physical listening and plug-in host UI verification remain open. [Studio test](tests/analyzer/StudioToneRankingTests.cpp) · [Ranking review](src/ui/components/tone-match/ToneMatchRanking.cpp) · [User guide](docs/USER_GUIDE.md#rank-amp-and-cabinet-pairs-in-studio)

### Sanctuary Lead reference preset

The first **Sanctuary Lead - 2m00** preset used the instrumental mix around 2:00. That comparison tracked the sustained lead's harmonics near 493 Hz and rendered a pitch-adjusted note from the original bridge-pickup DI. The weighted difference across harmonics two through nine went from 14.09 dB for Melodic Lead to 11.61 dB for the selected Vesper 50 and Anvil 2×12 settings in the test with delay and reverb bypassed. The backing mix still contributes to that measurement. The 325 ms echo follows the mix's approximate 92 BPM pulse. Echo feedback, echo mix, and the 2.4 s plate decay were set by judgment. [YouTube reference at 2:00](https://www.youtube.com/watch?v=L5pZl5NGdj4&t=120s) · [Importable preset](assets/presets/Sanctuary%20Lead%20-%202m00.ct)

The desktop processor imported the exported preset and restored its eight active stages, controls, modeled cabinet, and 92 BPM tempo. The original guitar DI and a +6 dB version peaked at −12.08 and −9.56 dBFS, respectively, with no full-scale frames. The local stereo previews render both presets on the same original guitar phrase and measure −23 LUFS over the phrase. Live pickup and listening comparisons remain open.

The first **Sanctuary Lead - 6m20** preset used the same amp and cabinet as the first 2:00 preset, with more preamp gain and treble, less mid boost, and a shorter, quieter plate. The 6:20 comparison followed sustained lead harmonics near 495 and 559 Hz. With the time effects bypassed, mean weighted harmonic error across the two notes was 11.51 dB for factory Melodic Lead, 8.41 dB for Sanctuary Lead - 2m00, and 8.33 dB for the selected 6:20 settings. The 345 ms echo is a quarter-note triplet at the estimated 116 BPM. Its feedback and mix and the 2.1 s plate are estimates from the full mix. [YouTube reference at 6:20](https://www.youtube.com/watch?v=L5pZl5NGdj4&t=380s) · [Importable preset](assets/presets/Sanctuary%20Lead%20-%206m20.ct)

Desktop export and import restored all eight active stages, the selected controls and cabinet, and the 116 BPM tempo. The original guitar DI and its +6 dB version peaked at −11.70 and −9.20 dBFS with no full-scale frames. The 2:00 and 6:20 previews each measure −23 LUFS over the same dry guitar phrase.

### Sanctuary Lead retune

The second pass tried alternate drive stages, amp models, cabinets, virtual microphones, and EQ. It compared pitch-tracked energy from the first eight harmonics over five tuning windows and three reserved check windows per passage. The reference is the full instrumental mix, so the measurement can include accompaniment. Stereo harmonic width guided the reverb and delay mix estimates. [2:00 reference](https://www.youtube.com/watch?v=L5pZl5NGdj4&t=120s) · [6:20 reference](https://www.youtube.com/watch?v=L5pZl5NGdj4&t=380s)

| Preset | Updated lead chain | Tuning window error | Reserved window error |
| --- | --- | ---: | ---: |
| 2m00 | Redcrest, Ironwake 100, Anvil 2×12, Ridgeline EQ | 7.89 to 5.56 dB | 6.91 to 6.09 dB |
| 6m20 | Lucent, Crownline 30, Anvil 2×12, Ridgeline EQ | 6.61 to 6.09 dB | 8.27 to 8.25 dB |

The 2:00 rig retains its 325 ms echo and uses a 16% plate mix. The 6:20 rig retains its 345 ms echo and uses a 16% delay mix. Both `.ct` files kept their names, categories, and tempos and passed desktop recall with their revised signal chains. Across eight renders at 44.1 and 48 kHz with 0 and +6 dB additional DI level, the highest peak was −7.67 dBFS. The before and after clips measure −23 LUFS over the same original guitar phrase. Live pickup comparisons remain open. [Updated 2m00 preset](assets/presets/Sanctuary%20Lead%20-%202m00.ct) · [Updated 6m20 preset](assets/presets/Sanctuary%20Lead%20-%206m20.ct)

## Melodic Lead reference verification

The factory **Melodic Lead** preset is the eight-stage Section 21 reference. The desktop test checks the order and enabled state of every stage, the Orison and Foundry models, and a saved-preset round trip. It processes the original guitar phrase through the desktop engine and checks finite output, peak headroom, and the stereo tail with and without delay and plate. The Linux standalone UI test loaded the preset from Factory search and verified the rack order after export and reimport. All fifteen desktop suites passed. [Preset definition](src/features/presets/MelodicLeadPreset.cpp) · [Test cases](tests/presets/MelodicLeadTests.cpp)

The dry fixture is an original arrangement of recorded bridge-pickup notes with programmed bends and vibrato. The 48 kHz stereo reference peaked at −8.81 dBFS with no clipped frames. Phrase RMS was −22.21 dBFS, and the first second after the dry phrase measured −57.98 dBFS RMS. The comparison varies one setting at a time across input trim, preamp gain, compression, midrange EQ, cabinet IR and high cut, delay time, feedback and mix, and plate decay, pre-delay and mix. It includes a delay-and-plate bypass control. None of the 25 renders clipped. Human level-matched listening and live pickup checks remain pending. [Original dry WAV](tests/fixtures/audio/reference-di.wav)

```sh
cmake --build --preset desktop --target cyfrin-render
python3 tools/audio-analysis/compare_melodic_lead.py build/desktop/cyfrin-render out/reports/melodic-lead
build/desktop/cyfrin-render --render tests/fixtures/audio/reference-di.wav out/reports/melodic-lead/short-echo.wav melodic-lead --set delay_time=260
```

The comparison command writes the reference WAV and `comparisons.csv`. Phrase and tail measurements use the same input and trim unless that setting is under test. The treble column measures the mono sum through a 4 kHz high-pass filter, and tail side level measures half the left-minus-right signal.

### Melodic Lead listening comparison

The listening command renders the same original phrase through **A** Orison Lead, **B** Melodic Lead, and **C** Melodic Lead with delay and plate bypassed. It matches all three to −23.0 LUFS over the 7.6 s source window using constant gain after rendering. Each 48 kHz stereo WAV is 11.6 s long and includes the full tail. The loudest matched clip measured −12.7 dBTP. `listening-levels.csv` records the original loudness, applied gain, verified level, and note measurements.

```sh
cmake --build --preset desktop --target cyfrin-render
python3 tools/audio-analysis/make_melodic_lead_listening.py build/desktop/cyfrin-render out/reports/melodic-lead/listening
```

Play A and B at the same playback volume. Compare the pick at 0.10 s, the bend near 1.08 s, the faster passage at 3.62–4.8 s, and the held final note at 5.79–7.36 s. Use C to hear the drive and amp with the time effects bypassed.

On this phrase, the final note's late-to-early RMS change was −5.47 dB in A and −8.18 dB in C. The windows were 5.90–6.15 s and 6.95–7.20 s. C's first pick peak was 10.05 dB above its note body RMS, compared with 8.57 dB in A. These measurements provide cues for listening. Human evaluation of sustain and articulation remains pending. [Listening render script](tools/audio-analysis/make_melodic_lead_listening.py)

### Melodic Lead sustain check

The sustain sweep measures 18 renders across nine settings with delay and plate enabled and bypassed. It changes one control per render. `sustain-sweep.csv` records the late note level after applying the gain for −23 LUFS, the drop from the early to late window, and pick attack measurements. Fast-note attack contrast is the median across the five note onsets from 3.62 to 4.25 s. It compares the first 35 ms after each onset to the preceding 30 ms ending 6 ms before it.

```sh
python3 tools/audio-analysis/compare_melodic_lead_sustain.py build/desktop/cyfrin-render out/reports/melodic-lead/listening
```

With delay and plate enabled, these are the results on the reference phrase.

| Setting | Matched late note RMS | Held note late to early RMS | Fast-note attack contrast |
| --- | ---: | ---: | ---: |
| Factory | −34.19 dBFS | −9.52 dB | 6.02 dB |
| Orison Sustain at 100% | −32.78 dBFS | −8.15 dB | 4.94 dB |
| Relay Threshold at −30 dB | −32.36 dBFS | −7.04 dB | 6.02 dB |

Clip **D** changes Relay Threshold from −23 dB to −30 dB. The late note measures 1.83 dB louder than in **B**. The first pick peak relative to its note body rises from 9.81 to 12.26 dB. At −32 dB threshold it rises further to 13.06 dB, so D uses the less compressed setting for the first listening pass. B and D both measure −23.0 LUFS over the phrase. D peaks at −12.0 dBTP and contains the full 11.6 s stereo render. The factory preset still uses −23 dB. Listen to the opening pick, fast phrase, and final held note before selecting a threshold for the factory rig. [Sustain sweep script](tools/audio-analysis/compare_melodic_lead_sustain.py)

### Melodic Lead input trim check

The input trim sweep feeds the same bridge-pickup recording through the full rig at the factory trim and 6 dB on either side. It compares the factory Relay Threshold of −23 dB to the −30 dB candidate, with delay and plate enabled. Each of the six renders has at least 7.7 dB of true-peak headroom before matching.

```sh
python3 tools/audio-analysis/compare_melodic_lead_sustain.py build/desktop/cyfrin-render out/reports/melodic-lead/listening --input-trim
```

| Input trim | Change in matched late-note RMS | Change in fast-note attack contrast | Change in first-pick peak to body |
| ---: | ---: | ---: | ---: |
| −10 dB | +0.80 dB | +0.04 dB | +1.60 dB |
| −4 dB (factory) | +1.83 dB | 0.00 dB | +2.45 dB |
| +2 dB | +1.40 dB | +0.57 dB | +2.05 dB |

`input-trim-sweep.csv` records the measured levels and headroom for each render. Clips **E** and **F** are the +2 dB input pair with factory Relay and −30 dB Relay, respectively. Both are matched to −23.0 LUFS over the phrase. Use B/D at the factory trim and E/F at the hotter trim to judge the stronger opening pick. This verifies response to level changes on one recording. Listening and live checks with different pickups remain pending. [Input trim sweep](tools/audio-analysis/compare_melodic_lead_sustain.py)

### Melodic Lead preset comparison

The `melodic-lead` desktop test recalls **Melodic Lead** and **Melodic Lead Sustain** through the same factory picker path. It checks that both have the same cabinet and chain, Relay Threshold is the sole parameter difference, and neither uses a reserved MIDI program. Switching back restores the reference values. The `melodic-lead-sustain` reference DI render matches `melodic-lead --set comp_threshold=-30` byte for byte. The original preset's render matches the previous reference. Both are available in Studio and can be added to a Live setlist for an in-person comparison. [Test cases](tests/presets/MelodicLeadTests.cpp) · [Live comparison](docs/USER_GUIDE.md#compare-live-sustain)

## Artist song preset verification

On an isolated Linux standalone display, the Factory **Artist** menu showed three songs per artist. Down and Up switched between artist categories. Searching for November Rain within Slash returned the first-solo preset and loaded its Loxley 90 rig. A switch to User left its category and tag controls available, and returning to Factory restored the Slash selection. **All presets** made Vesper Lead available again. The filter and search also fit at 904 × 704. [Artist filter](src/ui/components/presets/PresetLibraryRows.cpp) · [Preset browser](src/ui/components/presets/PresetLibrary.cpp)

The `artist-lead-presets` desktop suite recalls all fourteen Factory presets across eleven songs and checks their rack order, amp, cabinet, song-specific effects, and state round trip. The presets leave the established MIDI program range available for the original factory and user entries. On the first nine presets, 18 stereo renders of the original 48 kHz DI at its recorded level and with 8 dB of added input stayed below full scale, with a highest peak of −3.91 dBFS. The stock renders measured −24.61 to −23.47 dBFS RMS over the complete clip. Listening with different pickups remains open. [Preset definitions](src/features/presets/ArtistLeadPresets.cpp) · [Desktop test](tests/presets/ArtistLeadPresetTests.cpp) · [Song list](docs/USER_GUIDE.md#artist-song-presets)

The Linux standalone Factory filter for Joe Satriani recalled **Love Thing** and **Cryin'** and saved both stars in Favorites. The voicing comparison used two lead-note windows per album mix and renders of pitch-adjusted notes from the original DI. The echoes use eighth notes from the observed pulses of approximately 85 and 76 BPM. Echo mix and plate decay are voicing choices. Satriani describes recording **Cryin'** through a handheld Zoom. The Cyfrin rig is an approximation using its built-in amp and effects. [Love Thing recording](https://www.youtube.com/watch?v=6d5hvC3YGCg) · [Cryin' recording](https://www.youtube.com/watch?v=GG9m0jA8tdc) · [Satriani on the Zoom recording](https://www.musicradar.com/news/joe-satrianis-career-in-gear-dont-worry-about-peavey-vs-marshall-worry-about-what-sets-you-free)

Each of the two presets was rendered at 44.1 and 48 kHz with 0 and +8 dB of input trim. The eight renders had no full-scale frames. The highest peak was −9.67 dBFS. The local 48 kHz previews use the same original guitar phrase at −23 LUFS. Physical listening and pickup comparisons remain open.

### Artist preset recording research and retune

The desktop artist regression checks Factory IDs, installed effects, the modeled cabinet and microphone, original state round trips, Sweet Child's early and later wah scenes, and the dry-to-repeat interval on the Jungle intro. The latter uses an impulse and verifies the first echo at 318 ms. The render matrix runs all fourteen rigs at 44.1, 48, 88.2 and 96 kHz with 32, 64, 128, 256, 512, 1024 and 2048 frames per block. All 392 matrix renders stayed below full scale. A 48 kHz DI render through each of the 43 unrelated presets was byte-identical before and after the changes. The baseline and optimized pass also compare the same recorded bridge DI at −8, 0, and +8 dB, an independent recorded neck humbucker, played techniques and rhythm excerpts, and direct decay and intermodulation probes. The 128-frame benchmark includes the complete cabinet and microphone path. [Tuning measurements](docs/ARTIST_TUNING_REPORT.md#measurements) · [Regression](tests/presets/ArtistLeadPresetTests.cpp)

The artifact folder `out/reports/artist-tone-review` contains paired −23 LUFS WAVs and raw measurement tables. Studio-stem comparison and human listening remain pending. The historical earlier passes are recorded below. [Recording research](docs/ARTIST_TONE_RESEARCH.md)

### Artist lead reference comparison

The second pass compared three pitched passages per recording against original DI notes adjusted to the same pitches. It measured the weighted difference across the second through seventh harmonics with delay, reverb, chorus and detune bypassed. The cabinet changes and amp voicing reduced the mean difference below in the selected excerpts. These are full mixes and the accompaniment can contribute to the measurement. Delay and reverb levels were chosen for the playable presets.

| Preset | Reference around | Earlier and updated difference |
| --- | --- | ---: |
| Surfing with the Alien | [0:18](https://www.youtube.com/watch?v=U5t2kDqvoYY&t=18s) | 8.75 to 7.14 dB |
| Always with Me, Always with You | [0:24](https://www.youtube.com/watch?v=SpMCGXWzCS0&t=24s) | 7.26 to 6.40 dB |
| Satch Boogie (Solo) | [1:01](https://www.youtube.com/watch?v=sFhWicKmGz8&t=61s) | 9.56 to 8.91 dB |
| Love Thing | [0:18](https://www.youtube.com/watch?v=6d5hvC3YGCg&t=18s) | 7.78 to 7.57 dB |
| Cryin' | [0:24](https://www.youtube.com/watch?v=GG9m0jA8tdc&t=24s) | 7.73 to 6.88 dB |
| For the Love of God | [0:28](https://www.youtube.com/watch?v=23NVNWvdQXE&t=28s) | 12.19 to 11.24 dB |
| Tender Surrender | [2:25](https://www.youtube.com/watch?v=W9-KSIYmik8&t=145s) | 9.08 to 8.41 dB |
| The Audience Is Listening (Solo) | [2:44](https://www.youtube.com/watch?v=0ra5jwhKLtA&t=164s) | 9.13 to 7.01 dB |
| Sweet Child O' Mine | [3:42](https://www.youtube.com/watch?v=oMfMUfgjiLg&t=222s) | 11.30 to 10.91 dB |
| November Rain | [3:55](https://www.youtube.com/watch?v=y6lfK3bH4z8&t=235s) | 6.43 to 5.66 dB |
| Welcome to the Jungle (Solo) | [2:42](https://www.youtube.com/watch?v=xFe2vxVZWkY&t=162s) | 9.27 to 6.21 dB |

The three new solos used their initial solo voicings as the comparison baseline. In that pass, the previous intro and riff presets produced byte-identical 48 kHz renders. The Linux standalone app found all three new entries by title, recalled them, and added them to Favorites. Across 44 renders of the eleven leads at 44.1 and 48 kHz with 0 and +8 dB of input trim, the highest peak was −6.11 dBFS, with zero full-scale frames. The level-matched previews measure −23 LUFS over the original test phrase. Live pickup comparisons and time-effect checks against isolated tracks remain open.

### Artist preset drive verification

All fourteen artist presets load with their named overdrive, distortion, or tube saturation stage active. The desktop preset test renders a 220 Hz probe at −23.7 dBFS peak with the time effects bypassed. It checks for overtone power at low input as well as the named drive stage and state recall. [Preset definitions](src/features/presets/ArtistLeadPresets.cpp) · [Desktop test](tests/presets/ArtistLeadPresetTests.cpp)

In the initial drive pass, the artist presets produced more overtone power on the quiet probe. The ratio of harmonics two through nine to the fundamental rose from −47.8 to −18.7 dBr on **Always with Me, Always with You**, from −26.4 to −16.3 dBr on **For the Love of God**, and from −13.3 to −12.7 dBr on **Sweet Child O' Mine**. The stock DI phrase matched the earlier loudness to 0.1 LUFS across the catalog. The 42 quiet, nominal, and hot DI renders used −8, 0, and +8 dB input offsets. The hottest peak was −8.87 dBFS, with no full-scale frames. The comparison clips are matched to −23 LUFS. Live listening with different pickups remains open.

The rebuilt desktop processor recalled an earlier standalone **Love Thing** snapshot at 13 dB Lucent Drive and 0 dB Input. Selecting the Factory preset switched to 18 dB Drive and +3.5 dB Input. Both paths kept the rig mix at 100% with bypass off. Guitar input troubleshooting now covers the UMC204HD's physical PAD, INST, MIX, and headphone monitor selection. The switch positions and the sound heard through the physical monitoring path still need checking on the interface. [Setup guide](docs/USER_GUIDE.md#connect-and-play)

### Artist preset gain balance

The gain review used the same recorded DI at −8, 0, and +8 dB across all fourteen artist presets. It also rendered 220 Hz probes from −23.7 to −7.7 dBFS peak with time effects bypassed. **Sweet Child O' Mine** was retuned after the previous preset rendered the soft and strong DI at nearly the same loudness. Redcrest stays active at lower drive and level, Loxley runs with less preamp gain and Cascade off, and output trim recovers the nominal listening level. The other thirteen presets produced sample-identical nominal renders before and after the change. [Artist preset definitions](src/features/presets/ArtistLeadPresets.cpp)

| Sweet Child O' Mine measurement | Previous | Updated |
| --- | ---: | ---: |
| Nominal phrase loudness | −20.6 LUFS | −20.6 LUFS |
| Soft-to-strong phrase loudness change | 0.1 LU | 2.3 LU |
| Quiet probe harmonics relative to fundamental | −12.7 dBr | −20.5 dBr |
| Hot probe harmonics relative to fundamental | −12.4 dBr | −15.0 dBr |

In that pass, the Sweet Child preset produced zero full-scale frames at 44.1 and 48 kHz across all three DI levels. The highest peak was −14.09 dBFS. The level-matched previews used the same test phrase at −23 LUFS. [Reference DI](tests/fixtures/audio/reference-di.wav)

### Artist preset saturation review

The next review rendered all fourteen presets with the recorded bridge DI at −8, 0, and +8 dB. It measured single-tone harmonics at 220 Hz and used an equal-amplitude 173 Hz and 257 Hz pair at a combined peak of 0.32 to compare intermodulation with the time effects bypassed. The three retuned presets matched their prior nominal phrase loudness to 0.1 LUFS. The other eleven nominal renders were sample-identical. [Artist preset definitions](src/features/presets/ArtistLeadPresets.cpp)

| Preset | Hot two-tone intermodulation before and after | Soft-to-hot output RMS change across the DI sweep |
| --- | ---: | ---: |
| Sweet Child O' Mine | −8.1 to −17.0 dBr | 2.1 to 6.4 dB |
| November Rain | −8.0 to −9.6 dBr | 0.3 to 2.7 dB |
| Love Thing | −4.7 to −7.3 dBr | 5.1 to 7.1 dB |

The updated Sweet Child uses lower input trim and Redcrest drive, softer Loxley gain and focus, and a lower cabinet high cut. The bundled **Sweet Child Lead** now shares the same drive settings while retaining its Foundry 4×12 and angled Coil D1. Using that modeled cabinet response, its nominal phrase changed from −16.6 to −20.6 LUFS. The added regression checks the bundled file through the processor, verifies moderate drive at normal input and checks that higher input does not bring back the hotter voicing. [Bundled preset](assets/presets/Sweet%20Child%20Lead.ct) · [Artist preset tests](tests/presets/ArtistLeadPresetTests.cpp)

The 42 bridge DI renders at 48 kHz and the 56 additional renders at 44.1 kHz stayed below full scale. The latter used the normalized Wolfgang neck humbucker and Sire T7 combined single-coil recordings at 0 and +8 dB. The strongest peak in that set was −10.35 dBFS. The before and after previews match to −23 LUFS. These are recorded DI checks. Live listening and calibration with the physical guitars and interface remain open. [Guitar-TECHS recording setup](https://guitar-techs.github.io/) · [CC BY 4.0 dataset](https://zenodo.org/records/14963133)

### Artist preset picking dynamics

An earlier review tested all fourteen Factory artist rigs against the same 48 kHz bridge-pickup DI at −8, 0, and +8 dB input offsets. Eleven received lower drive or less gain between the pedal and preamp. Output trim matched the previous nominal loudness to 0.1 LUFS across the catalog. The recorded sweep measures how much the same phrase changes in output RMS across the 16 dB input swing. A separate equal-amplitude 173 and 257 Hz probe at 0.32 combined peak measures six sum, difference, and third-order intermodulation products relative to both fundamentals, with modulation and time effects bypassed. [Reference DI](tests/fixtures/audio/reference-di.wav) · [Artist settings](src/features/presets/ArtistLeadPresets.cpp)

| Retuned preset | Soft-to-hot DI output change (dB) | Two-tone intermodulation (dBr) |
| --- | ---: | ---: |
| Surfing with the Alien | 3.0 → 5.3 | −9.0 → −12.6 |
| Love Thing | 7.1 → 10.3 | −7.3 → −13.4 |
| Cryin' | 1.7 → 3.7 | −8.2 → −15.7 |
| Satch Boogie (Solo) | 3.1 → 6.7 | −5.4 → −10.4 |
| For the Love of God | 1.3 → 3.6 | −8.7 → −12.5 |
| Tender Surrender | 3.7 → 6.9 | −9.1 → −14.4 |
| The Audience Is Listening | 1.3 → 10.4 | −6.4 → −21.9 |
| The Audience Is Listening (Solo) | 0.6 → 9.2 | −7.7 → −21.0 |
| November Rain | 2.7 → 5.2 | −9.6 → −13.8 |
| Welcome to the Jungle | 0.6 → 4.6 | −9.2 → −13.5 |
| Welcome to the Jungle (Solo) | 0.2 → 4.9 | −8.2 → −13.3 |

The nominal **Always with Me, Always with You**, **Satch Boogie** riff, and **Sweet Child O' Mine** WAVs were sample-identical across the comparison. The hottest render peaked at −5.8 dBFS at 48 kHz. Replaying the hot sweep at 44.1 kHz gave the same maximum to 0.1 dB, with no full-scale frames. The desktop regression now requires measurable harmonics from a nominal 220 Hz probe, more than 3 dB of soft-to-hot response, and more than 5 dB of headroom on the hot DI for every artist preset. Sweet Child has a stricter dynamics floor and retains its hot harmonic ceiling and bundled-file recall check. The tests use recorded or generated input. Listening with a guitar through a physical interface remains open. [Desktop regression](tests/presets/ArtistLeadPresetTests.cpp)

## Sweet Child Lead preset

The [preset](assets/presets/Sweet%20Child%20Lead.ct) opened through **Import preset** in the Linux standalone app and round-tripped through the processor with its amp, cabinet mic, effect order, and bypass settings. At 44.1 and 48 kHz, renders at two input levels verified that Redcrest changes the signal after level matching and that Silverline adds a stereo decay that disappears when bypassed. Cinder Wah changed the rendered signal when engaged.

### Sweet Child solo retune

Slash described using a Marshall for the recorded solo. Guitar World's breakdown distinguishes the warmer neck-pickup opening from the later bridge-pickup wah section. The revised rig uses Loxley's Cascade for added sustain, with a low Redcrest output level to keep picking dynamics. Cinder is available for the later section. Silverline uses 30 ms pre-delay, 2.6 s decay, and 33% mix as settings for this rig. [Slash interview](https://www.musicradar.com/news/guns-n-roses-sweet-child-o-mine-song-story-slash-interview) · [Guitar World solo breakdown](https://www.guitarworld.com/features/slash-best-solos)

| Factory measurement | Earlier | Revised |
| --- | ---: | ---: |
| Harmonics relative to the fundamental on a nominal 220 Hz probe | −21.0 dBr | −18.0 dBr |
| Soft-to-hot output RMS change across a 16 dB DI sweep | 6.4 dB | 4.8 dB |
| Two-second stereo tail RMS relative to the phrase | −46.9 dBr | −36.7 dBr |

The bundled Foundry 4×12 and angled Coil D1 render gained 2.8 dB of nominal harmonic power relative to the fundamental and 10.1 dB of relative tail level. Thirty-two renders across 44.1 and 48 kHz exercised both rigs, recorded bridge and neck pickup DI, nominal and +8 dB input levels, and Cinder engaged or bypassed. The highest output peak was −11.2 dBFS. The desktop regression checks nominal drive, hot-input distortion, the Factory stereo decay, and matching controls in the bundled file. The comparison used recorded DI and generated probes. The original isolated solo and live guitar listening remain open. [Factory settings](src/features/presets/ArtistLeadPresets.cpp) · [Desktop regression](tests/presets/ArtistLeadPresetTests.cpp)

## Standalone audio setup diagnostics

The tabbed dialog opened to Devices on a fresh Linux profile with null ALSA. The device, channel, rate, buffer, and MIDI controls remained on Devices. Levels showed live meters and both rig gains. Playback mute stayed selected after switching to Diagnostics and back, and the hardware input mute stayed visible across tabs. At 800 × 600 the dialog occupied 550 × 556 pixels and fit on screen. Native macOS and Windows layout checks remain open. [Settings tabs](apps/standalone/AudioSettingsView.cpp)

A fresh Linux profile opened Audio/MIDI Settings with input muted. Virtual ALSA passed a 220 Hz input into the dialog and showed **Input signal detected** with the input muted and unmuted. The status returned to **Waiting for input signal** when the source stopped. Clearing the selected input or output showed which direction was missing. Reselecting the channels restored the live status and timing estimate. At 44.1 kHz with the 512-sample virtual buffer, the dialog reported a 76.0 ms estimate, including 6.3 ms of DSP latency, and zero driver overruns or underruns. The app restored the audio settings and stayed in Studio when relaunched. The Options menu reopened the dialog. Physical interface measurements and native macOS and Windows checks remain open. [Status panel](apps/standalone/AudioDeviceStatus.cpp)

Editing the setup gains to 6.5 dB input and −8.0 dB output changed the Studio footer and both values in the exported rig. Recalling Harbor Clean updated both setup gains to that rig's 0.0 dB input and −3.0 dB output. With virtual ALSA and audio input enabled, **Mute app playback** silenced the output while the raw input stayed at −6.0 dBFS. The mute state carried over to Live, and unmuting there restored playback and cleared the setup checkbox. The UMC204HD was absent from the host's ALSA device list during this check. [Setup controls](apps/standalone/AudioSetupControls.cpp)

### Windows dropout counters

The Windows CMake overlay generates against JUCE 8.0.12 without modifying the source checkout. Generation checks verified atomic counter reads, updates, and resets in WASAPI, DirectSound, and ASIO, including ASIO's unavailable value. Audio/MIDI Settings uses the driver count when it is available and shows the callback-overrun estimate otherwise. The Linux standalone build passed. Native Windows build and playback checks remain open. [Windows audio overlay](cmake/PatchJuceWindows.cmake)

### Audio device recovery

The `audio-device-recovery` suite verifies that rescanning detects the returning interface, a missing interface leaves the current fallback running, and an unsuccessful reopen restores a previously working fallback. It also checks recovery of a stopped stream and retry after an implicit default device fails to open. The Linux standalone test removed the virtual ALSA endpoint from the device list while the app was running. **Reconnect audio** identified the missing input. Restoring the endpoint and retrying reopened input 2 and outputs 1 and 2 at 48 kHz and 256 samples. Physical USB unplug and reconnect checks and native Windows and macOS testing remain open. [Recovery tests](tests/standalone/AudioDeviceRecoveryTests.cpp)

On an isolated Linux standalone at 125% UI scale, the input mute appeared beside the input gain with no banner below the title bar. Clicking the footer status opened **Audio/MIDI Settings**. Switching the input to **None** while unmuted kept the output active, checked and disabled **Mute audio input**, and showed **No input** in the footer. Restoring the input made the checkbox available and kept it checked. Manually clearing it brought back the input meter. The recovery suite also checks a stopped device and the playback-only case. Native Windows and macOS checks for the mute display and physical device loss remain open. [Input mute and recovery](apps/standalone/AudioDeviceRecovery.cpp)

The recovery suite now simulates an open device whose backend exits with its callback still attached. The standalone polling path closes the stopped ALSA stream, sends exactly one stop to the audio client, and retains the selected rate, buffer and channel masks for **Reconnect audio**. It leaves playback-only audio running and keeps a returned input muted until manually enabled. [Standalone polling](apps/standalone/Standalone.cpp) · [Recovery regression](tests/standalone/AudioDeviceRecoveryTests.cpp)

A controlled UMC204HD test used the native JUCE ALSA callback at 48 kHz and 256 samples with two inputs and two outputs. Generated DI was sent to the Recorder and the hardware playback buffers were cleared. Closing the stream during capture finalized 74,240 frames in each of the Dry DI and Processed float WAVs. The complete DI matched the generated frame sequence. Reconnecting restored the original configuration, and a second take saved 72,192 frames in each stem. [Recorder device-stop handling](src/features/recorder/Recorder.cpp)

### Guitar input gain calibration

The `input-gain-calibration` suite checks the exact four-second window at 44.1 and 96 kHz, a negative peak at the window boundary, rejection of near-rail and invalid input, silence and DC-only input, cancellation, and invalidation after an audio device restart. A real-guitar check across pickups and native Windows and macOS checks remain open. [Calibration tests](tests/standalone/InputGainCalibrationTests.cpp)

In the Linux standalone with virtual ALSA at 44.1 kHz, **Measure input** read a −18.1 dBFS peak while **Mute audio input** was on. **Apply trim** changed the rig input trim from 0.0 dB to +6.1 dB. A −0.4 dBFS peak and digital silence each disabled **Apply trim** and showed the corresponding input advice. Deselecting the input channel cleared the measurement and disabled both actions. [Setup controls](apps/standalone/AudioSetupControls.cpp)

### Guitar input noise floor

The `input-noise-measurement` suite verifies the exact two-second sample window across irregular blocks, RMS after DC removal, digital silence, clipping and invalid input rejection, cancellation, and device-change invalidation. The virtual ALSA test kept **Mute audio input** enabled and read input 2 at −60.0 dBFS RMS from a 0.001-amplitude signal with a DC offset. After enabling input 1 as the first active channel, the dialog dropped the old reading and measured −20.0 dBFS RMS from its 0.1-amplitude signal. [Measurement tests](tests/standalone/InputNoiseMeasurementTests.cpp)

On the physical UMC204HD with input muted, individual measurements at 48 kHz and 256 samples read −98.3 dBFS RMS on input 1 and −97.5 dBFS RMS on input 2. The app cleared the first reading when the active input changed. Selecting 44.1 kHz and 512 samples in Audio/MIDI Settings changed both ALSA streams to that rate and period size. Input 1 measured −98.6 dBFS RMS at the second setting, with zero driver overruns or underruns shown. The readings describe the test setup at its current gain settings. Native Windows and macOS and other interfaces remain open.

### Audio setup clipping warnings

The `audio-peak-hold` suite covers single-sample overloads, positive PCM full scale, independent input and output holds, expiration after two seconds at 44.1 and 96 kHz, and clearing on device restart. In the Linux app at 48 kHz with virtual ALSA, a single full-scale sample on input 2 showed **CLIP** with input muted and output silent. The warning stayed visible after the pulse and then cleared. With input unmuted and the rig bypassed, a 1.125-amplitude test tone showed +1.0 dBFS on both paths. Returning to the quieter tone cleared both warnings after the hold. Physical interface and native Windows and macOS checks remain open. [Peak hold tests](tests/standalone/AudioPeakHoldTests.cpp)

### Interface round-trip loopback

The `audio-loopback` suite verifies exact sample delays at 44.1, 48, and 96 kHz with variable callback sizes, an inverted return, DC offset, and background noise. It also covers a missing, clipped, invalid, or ambiguous return and cancellation. In the Linux standalone, a virtual ALSA route returned the app's probe with a known 4,096-sample delay at 48 kHz. The dialog measured **85.3 ms (4096 samples)** on both runs. The test also checked missing-return feedback, cancellation, the input-mute requirement, and clearing a reading after changing the active inputs. Physical interface and native Windows and macOS measurements remain open. [Loopback tests](tests/standalone/AudioLoopbackMeasurementTests.cpp)

## Linux ALSA device selection

The rebuilt standalone reopened the physical UMC204HD through **Front output / input** at 48 kHz with a 256-sample buffer. ALSA confirmed two capture channels and four playback channels while the app selected input 1 and outputs 1 and 2. The muted settings dialog reported zero driver overruns or underruns and an estimated monitoring latency of 37.8 ms, including 5.8 ms of rig DSP. **Reconnect audio** reopened the device, and the app switched from input 1 to input 2 with capture and playback still active at 48 kHz and 256 samples. This was a USB-only check. A physical round-trip measurement still needs a line-level loopback cable.

With a physical UMC204HD, select **Front output / input** for both ALSA endpoints, set 48 kHz and 256 samples, and open Audio/MIDI Settings with the default single guitar input. The unpatched build crashed in the JUCE input meter. The patched build kept the dialog open while switching the input and output to **None** and back in separate checks. The kernel reported two physical capture channels and four playback channels at 48 kHz. The patch keeps ALSA's physical stream width separate from the channels the app selected. [Build patch](cmake/PatchJuceAlsa.cmake)

The duplex playback check at 44.1 kHz and 512 samples measured the playback queue as the distance between ALSA's application and hardware pointers. The previous build measured −592 to −48 frames. The prefilled stream stayed at least 938 frames ahead, including after switching from input 1 to input 2 in the settings dialog. ALSA ran a four-channel playback stream with outputs 1 and 2 selected. An isolated stereo input test fed a signal only to channel 2 and verified a mono dry take and processed audio on both output channels. [Upstream duplex fix](https://github.com/juce-framework/JUCE/commit/c8193558e11d54e04713436dc1aa50e64c6471ef)

## Noise-control verification

The DSP suite checks threshold hysteresis, exact hold counts, the 63.2% gain time constant at 44.1, 48, 88.2 and 96 kHz, expander knee and range, Peak versus RMS selection, detector filtering, and independent versus stereo-linked action. It checks noise learning and freezing during a decaying note, verifies Quiet Spectrum against seeded noise and a strong tone, and compares 32- and 2,048-frame renders of the externally keyed gate. A bypassed impulse retains its expected lookahead latency.

The native processor suite recalls all thirteen starter rigs, duplicates Precision Gate, restores version 108 state, and verifies a mono host key in the buffer shared by mono input and stereo output. At 48 kHz the selected lookahead adds 144 samples. The existing version 106 and 107 state tests still pass. [DSP tests](tests/dsp/effects/NoiseControlTests.cpp) · [Processor tests](tests/presets/NoiseControlRecallTests.cpp)

The Linux standalone smoke test searched for and mounted all seven new processors at 1350 × 920 and inspected the two-row parameter view at 910 × 671. The Precision Gate hardware switch raised the footer latency from 280 to 424 samples at 48 kHz. The hardware validator passed 123 asset entries. REAPER on Linux loaded two VST3 instances with independent threshold values, exposed a gate threshold automation envelope, and reopened the project with that envelope and both instances intact. The LV2 target built. Host-side LV2 behavior and native macOS and Windows validation are still open.

The simplified editor pass checked the seven pedal faces, switched Adaptive Silence to Manual from its hardware toggle, and checked Quiet Spectrum in the compact Parameters view. The LCD and manual Learn Noise controls were removed from the editor. The Gear browser and noise-control recall tests passed after the change. [Hardware editor](src/ui/hardware/HardwareStage.cpp) · [Control coordinates](assets/hardware/manifest.json)

The label pass inspected all seven pedals plus Hush, Stillwire and Breakline at 1350 × 920 and 910 × 671. The control legends use the mounted control centers and keep the selector choices in the tooltip and Parameters view. The relocated Adaptive switch selected Manual, and the labeled Lookahead switch changed the reported latency to 424 samples at 48 kHz. The hardware validator, Gear browser test and noise-control recall test passed. [Legend painter](src/ui/hardware/PedalArtwork.cpp) · [Control placement](assets/hardware/manifest.json)

### Recorded DI comparisons

For each mode, the comparison renders the same fixture with seeded noise and 60 Hz hum through the same factory rig with the noise control bypassed and enabled. Playback levels are matched to −23 LUFS over the phrase. The noise measurement uses the pause before playing. The pick measurement uses the opening pick, and the sustain measurement uses the last held note. These measurements describe one performance at one calibrated input level.

| Mode | Noise reduction in the pause | Pick level change | Held note change |
| --- | ---: | ---: | ---: |
| Silent Core | 40.00 dB | −0.03 dB | 0.00 dB |
| Iron Gate | 80.26 dB | 0.00 dB | 0.00 dB |
| Velvet Gate | 3.07 dB | 0.00 dB | 0.00 dB |
| Adaptive Silence | 28.00 dB | −0.03 dB | 0.00 dB |
| Precision Gate | 45.00 dB | −0.15 dB | 0.00 dB |
| Signal Guardian | 48.00 dB | −0.01 dB | 0.00 dB |
| Quiet Spectrum | 7.17 dB | −0.18 dB | −0.01 dB |
| Breakline | 1.98 dB | 0.00 dB | 0.00 dB |

No render hit full scale. The noise test's choice of input level matters. With the earlier, louder noise fixture, the peak in the pause opened Silent Core and Velvet Gate at their factory thresholds. For live use, use the detector reading to set the threshold for the actual room or interface. Human listening for clicks, musical-noise artifacts and differences across pickups remains open. [Comparison script](tools/audio-analysis/compare_noise_controls.py) · [Reference guitar DI](tests/fixtures/audio/reference-di.wav)

### Factory preset input cleanup

The 48 kHz Factory catalog sweep used a −72 dBFS RMS fixture with seeded noise and 60 Hz hum, a softly played DI excerpt at −12 dB trim, and a decaying 220 Hz note. Fourteen Factory presets without input cleanup produced at least −70 dBFS RMS during the idle window. Those presets use Velvet Gate first in the rack, with a −60 dBFS threshold, 15 dB maximum reduction, 2 ms attack, 100 ms hold, and 400 ms release.

- **Artist presets** — Surfing with the Alien, Always with Me, Always with You, Satch Boogie, Cryin', For the Love of God, Tender Surrender, November Rain, Welcome to the Jungle, and Welcome to the Jungle (Solo).
- **Amp presets** — Ember Crunch, Fieldnote Breakup, Ironwake Rhythm, Loxley Lead, and Orison Lead.

In the gated rigs, idle output fell by 4.7–8.7 dB. The quiet phrase and the last 280 ms of the decaying note changed by less than 0.01 dB. The processor regression checks a clean rig's recall, preservation of an imported cabinet IR in a gated amp preset, and the attack, sustain, and delay tail of the gated Welcome to the Jungle rig. Interface-specific threshold and live pickup checks remain open. [Factory gate voicing](src/features/presets/NoiseControlPresets.cpp) · [Processor regression](tests/presets/NoiseControlRecallTests.cpp)

Both bundled Sanctuary Lead files already contain an active Hush. The bundled Sweet Child Lead measured −72.1 dBFS RMS in the idle window with its Foundry 4×12 and angled Coil D1 mic, below the cutoff for adding Velvet Gate in this pass.

## Multitrack V2 regression

The December 18, 2026 Linux Release checkout has local JUCE 8.0.12, NAM 0.5.4, Eigen and JSON headers under `build/dependencies`. The older desktop cache refers to a removed checkout. From the repository root, the equivalent configuration and checks are

```sh
deps="$PWD/build/dependencies"
sysroot="$deps/desktop-sysroot/usr"
cmake --preset desktop -B build/verified \
  -DCYFRIN_JUCE_SOURCE="$deps/JUCE-8.0.12" \
  -DCYFRIN_NAM_SOURCE="$deps/NeuralAmpModelerCore-0.5.4" \
  -DCMAKE_PREFIX_PATH="$sysroot" -DEigen3_DIR="$sysroot/share/eigen3/cmake" \
  -DCYFRIN_NAM_JSON_INCLUDE="$sysroot/include/nlohmann"
cmake --build build/verified --parallel 4
ctest --test-dir build/verified --output-on-failure -R '^(recording-project|recorder|practice)$'
ctest --test-dir build/verified --output-on-failure -j3
build/verified/cyfrin-recording-project-tests build/v2-verification/fresh
build/verified/cyfrin-recording-project-tests --long-capture 300
```

Use an unused fixture directory. Run the accelerated long test separately with several GiB free on the temporary volume. The last argument allows up to 300 seconds for publication. The baseline passed 48/48. During a concurrent run recorder, practice and looper timed out and performance-video observed 39 preview updates against a minimum of 40. An isolated rerun passed 48/48. The standalone, VST3 and LV2 rebuild with composite pedal replay passed all 48 tests in 57.97 s. Adding the writer stall regression brought the Linux total to 49/49 in 60.14 s. See the writer logs `build/v2-verification/overrun-rebuild.log` and `overrun-full.log`. The subsequent standalone, VST3 and LV2 rebuild passed all 50 Linux tests in 63.54 s. See `cue-rebuild.log` and `cue-full.log` in the same directory. See `build/v2-verification/rebuild.log` and `full.log`. Do not infer real-time disk performance from the accelerated capture. [Measured results](PERFORMANCE.md#multitrack-project-renderer)

On the revised build `--long-capture 300` verified all 172,800,000 frames per stem at 96 kHz. Saving took 101.843 seconds. See `build/v2-verification/queue-long.log`. This accelerated workload is separate from the four-second stop deadline for the paced overdub test.

The Linux Release build with the [revised writer queue](PERFORMANCE.md#project-writer-queue-under-storage-pressure) compiled standalone, VST3 and LV2. One CTest run received SIGTERM after three passes. A fresh run passed all 51 in 68.13 s. See `build/v2-verification/boundary-all-build.log`, `boundary-full.log` and `queue-full.log`. The five focused tests passed separately, including temporary WAVs reopened at the first file sync. See `queue-check-details.log`, `early-sync-before.log` and `early-sync-after.log`.

The [project tests](tests/recorder/RecordingProjectTests.cpp) inject independent input impulses and 137 frames of processing latency at 128 and 511 frames per callback. They compare every recorded sample, inspect hidden handles and compare surrounding audio. Other tests exercise the closed-editor callback, queue exhaustion, saved loop takes, three linked phrases, a full continuous DSP render, overlapping count-in, a tempo and meter change, Hall history on seek, batch collision preflight and mono DI padding. On Linux, a 32 KiB process-local file size limit produces real short writes inside a disposable project. It exercises metadata rollback, an identified processed-stream failure and recovery of the DI into a copy. Checkpoint recovery simulates interrupted publication. Actual power loss and a volume-wide ENOSPC event remain untested.

### Project dates, punch fades and region audition

Use the Release build above and run the following checks with disposable projects.

```sh
ctest --test-dir build/verified --output-on-failure -j2 -R '^(recorder|recording-project|live-rig-seek|writer-stall|project-crash)$'
```

- [projectDates](tests/recorder/RecordingProjectTests.cpp) removes both date fields, migrates the legacy revision, restores an edit against a newer disk timestamp, checks the backup, starts a new identity and rejects missing, mistyped and reversed dates. portableProject checks relocation. The [Linux child process](tests/recorder/ProjectCrashTests.cpp) also checks that refused backup or manifest publication leaves the in-memory modification time unchanged.
- punchReplacement compares hard cuts with a 5 ms linear overlap at 48 kHz using 128- and 511-frame callbacks. The test compares each left-channel sample against the two independent renders, verifies identical samples outside [1003, 9017), checks the linked envelopes and restores the previous edit. A 31-frame source handle initially exposed unequal ramps. The corrected pair spans 30 sample intervals on that edge and 239 on the opposite edge. interruptedPunch caps the 20 ms setting at two 116-frame overlaps when only 232 wet frames survive, including recovery from the journal.
- regionAudition plays 603 frames from frame 4319 with a saved loop enabled. Two 511-frame calls check both channels against a full-reader crop, silence beyond the end, playhead and loop preservation. The standalone also uses the cued source end when an isolated clip finishes before the end of the song.
- For native verification, open a disposable 48 kHz session with looping enabled and a **Solo** region from frame 12000 to 60000. Choose **Timeline → Punch crossfades → 5 ms**, focus the timeline and undo. Verify 5 then 0 in `project.json`, unchanged creation time and an updated save time. Choose **Timeline → Song regions → Audition Solo**. Expect **End of audition** at 00:00:01.250 and the original loop still enabled. This passed on a 1440 × 880 JUCE window under Xvfb with a null ALSA device and no physical playback.

Local evidence under `build/v2-verification/` includes `dates-check-milestone.log`, `punch-fade-milestone.log`, `audition-milestone.log`, the failing `edge-before-check.log`, the passing `edge-after-milestone.log`, `AuditPunchFades.png`, `AuditPunchSaved.json`, `AuditPunchUndo.json`, `AuditRegionMenu.png` and `AuditRegionEnd.png`.

### Arrangement boundary and save progress

Run the [focused Recorder suite](#project-dates-punch-fades-and-region-audition). The [arrangementBoundary test](tests/recorder/RecordingProjectTests.cpp) starts 237 frames before one hour at 48 kHz. With 128-frame blocks and offsets of −43, 0 and +43 frames it expects 237, 237 and 194 recorded frames. No message timer runs. It checks the last sample, WAV length and placement after reload. Additional cases cover an offset past the end, a loop shifted before zero, both exclusive punch edges, one-frame intersections and roll handles.

For a native check, use a disposable 48 kHz arrangement with its last clip ending at frame 172,799,763, a +43 frame recording offset and looping off. On Xvfb with the null ALSA device, arm a linked guitar lane and choose **Go to end**, then **Record**. Both WAVs measured 194 frames with ffprobe and both clips started at 172,799,806. The clock initially remained at 00:59:59.995 on this sub-tick take. After following the final playback position it showed 00:59:59.999, the last unshifted input position rounded down to milliseconds. Local evidence includes `build/v2-verification/BoundaryClockSaved.png` and `boundary-clock.log`.

On Linux [delayedFinalSync](tests/recorder/WriterStallTests.cpp) stops during the last callback reservation and pauses each linked WAV at its file sync call. Before the first sync both partial WAVs must decode to exactly the submitted block. The initial run failed on Processed.partial.wav. After a final checkpoint for changed files both decoded correctly. At the second sync the test checks the worker state, refusal to start another take and both partial files. After another callback it releases the writer. A successful sync must preserve exactly the first block on both stems. A forced EIO must retain both partial files and identify the failed stem.

The long capture and both overdub load commands print the elapsed time and queue depth at observed stage changes. Polling sleeps for 1 ms between checks and can miss short stages. A timeout logs the last observation and queue before teardown joins the worker. Overdub tests retain their four-second save deadline. The separate accelerated capture accepts the explicit timeout shown above.

### Recording capacity and callback checks

[recordingCapacity](tests/recorder/RecordingProjectTests.cpp) checks mono and stereo device outputs, independently enabled DI files, two rigs, additional channels, overlapping assignments, bit depth, rate, an exact minute boundary, zero free bytes and unavailable volume data. On Xvfb with a null ALSA device, arming Rhythm L displayed the disk estimate for a 48 kHz, 24-bit session with stereo processed audio and mono DI. Disarming the lane removed it. See `build/v2-verification/CapacityArmed.png` and `CapacityStopped.png`.

On 64-bit Linux the recording-project executable uses a [thread-local heap counter](tests/recorder/CallbackHeapProbe.cpp) around its direct standalone processBlock calls. A positive control allocates and releases storage through both C and C++. The initial check counted JUCE's empty HeapBlock destruction. The probe now excludes free(nullptr), which releases no memory. It checks ordinary malloc, calloc, realloc, free, scalar and array new, nothrow new and sized and unsized delete. Calls internal to shared libraries, custom pools, over-aligned allocation, blocking and other threads are outside its coverage. Production binaries do not link this probe.

### Overdub load check

Run separately from the suite to limit unrelated disk activity. The executable uses temporary projects, generated input and the standalone processor with its editor closed. No audio device is opened.

```sh
cmake --build build/verified --target cyfrin-recording-project-tests --parallel 4
/usr/bin/time -v build/verified/cyfrin-recording-project-tests --overdub-load
```

[overdubLoad](tests/recorder/RecordingProjectTests.cpp) paces 128-frame blocks at 48 kHz. It opens 4, 8 and 16 independent playback WAVs plus a monitored guitar lane, taps DI and processed output, polls the actual writer preview, and bounces an immutable pre-capture snapshot. It checks export overlap, progress of the waveform, 96,000 frames of non-silent audio per file, exact float DI samples, both channels of the concurrent export against a separate render within 1e−6, and muted DI on reopen. Timings are observations, with no machine-specific threshold for passing the test. [Results](PERFORMANCE.md#monitored-overdub-with-concurrent-export) and the local log `build/v2-verification/load-final.log` cover the second run with full export comparison.

### Sustained overdub and export

Run this opt-in workload separately from CTest and the long capture benchmark. It needs a writable temporary volume with at least 512 MiB of free space and can write about 1.8 GB cumulatively. It opens no audio device.

```sh
cmake --build build/verified --parallel 4 --target cyfrin-recording-project-tests
/usr/bin/time -v build/verified/cyfrin-recording-project-tests --sustained-overdub
```

The [same processor fixture](tests/recorder/RecordingProjectTests.cpp) plays 16 independent stereo sources for one minute, records linked DI and rig output, samples the writer queue and reads waveform peaks. One background worker renders the original mix repeatedly while the take is recording, up to 64 exports. It compares every subsequent WAV byte for byte with the first, discards the extra file and checks the reference against a separate render at 1e−6 per sample. The test verifies 2,880,000 frames per file, exact generated DI samples, non-silent wet output and a muted DI on reload.

The initial run exceeded the four-second writer timeout. Both finished WAVs had the correct frame count and a separate check matched the full dry input. The traced rerun passed before the final header fix, so the initial delay remains unexplained. The updated build passed the same timeout. See [timings](PERFORMANCE.md#sustained-recording-and-export) and local logs under `build/v2-verification/` including `sustain.log`, `sustain-first-verify.log`, `sustain-traced.log`, `sustain.trace` and `sustain-final.log`.

A later run stopped after 1,858,688 frames. The earlier diagnostic combined short capture, lack of export overlap and missing waveform progress. The test now records the actual stop notice, position and queue sample. The revised queue passed the full minute with a peak of 101,888 queued frames and 64 matching renders. Save completion took 2.23 s. See `build/v2-verification/drain-sustain.log` for the failure and `queue-sustain.log` for the repeat.

### REAPER transfer from the generated project

For a host check with REAPER and FFmpeg installed, run

```sh
fixture="$PWD/build/v2-verification/fresh/Automation"
python3 tools/audio-analysis/verify-project-transfer.py prepare "$fixture"
/opt/REAPER/reaper -newinst -nosplash -renderproject "$fixture/Transfer.rpp"
python3 tools/audio-analysis/verify-project-transfer.py check "$fixture"
```

The script prepares three stereo sources at zero with unity levels, no fades and play rate 1. REAPER 7.86 Linux rendered 15,000 frames at 48 kHz. Both transients aligned. Peak absolute error against the pre-master float crop was 3.42726707e−7 with a 1e−6 threshold. The fixture excludes nonlinear master processing. The host check covers WAV import and offline summing. A separate host run used a disposable REAPER home with the Release VST3 directory on its scan path. A hand-written effect block produced a missing-effect warning. Adding the effect with REAPER’s TrackFX_AddByName and saving with Main_SaveProjectEx resolved it. The host identified 3,348 parameters. With the effect on Group 1, NativeRender.rpp rendered VstRender.wav with 15,000 stereo frames and a 0.35236645 peak change from the dry Scan.wav control. After the final rebuild, REAPER rendered `PostGestureVst.wav` with zero peak difference from `VstRender.wav` across 30,000 decoded float samples. This checks processing and state loading. Device routing and listening remain open.

Local evidence from this session is under `build/v2-verification/`. The `delivery/Automation` folder contains the reference Solo.wav, grouped stems, Transfer.rpp and REAPER.wav. `delivery/Composite` contains the assembled DI and reamped output. The later `session-test/Studio session` directory contains the closed-editor performanceSession fixture. Performance.wav, Practice.wav, Dry and Grouped were delivered from its reopened manifest. `Swipe.png`, `Mixer.png` and `Batch.png` show the native 1440 × 880 standalone window in an isolated Xvfb display with audio devices disabled. Open Composite, zoom in, expand four passes, drag across two phrases on pass 3 and undo. Confirm both DI and processed boundaries change together and DI stays muted. Mixer200.png shows 200% scale at 2880 × 1760. Compact.png shows the same session resized to 900 × 640. These tests used a virtual display.

The later `release-run/Studio session/Performance.wav` is a master rendered from the generated acceptance session. The corresponding host transfer is in `release-run/Automation/Transfer.rpp`. The retained examples use generated inputs and are local build artifacts.

The reversibleFreeze test plays a 12,001-frame DI phrase starting at source offset 137 through an independent processor with four seconds of decay. Frozen and unfrozen output at 48 kHz must match the original live render within 1e−6 per channel sample. The test moves the offset, corrupts and removes a disposable cache, checks a rebuild and a −6 dB post-cache fader change, and opens the portable source. The [live seek test](#live-rig-seek-and-invalidation) extends this to external assets.

The phraseAssembly test also reads the rendered automation file for passes 2, 4 and 1. It checks five wah events at frames 0, 17, 4,001, 8,002 and 11,992 and the restored positions at each cut. The retained timeline is `build/v2-verification/pedal-check/Composite/Composite - Reamped (3)/Rig Automation.json`. The test does not measure the audible effect of a pedal sweep.

The linked fade test reloads a 5 ms preference and checks 240 samples across both DI and wet transitions. The playback tail test compares 86,400 frames with the offline Hall tail and holds the playhead at the last clip. The in-mix comparison uses separate hard-panned guitar and backing channels. The idea test checks the last 1,440,000 samples from input 2 across 511-frame callbacks and rejects the prior project and device epoch. MIDI tests inject controller presses through the standalone processor and exercise assignment reload and repeated presses. Practice uses 257-frame blocks and verifies a 48,000-frame silent interval. These checks do not exercise a physical switch or input.

On a physical two-input interface, select 48 kHz and 24-bit WAV, disable hardware direct monitoring for Auto and On, then measure loopback with a safe line-level connection. Record separate rhythm performances and a four-pass lead over backing. Punch with two bars before and one after. Verify isolation, compare offsets before and after calibration, listen for edits and effect decay, and test the footswitches. Disconnect only during a disposable take. Reopen a recovery copy and compare the last verified frames with the source WAVs. Repeat with hardware direct monitoring and software monitoring Off. Repeat the editor, plug-in and device checks at high DPI on each supported OS.

### Live rig seek and invalidation

The test is registered when the NAM example model and cabinet impulse are available. To repeat the short regression and the separate two-minute run from this checkout, use

```sh
cmake --build build/verified --parallel 4 --target CyfrinTone_Standalone cyfrin-recording-project-tests
ctest --test-dir build/verified -R '^(live-rig-seek|recording-project)$' --output-on-failure -V
build/verified/cyfrin-recording-project-tests --rig-seek \
  build/dependencies/NeuralAmpModelerCore-0.5.4/example_models/lstm.nam \
  assets/impulse-responses/kindling-1x8.wav 120
```

The test renders a generated mono DI through disposable copies of the real model and impulse. It compares 511-frame playback across wraps with the frozen output and requires one preparation. Changing either dependency while preserving its size and timestamp must invalidate the cache. Restoring its contents must restore eligibility. Cancellation checks cover an already stopped reader and disposal of unfinished freeze audio. They do not measure cancellation latency.

See [timings](PERFORMANCE.md#live-rig-loop-timing) and local logs `build/v2-verification/rig-seek-before.log`, `rig-seek.log` and `rig-120.log`. The first run failed on repeated preparation. The revised reader passed both durations with zero peak sample error.

### Headphone routing and Touch

Run the recording-project test above. The headphoneCue case configures four standalone outputs, verifies silence on the inactive pair and rejects the same layout in a hosted processor. It arms stereo inputs 3 and 4 on the shared buffer, checks polarity, the pre-fader sum, send metering, mute after the 480-frame ramp and a headphone-only click. All 512 frames of the 32-bit float stereo take retained the two input values. The stereo device reset disabled the pair. This is a processor test with generated audio.

For the native check use an isolated settings folder, a disposable project and a device with four enabled outputs. On Linux the Xvfb run used a virtual ALSA null PCM at 48 kHz with 256-frame buffers, two inputs and four outputs. With only two outputs the extra settings were absent. With four, enable **Project → Headphones and click on outputs 3 + 4** and save 35% on Rhythm L in **Track settings**. The manifest recorded a linear send of 0.35 under schema 11.

For each gesture start from Read with an empty envelope. Use a long active clip, select **Touch level**, **Touch balance** or **Touch Hall send** in Mix automation, then **Save mode**. Play, drag vertically on the armed lane, release, stop and inspect the saved points. Undo once. Each run used a fresh copy of a 100-second repeated performance. Seven points fell inside clips, only the selected dimension varied and the last point returned to the prior value 480 frames after release. Undo restored the empty envelope. An initial automated Hall selection saved no points. Repeating with slower menu input and visually confirming Touch Hall send passed.

Local evidence in `build/v2-verification/` includes `CueMenu.png`, `CueTrack.png`, `GestureOption.png`, the GestureLevel, GestureBalance and GestureHall Saved screenshots and the corresponding Saved and Undo JSON files. The virtual clock is unpaced. Physical channel mapping, click isolation at the jacks, perceived response and listening checks remain pending.

### Interrupted capture and metadata replacement

Run the Linux [project crash test](tests/recorder/ProjectCrashTests.cpp) and [recovery fixtures](tests/recorder/RecordingProjectTests.cpp) with

```sh
cmake --build build/verified --parallel 4 --target cyfrin-project-crash-tests cyfrin-recording-project-tests
ctest --test-dir build/verified -R '^(project-crash|recording-project)$' --output-on-failure -V
```

The parent creates a private disposable directory for six child processes. Each child drives the production Recorder with generated mono DI, stereo processed audio and a second mono input at 48 kHz. Only the crash test executable intercepts POSIX rename. Abrupt child exits bypass C++ destructors and normal transport shutdown. The parent must reopen the project and compare every placed channel sample, including float peaks above unity and the muted DI at frame 1,003.

| Interruption | Required result |
| --- | --- |
| Early exit after the first 4,096 frames | Discover and restore the first checkpoint in a sibling project. |
| Exit after the next header refresh | Restore all 8,192 frames from the two writes. |
| Exit before manifest rename | Reopen the last complete revision and recover the take from the journal. |
| Exit immediately after manifest rename | Reopen the new revision, retain the previous backup and prevent duplicate placement. |
| I/O error replacing the manifest | Fail the save and preserve the original project and recoverable take. |
| I/O error publishing the backup | Fail before changing the live manifest. |

Before the fix the first checkpoint was missing and a refused rename returned success. The revised worker and [metadata helper](src/features/recorder/ProjectMetadata.h) passed all six scenarios. The isolatedRecovery cases cover a wrong-rate first stem, a lone second processed rig, a lone microphone, unrequested short files and a stale partial beside a valid final WAV. Every surviving input retained all 1,024 test frames. See local `build/v2-verification/crash-before.log`, `crash-check.log`, `isolated-before-check.log`, `stale-before-check.log` and `recovery-milestone.log`. The full Linux rebuild and all 51 tests passed in 64.71 s of test time. A separate silent UMC204HD check at 48 kHz and 128 frames passed controlled close and reopen with exact input files and zero reported xruns. See `crash-all-build.log`, `crash-full.log` and `umc-48000-128-checkpoint.log` in the same directory. Power removal, kernel failure and complete volume exhaustion are separate unverified cases.

### Silent UMC204HD duplex check

The [Linux duplex check](tests/recorder/DuplexCheck.cpp) is opt-in and excluded from CTest. Close applications using the interface before the direct ALSA run. The probe opens two inputs and four outputs six times across 44.1, 48 and 96 kHz. Capture mode writes short recordings from both physical inputs to a private folder under `/dev/shm` and removes that folder on normal return or exception. The processor uses separate buffers so only zeros reach the hardware outputs. The interface’s own hardware direct monitor remains under the operator’s control.

```sh
cmake --build build/verified --parallel 4 --target cyfrin-duplex-check
check=build/verified/cyfrin-duplex-check
device='UMC204HD 192k, USB Audio; Direct hardware device without any conversions'
"$check" --probe "$device"
"$check" --capture "$device" 48000 256
```

The December 18 run used the UMC204HD 192k, USB ID `1397:0508`, in direct hardware mode. The Linux driver reported 24 valid bits in S32_LE. The first 48 kHz/256 and 96 kHz/128 opens intermittently returned ENXIO. A setup trace showed hardware parameters accepted before the capture PREPARE ioctl failed. A single PREPARE retry after 50 ms also failed. The [JUCE overlay](cmake/PatchJuceAlsa.cmake) now reapplies the negotiated parameters only for that error with the PCM still configured. A six-open trace showed six transient PREPARE errors recovered within the retry limit. Four subsequent untraced sequences passed all 24 opens.

For each of the [six final configurations](PERFORMANCE.md#umc204hd-duplex-timing), the first take closed the stream during capture. The second reopened the same processor and interface, then ended at two seconds plus 137 frames. The test checks both raw files against the callback samples, verifies the stereo wet header, checks internal main silence and cue click activity, then compares journal recovery and project reload. All runs passed. A controlled close exercises the JUCE stop path. Cable removal, jack-level click isolation, acoustic playback and analog loopback remain untested.

The deterministic interruptedPunch regression initially failed because 280 unavailable wet frames replaced the original. It now compares that interval sample for sample after direct placement and journal recovery and rejects an out-of-range rendered count. The dual rig test also stops at a loop boundary with different processing delays, checks both wet clip lengths and both complete DI lanes, and verifies selection of the previous complete pass.

After the fixes the full Linux Release build and all 50 CTest cases passed in a 63.26 s test run. Hardware checks are separate. Local evidence under `build/v2-verification/` includes `duplex-all-build.log`, `duplex-full.log`, `device-loss-before.log`, `device-loss-check.log`, `umc-probe-before.trace`, `umc-probe-retry.trace`, `umc-probe-params.trace`, `umc-probe-final-1.log` through `umc-probe-final-4.log` and the six `umc-<rate>-<period>-final.log` files.

### Writer stall and device clock

The Linux-only [test executable](tests/recorder/WriterStallTests.cpp) wraps POSIX write and fsync in the test binary. Only the take writer waits, after all streams open. The original write resumes with the same data. CTest uses a paced software clock with 256-frame blocks at 48 kHz. The optional device check uses a selected ALSA playback clock with two silent output channels and no microphone or instrument input. Use an idle endpoint and substitute its exact JUCE output name.

```sh
cmake --build build/verified --parallel 4 --target cyfrin-writer-stall-tests
ctest --test-dir build/verified -R '^writer-stall$' -V
build/verified/cyfrin-writer-stall-tests --list
build/verified/cyfrin-writer-stall-tests --alsa 'USB Device 0xdb0:0x422d, USB Audio; Direct hardware device without any conversions'
```

The test tracks successful fsync calls and subsequent writes for all three WAVs. Before the fix, a header write followed the last sync. Now the final header precedes the sync for each stem. The [delayedFinalSync fixture](#arrangement-boundary-and-save-progress) rejects the processed file sync with EIO, checks the failure notice, retains both partial files and rejects a successful take. These are injected Linux file errors. They do not establish survival after physical power loss. Local logs include `build/v2-verification/last-header-test.log`, `final-sync-test.log` and `sync-fault-milestone.log`.

The current test holds the writer through 495 or 795 more callbacks during a stereo backing overdub. It computes the expected queue limit from the already written prefix and four seconds of capacity for this configuration, rounded down to a whole callback. It checks the stop reason, playback position, lengths and every sample of mono DI, a second mono input and both processed channels. The three WAVs and backing live in a disposable folder. The earlier two-second queue test used 120 or 420 callbacks. Its original failure began at frame 99,503 of 99,840, precisely 337 frames from the end. After the delayed-output fix both software and USB playback clocks passed the earlier test. Only the software clock has run with the [longer queue](PERFORMANCE.md#project-writer-queue-under-storage-pressure). See [measured results](PERFORMANCE.md#writer-stalls-on-an-alsa-playback-clock) and `build/v2-verification/stall-regression.log` for the paced run.

### REAPER VST3 and LV2 comparison

On Linux, add the Release VST3 and LV2 directories to the corresponding REAPER plug-in paths and rescan. Open separate copies of Transfer.rpp from the [stem check](#multitrack-v2-regression). Insert the default Cyfrin Tone effect on Group 1 only. Use a different format and output filename for each copy. Save, reopen and render both projects. REAPER 7.86 loaded the LV2 URI `urn:cyfrin:tone` with 1,270 exposed parameters. The [processor](apps/plugin/Processor.cpp) defaults to a mono guitar input and an optional stereo Gate Key. The LV2 manifest fixes this layout. REAPER negotiated a stereo main input for VST3.

For the original unequal stereo source the left outputs matched and the right differed by up to 0.02458644. To compare like inputs, make the following copy and replace Group 1's source in both projects. Leave the other two tracks untouched. Use fresh render filenames.

```sh
ffmpeg -i "$fixture/Automation Stems/Group 1.wav" -af 'pan=stereo|c0=c0|c1=c0' -c:a pcm_s24le "$fixture/MatchedGuitar.wav"
```

Local artifacts under `build/v2-verification/` include `StallLV2.rpp`, `StallVST3.rpp`, `MatchedLV2.rpp`, `MatchedVST3.rpp` and their WAVs. With matched input the 15,000 stereo frames at 48 kHz were identical. The new VST3 render with the original input also matched the prior VST3 build exactly. After the standalone output change, REAPER rendered `CueLV2.rpp` and `CueVST3.rpp` with device audio disabled. All 30,000 float samples matched each other and the earlier matched VST3 render exactly. The test covers offline processing and host project reload. Interactive editor operation and live Gate Key routing in LV2 remain untested.

## Multitrack project verification

```sh
cmake --preset desktop
cmake --build --preset desktop --target CyfrinTone_Standalone cyfrin-recording-project-tests
ctest --preset desktop -R '^(recording-project|recorder|practice|performance-video)$'
build/desktop/cyfrin-recording-project-tests build/project-verification
```

Choose an unused directory for the example run. It keeps its generated project, WAV and FLAC mixes, aligned WAV stems, and a simulated two-input take. The test checks sample-rate conversion, one-sample clip placement, fade boundaries, stereo balance, mute and solo, loop wrapping, stalled playback, versioned manifest round trips, the previous manifest, path validation, and export. A standalone processor fixture plays the arrangement while capturing two distinct mono signals and stereo rig output. It checks pause, continuation, and an exact punch endpoint at variable callback sizes.

The Linux standalone application was opened on an isolated 1440 × 880 X11 display. The project picker opened the generated arrangement, both source waveforms loaded, and **Split at playhead** saved two contiguous clips and retained the previous manifest. Horizontal zoom kept the split and playhead aligned. The cropped application screenshot is generated in `build/multitrack-demo/Recording-Projects.png` in the verification workspace. Physical-device synchronization, native macOS and Windows, and long-session audio stress remain open. [Project verification source](tests/recorder/RecordingProjectTests.cpp)

The final Linux desktop run passed all 46 tests, including Recorder and performance video. A previous video run fell below the generated preview cadence threshold and passed on the subsequent full run. Linux standalone, VST3, and LV2 targets built successfully.

The shared Recorder transport was checked on the isolated Linux display with the generated loop session. **Recorder → Project → Open project** replaced the saved-take timeline in place. Selecting a linked loop pass updated the manifest. **Project → Show saved takes** restored the take browser and camera controls under the same four transport buttons. The expanded project test drives the standalone processor through uneven loop callback sizes, verifies a partial last pass and linked input alignment, and recovers a synthetic interrupted take from unequal WAV checkpoints using its saved placement journal. The final Linux desktop run passed all 46 tests. The standalone, VST3, and LV2 targets built successfully. [Project tests](tests/recorder/RecordingProjectTests.cpp)

The live mixer regression opens pre-fader tracks through the same playback path as Recorder. It verifies overlapping mono and stereo clips, exact loop wrapping, changes to already-buffered audio, a 10 ms transition, stereo peak and RMS readings, clipping hold, and agreement with offline mixdown. It also verifies that master mute preserves the separate monitor signal and leaves pre-master stem exports audible.

The Linux standalone displayed the Mixer dock under the existing Recorder timeline. Editing a fader and toggling master mute updated the generated project's manifest. The Linux standalone, VST3, and LV2 builds succeeded and all 46 desktop tests passed.

### Unified Recorder workspace

The Linux standalone was verified on an isolated 1440 × 880 X11 display with a temporary take library and a copy of the example project. Recorder displayed New project and Open project above the existing backing waveform. Opening the example loaded its two tracks. The shared Mixer button showed both track strips and the master strip. Review take displayed the saved DI, Processed, and Microphone waveforms in place. Files → Import selected stem into project returned to the arrangement and saved exactly one new Processed clip in the disposable project manifest. Project → Close project returned to the empty arrangement with the saved take and backing still visible. The Video menu enumerated the attached UVC camera from this workspace. Physical capture timing and native Windows and macOS UI checks remain open. [Recorder](src/ui/components/recorder/RecorderView.cpp) · [Project arrangement](src/ui/components/recorder/RecordingProjectView.cpp)

Linux standalone, VST3, and LV2 built successfully. All 46 desktop tests passed, with the performance-video cadence test run on its own.

### Project export regions and timeline snapping

The project test compares every sample of a float WAV region against the same range in the full mix. It verifies a common start and length for WAV stems, cancellation after writing the final mix block, and cleanup after cancellation partway through a stem set. It also checks fractional-tempo grid positions, marker priority, clip-edge snapping, exclusion of the moving clip's old edges, and manifest defaults for older projects.

On the isolated Linux standalone display, the native export picker wrote a 2,990-frame region WAV at 48 kHz from the example project's loop points. Selecting quarter notes changed the ruler and saved the setting in `project.json`. Linux standalone, VST3, and LV2 built successfully. All 46 desktop tests passed, with the performance-video test run separately. [Project tests](tests/recorder/RecordingProjectTests.cpp)

### Per-track input monitoring

The project playback regression feeds two active hardware inputs while auditioning a saved stereo arrangement. Both channels match the project mix sample for sample within floating-point tolerance. Stopping restores the input monitors, and an overdub still hears the armed inputs while the raw stems retain their original levels. [Monitor test](tests/recorder/RecordingProjectTests.cpp)

The standalone processor test drives two distinct simulated hardware inputs. It checks the default rig and raw-input monitoring choices, per-track pan and gain, a 10 ms switch ramp, solo, and global input mute. An overdub with the monitor faders active retains the original samples and alignment in both recorded input files. Saving and reopening the project preserves the monitor choices.

The Linux standalone showed **Mon** in both the timeline and mixer on an isolated 1440 × 880 display. Turning the guitar monitor off in the timeline and back on in the mixer updated the disposable project's manifest. The control for the unavailable second hardware input stayed disabled. Linux standalone, VST3, and LV2 built successfully and all 46 desktop tests passed. Listening through a physical two-input interface and native Windows and macOS checks remain open. [Processor test](tests/recorder/RecordingProjectTests.cpp) · [User guide](docs/RECORDING_PROJECTS.md#monitor-an-armed-input)

### Project master output protection

The project test drives an overloaded stereo master and compares its output across uneven playback blocks with a region WAV export. It checks the sample-peak ceiling, linked-channel gain, gain-reduction metering, an immediate change to a lower ceiling, and the bypass ramp. The live input monitor stays independent, and exported stems retain their pre-master levels. Manifest tests cover saved limiter settings, older defaults, and a missing limiter field in a schema 4 project.

In the isolated Linux standalone, the Master strip's **Limit** button saved its state. Project settings saved a −7.5 dBFS ceiling, and the native 24-bit WAV export measured −7.500 dBFS sample peak. The Linux standalone, VST3, and LV2 built successfully and all 46 desktop tests passed. Native Windows and macOS checks remain open. [Project tests](tests/recorder/RecordingProjectTests.cpp) · [Recorder guide](docs/RECORDING_PROJECTS.md#master-output-limiter)

### Portable project export

The project test copies an arrangement with a saved cabinet IR and an automation asset change. It rejects external-asset copying without the requested permission, removes a canceled copy, and rejects an existing destination. It moves the exported folder, removes the source project and external IR, and reopens the arrangement audio, linked DI, saved rig, and automation. It also changes the packaged IR timestamp, verifies successful asset validation, and checks that changed contents and paths outside the take's asset directory are rejected.

In the isolated Linux standalone, **Project → Export portable project** produced a new manifest and both referenced WAVs from the example project. The standalone, VST3, and LV2 built successfully and all 46 desktop tests passed. Native Windows and macOS relocation checks remain open. [Project tests](tests/recorder/RecordingProjectTests.cpp) · [Recorder guide](docs/RECORDING_PROJECTS.md#export-a-portable-project)

### Recorder MIDI footswitches

The standalone processor test learns all ten Recorder targets with simulated MIDI, saves and reloads their assignments, and verifies compatibility with existing Live targets. It checks that release events do not trigger shortcuts, that leaving the Recorder clears pending actions, and that Pause and Stop reach the Recorder during an active overdub. The project playback test verifies that the monitor click follows the project tempo across a precise loop wrap and that disabling it silences the click.

The Linux standalone displayed all ten actions on an isolated X11 display and restored a Stop assignment from its MIDI settings. Selecting **Learn MIDI switch** highlighted **MIDI Learn**. Leaving and reopening the Recorder cleared the learn state. Linux standalone, VST3, and LV2 built successfully, and all 46 desktop tests passed. Physical footswitch and native Windows and macOS checks remain open. [Project tests](tests/recorder/RecordingProjectTests.cpp) · [Recorder guide](docs/RECORDING_PROJECTS.md#midi-footswitches)

A generated footswitch on the Linux ALSA sequencer exercised the native JUCE MIDI input and Recorder command routing. It learned Record, Pause, and Stop on MIDI channel 4 and delivered all three actions in order. A release and a press on channel 2 were ignored. [Standalone MIDI dispatcher](src/features/looper/LooperFootswitch.cpp)

### Recorder transport and dialogs

The 900 × 640 Linux UI check verified Go to start and Go to end in a disposable arrangement while stopped and playing. The buttons stopped playback and placed the playhead at zero or the end of the last clip. Review take jumped to the saved two- and nine-second trim boundaries of a twelve-second take. The Track settings form used the Studio panel, text field, and dropdown colors. [Recorder transport](src/ui/components/recorder/RecorderView.cpp) · [Studio theme](src/ui/theme/StudioTheme.cpp)

Linux offscreen renders of the revised Recorder at 900 × 640 and 3840 × 2160 verified that the shared transport and both timeline toolbars fit without overlapping. An additional arrangement check used the 320-logical-pixel space left by a fully widened camera preview. The fixture switched between Arrangement and Review take, toggled the docked mixer, and used Add to Arrangement to copy a generated take source into the project. Native menu interaction and native Windows and macOS layout checks remain open for this revision. [Recorder toolbar](src/ui/components/recorder/RecorderView.cpp) · [Arrangement toolbar](src/ui/components/recorder/RecordingProjectView.cpp)

Linux offscreen checks verified that Takes & Video opens with a compact setup when no take is selected and shows the take timeline as capture starts and after it saves. A generated backing WAV verified click and drag seeking, arrow-key seeking, Shift-drag A/B selection, and waveform collapse while Play with Record stayed visible. The backing track started on the Recorder transport, and the saved-take layout fit at 900 × 640 and 3840 × 2160. [Takes & Video](src/ui/components/recorder/RecorderView.cpp) · [Backing transport](src/ui/components/practice/PracticeView.cpp)

### Recorder track removal

The Linux Recorder UI check exercised **Remove track** from Track settings, canceled one removal, and confirmed another. Undo and Redo restored and removed the lane and its clip. The surviving Guitar stayed armed after backing-track removal, the copied source WAV stayed on disk, and an arrangement with its final lane removed still offered **Add track**. The project test verified that reopening preserves a surviving linked DI and its selected loop pass, records intentionally removed takes in the recovery exclusion list, and retains the underlying audio. [Track removal guide](docs/RECORDING_PROJECTS.md#remove-a-track) · [Project tests](tests/recorder/RecordingProjectTests.cpp)

### Recorder keyboard shortcuts

The rebuilt Linux standalone ran on an isolated X11 display with a disposable copy of the example project. Split created contiguous source regions, and Duplicate created a new clip immediately after the selected clip. Copy, Down, and Paste placed the copy on the second track at the playhead. Undo and Redo removed and restored the same clip in the manifest. Save displayed its confirmation, and zoom changed the ruler scale. Space reached the project transport immediately after reopening Recorder and reported the required device sample rate. A track name field kept its space and left the manifest byte-for-byte unchanged when the dialog was canceled after recording and duplication shortcuts were pressed. Linux standalone, VST3, and LV2 built successfully, and all 46 desktop tests passed. Audible transport and keyboard-initiated capture with a configured interface, as well as native Windows and macOS shortcut checks, remain open. [Recorder transport](src/ui/components/recorder/RecorderView.cpp) · [Arrangement edits](src/ui/components/recorder/RecordingProjectView.cpp) · [Shortcut reference](docs/RECORDING_PROJECTS.md#keyboard-shortcuts)

### Recorder waveform zoom

A disposable Linux UI session verified the compact Arrangement toolbar, playhead and pointer anchoring, and Fit using a generated 185-second backing clip. Deep zoom reached the timeline width limit and rendered only the visible waveform detail. A twelve-second take verified pointer anchoring, scrollbar panning, and 1× to 4× waveform height with the same visible time range. A live Review take captured generated input and confirmed that time and waveform height controls worked during recording. Native Windows and macOS gesture checks remain open. [Zoom guide](docs/RECORDING_PROJECTS.md#timeline-zoom) · [Arrangement timeline](src/ui/components/recorder/RecordingProjectView.cpp) · [Review take timeline](src/ui/components/recorder/RecorderView.cpp)

Native Shift-wheel input enlarged both the track lanes and the waveform peaks in the Linux Arrangement and Review take views. The UI fixture verified that one lane filled the available track area at maximum zoom in both 900 × 640 and 1160 × 880 windows. It also checked the smaller cap after resizing, recovery of a saved taller Arrangement lane when the window grew again, vertical scrolling, and resizing during live capture. The project round-trip test reopened the maximum supported saved lane height and verified the default height when opening an older manifest.

With a loud 355-second clip in a full-height Arrangement lane, native Linux Ctrl-wheel doubled the horizontal scale, **+** zoomed farther in, and **Fit** restored the starting scale. At **Wave 4×** the peaks filled the lane and hid the envelope detail. **Wave 1×** restored that detail while preserving the clip's horizontal scale.

The combined-zoom UI fixture exercised the native Ctrl+Shift+wheel chord in Linux Arrangement and checked the gesture in a saved take and live capture. It verified horizontal-only steps above full lane height, reverse-order restoration of both scales, the horizontal zoom limit, and an independent time adjustment starting a new sequence. Peak magnification stayed fixed throughout the combined gesture.

The Linux UI fixture also used a native middle-button drag to pan Arrangement by 160 logical pixels across multiple pointer updates. The playhead, vertical scroll, and project manifest stayed fixed, and a subsequent left drag moved the clip. Review take checks covered panning at a fixed time scale, both timeline boundaries, and panning during live capture. [Timeline navigation](docs/RECORDING_PROJECTS.md#timeline-zoom)

A Linux X11 playback fixture verified horizontal playhead follow in a 185-second Arrangement and a twelve-second saved take with a trim. Fit kept the full timeline in view. At higher zoom, the waveform scrolled while preserving the visible time span and vertical position. The Arrangement test held a middle-button pan while playback advanced, then verified that follow resumed on release and the project manifest stayed intact. Pause held the view and Stop revealed the corresponding playback start in both views. [Playback follow](docs/RECORDING_PROJECTS.md#timeline-zoom)

A follow-up Linux X11 fixture verified that the Arrangement track controls stayed at the same screen X position during playback, responded to pointer hit testing, and moved vertically in step with their waveform lanes. It checked horizontal follow at the original zoom during an overdub and a live Review take. The fixture simulated an overdub playback interruption and delayed the WAV synchronization. The transport showed **Saving take…**, disabled the unavailable commands, and saved the captured take. [Track timeline and transport](src/ui/components/recorder/RecordingProjectView.cpp)

### Arrangement track headers

An isolated GNOME X11 session checked Guitar, stereo input, and audio tracks in compact and expanded lanes at 920 and 1450 client pixels wide. The vertical ellipsis opened Track settings from its right-edge position, and the standard lanes measured 72 rendered pixels at 100% scale while the project still stored its original 62-pixel height. Input controls appeared on the input tracks, and the gain and directional pan values fit in the compact lane. Mute, Solo, and the gain and pan adjustments were verified in the saved project. [Track header layout](src/ui/components/recorder/RecordingProjectView.cpp)

### Punch recording with pre-roll

The project test verifies saved settings, older manifests with pre-roll off, fractional-tempo positioning, and a lead-in limited by project start. The standalone audio callback test compares backing playback across both boundaries, checks the exact source samples in two recorded stems, and places the new clips at the punch point. Stopping during the lead-in and losing playback before capture both remove the empty take and preserve the last saved take. [Project tests](tests/recorder/RecordingProjectTests.cpp) · [Punch guide](docs/RECORDING_PROJECTS.md#punch-recording)

### Automatic Recorder sessions and backing tracks

The project test invokes Record with no project loaded and a simulated input. It checks that the new manifest uses the device rate, the guitar lane is armed, and a second Record command while buffering leaves a single project folder. The overdub test runs the Practice player in parallel with a project backing clip and compares the monitor output sample by sample. The Practice player stays at its original position. The export test checks a separate, aligned backing stem.

The project test also creates a new project after releasing the audio device. It checks that the first session remains in the library and the new arrangement has a different project ID and an empty Guitar track. On isolated Linux X11, **New project** on the empty timeline and in the Project menu both opened sessions without a location dialog. **New project in folder** opened the native picker.

In the isolated Linux standalone, pressing **Record** and **Stop** on the empty Arrangement created one session with separate Guitar and Guitar DI clips, both starting at sample zero. In a second fixture, **Add to Arrangement** created a session, resampled the stereo backing from 48 to 44.1 kHz, and showed it on an independent lane. A subsequent Record and Stop produced processed and DI stems with clips aligned to the backing. Both GUI tests used a silent ALSA device.

Linux standalone, VST3, and LV2 built successfully. All 46 desktop tests passed across the full run and a separate retry of the video test after its preview cadence check failed. Native Windows and macOS checks and a physical interface loopback remain open. [Project tests](tests/recorder/RecordingProjectTests.cpp) · [Recorder guide](docs/RECORDING_PROJECTS.md#record-and-arrange-a-song)

### Arrangement and Review take backing layouts

On an isolated 1440 × 880 Linux display, **Add to Arrangement** in the Recorder toolbar imported the restored Practice source once as a project clip. The arrangement used the full available timeline height and displayed only the backing lane. **Review take** displayed the original Practice waveform and its transport. Switching back hid the Practice player again and retained the same project clip. With no Practice source loaded, **Add backing track** opened the native file picker and created a session with one backing clip from the selected WAV. The Linux standalone, VST3, and LV2 built successfully, and all 46 desktop tests passed. Native Windows and macOS layout checks remain open. [Recorder layout](src/ui/components/recorder/RecorderView.cpp) · [Recorder guide](docs/RECORDING_PROJECTS.md#record-and-arrange-a-song)

## Recorder playback and mixdown verification

The project tests stall the reader after playback has started. They verify that audition resumes at the held sample and that an overdub finalizes its synchronized prefix. A separate fixture imports and plays a 185-second backing to its final frame. The timing and editing fixtures verify project meter round trips, 6/8 click pulses and bars, track heights, punch lead-in, and complementary sample-accurate crossfades. Mixdown verifies an exact sample range, resampled mono output, the −1 dBFS peak for a normalized dithered render, tail length, conditional MP3 encoding, and aligned track and group stems. The grouped stem is compared with the live output. A separate test compares the master filter response in live playback and mixdown and verifies the exported tail. [Project fixtures](tests/recorder/RecordingProjectTests.cpp)

The project callback feeds independent stereo inputs and checks their saved channel mapping, take number, and placement after reopening. The take library test renames a take without changing its identity and checks that duplication copies the original dry and processed WAVs byte for byte. Physical interface synchronization and native macOS and Windows verification are still open. [Recorder fixtures](tests/recorder/RecorderTests.cpp)

The rebuilt Linux standalone opened Recorder on an isolated X11 display with a temporary recording library. **New project** created a session immediately, the **Master effects** dialog opened from the **Project** menu, and **Add track → Stereo | Inputs 1 and 2** added a stereo input lane. The saved manifest contained the original Guitar lane and the stereo input lane. [Project guide](docs/RECORDING_PROJECTS.md#record-and-arrange-a-song)

Build with `cmake --build --preset desktop` and run the project tests with `ctest --preset desktop --output-on-failure -R '^recording-project$'`. To retain WAV and MP3 fixture output and print the mixer benchmark, run `build/desktop/cyfrin-recording-project-tests /tmp/cyfrin-recording-example` with an unused output directory. The local verification artifacts for this run are in `build/recording-studio-verification`. They include the Recorder screenshot, a rendered stereo WAV, an aligned backing stem, a mono MP3, and the benchmark output.

### Processed guitar capture and playback

A Linux standalone callback test records a generated guitar-like input through a factory rig. With unity monitor gain and an empty arrangement, both channels of `Processed.wav` match the latency-aligned live rig within 0.000001 in linear sample amplitude through the last input frame. Neutral arrangement playback matches the WAV within the same tolerance without a second source advance, even with a separate live input present. Enabling the project master low cut changes the auditioned signal. The test isolates the application signal path with generated input. [Project test](tests/recorder/RecordingProjectTests.cpp) · [Tone comparison workflow](docs/RECORDING_PROJECTS.md#monitor-an-armed-input)

## Multichannel Recorder inputs

The standalone processor test uses a six-input, stereo-output layout. It records Guitar from input 2, a mono lane from input 3, a stereo pair from inputs 4 and 5, and a mono lane from input 6. Distinct impulses confirm raw channel order, dry and processed rig alignment, and isolation from the backing mix. The same fixture verifies raw monitoring beyond the stereo output, rejects conflicting and unavailable assignments, confirms that the hosted plug-in keeps its original layout limits, and recovers a numbered stereo checkpoint without altering the source. [Project test](tests/recorder/RecordingProjectTests.cpp)

On an isolated Linux display with a six-input virtual ALSA device, the rebuilt standalone offered Input 6 in **Add track → Mono input**. A silent take saved Input 6 and the Guitar DI as mono WAVs, as well as the processed guitar stereo WAV. Each file contained 521,728 frames at 44.1 kHz. The manifest restored the Input 6 assignment and placed its clip on its own lane. Screenshots are under `build/recording-studio-verification`.

Run `cmake --build --preset desktop` and `ctest --preset desktop --output-on-failure -R '^(recording-project|recorder|audio-device-recovery)$'`. Native Windows and macOS and physical interfaces with more than two inputs still need verification.

## Recording project rig recall and reamping

The project test saves a rig snapshot, changes the live Studio gain and tempo, and checks that offline decoding returns the archived values without changing Studio. It renders a numbered mono stem into a non-silent stereo WAV, verifies the tail length, compares the result of replaying a recorded bypass event against the original DI samples, and checks that recorded guitar automation is rejected for a different input. It cancels an in-progress render to verify that partial output is removed. Run `ctest --preset desktop --output-on-failure -R '^(recording-project|recorder)$'`. [Project test](tests/recorder/RecordingProjectTests.cpp) · [Recorder workflow](docs/RECORDING_PROJECTS.md#reamp-a-project-take)

On the Linux standalone, a copied virtual-device project opened its saved rig in Studio. **Clip → Reamp DI → Saved track rig** created a separate **Reamped guitar** lane with a WAV and rig snapshot while the original DI clip stayed in place. The screenshots and a non-silent automated render are available in `build/recording-studio-verification`.

### Recorder save on quit

On Linux X11, the rebuilt standalone recorded into a disposable Arrangement using a silent ALSA fixture. The test returned to Studio, requested title-bar close twice, and delayed the first WAV synchronization by 2.5 seconds. The window showed that the recording was finishing. After exit, the project manifest already contained the linked mono DI and stereo Processed clips. The final run waited 2.74 seconds and saved 1,482,240 frames in each WAV at the project rate of 44.1 kHz. The clip offsets matched their WAV lengths and the project needed no recovery journal. Native Windows and macOS quit checks remain open. [Standalone close handler](apps/standalone/Standalone.cpp) · [Project placement](src/ui/components/recorder/RecordingProjectView.cpp)

### Recorder lane mixing and capture modes

The Linux X11 fixture opened the Guitar lane’s dark settings dialog, selected **Processed only**, and verified the saved mode. It adjusted a separate backing lane’s gain to −4 dB and balance to 25% right using the compact header, checked the saved settings, and verified that the stereo peaks appeared during playback.

The dual-rig capture regression arms Guitar, Bass, and a raw input. It records both combinations of processed-only and linked-DI modes at 32-bit float, checks that only the requested DI exists, saves and reopens the track settings, and recovers each take without treating the omitted DI as missing. [Recorder guide](docs/RECORDING_PROJECTS.md#record-and-arrange-a-song) · [Test fixture](tests/recorder/RecordingProjectTests.cpp)

### Reamp alignment through rig changes

The Recorder regression renders a bypassed DI with three impulses, removing and restoring a latency-bearing flanger between them. Both stereo channels place all three impulses at their exact DI frames, with no extra impulses and the expected WAV length including the tail. The same suite also checks recorded routing and asset changes with the rig active. [Renderer](src/features/recorder/TakeReamp.cpp) · [Recorder tests](tests/recorder/RecorderTests.cpp)

## Thirty-minute multitrack capture

Run `build/desktop/cyfrin-recording-project-tests --long-capture` from the repository root. The opt-in fixture writes about 3.46 GB to the system temporary directory and removes the files after a successful run. It supplies deterministic 96 kHz audio through the Recorder in accelerated batches and lets the writer drain between batches. The test allows 30 seconds for finalization by default. Run `build/desktop/cyfrin-recording-project-tests --long-capture 300` to observe a slower disk with a five-minute finalization deadline. The test reports the measured WAV publication time.

The Linux run finalized at exactly 172,800,000 frames. It decoded and checked every sample of the mono dry DI, stereo processed output, and raw stereo input in 32-bit float WAV. The final callback was trimmed to the recording limit, the live waveform stayed within its bin capacity, and reopening the saved project restored all three aligned clips. [Capture fixture](tests/recorder/RecordingProjectTests.cpp)

The per-track capture regression repeated the 96 kHz check on Linux tmpfs and verified all 172,800,000 frames per stem. Two later runs on the local ext4 volume completed the same sample-by-sample verification and project recall. Durable WAV publication took 61.2 and 36.0 seconds after the last accelerated block, which explains the earlier 30-second timeout. The native ALSA run below covers recording at real-time disk write rates.

A native Linux run at 48 kHz with a 256-sample ALSA buffer stopped after 31,463,168 frames when the disk queue filled. It saved both float DI stems and both processed stems. The device reported zero overruns or underruns. A separate test reproduced the same stop by delaying one storage synchronization by 2.5 seconds. After the change, the delayed synchronization occurred at finalization and the eight-second run saved all 384,000 frames per stem. The Recorder refreshes readable WAV headers during capture and synchronizes the completed audio files before publishing them. The Recorder regression opens both checkpoint WAVs while recording and checks their sample data. [Recorder writer](src/features/recorder/Recorder.cpp) · [Checkpoint regression](tests/recorder/RecorderTests.cpp)

The native rerun completed the full 30 minutes at 48 kHz and 256 samples on the motherboard USB audio device. It processed 337,571 ALSA callbacks with zero reported overruns or underruns. Both live rigs and the backing arrangement used generated audio with silent device outputs. Recorder finalized 86,400,000 frames in each of the two mono DI and two stereo processed WAVs. Both DI files were checked sample by sample for continuity and alignment. Every processed sample was finite, and reloading the project preserved the five tracks and rig-compensation offsets. Physical analog loopback and equivalent acceptance runs on Windows and macOS remain open.

## Dual rig recording and live reamp audition

The Linux project callback fixture monitors two independent rigs at once, then records both on the same project clock alongside a third raw input. It verifies separate waveforms for all three lanes, independent per-rig capture alignment, processed-only capture in 32-bit float WAV, and a raw sample above integer full scale surviving in the float stem. It confirms that portable export carries the second rig snapshot and that checkpoint recovery keeps both linked DI lanes muted and preserves the original checkpoint. The fixture also renames, duplicates, and removes a linked take and checks that reopening the project preserves the underlying WAVs and honors the removal.

A separate fixture feeds a recorded DI in place of the hardware input at the Studio rig and checks that stopping returns control to the live input. It verifies that the comparison clips have the same phrase length and match within 0.05 LU. Run `ctest --preset desktop --output-on-failure -R '^recording-project$'`. Linux standalone, VST3, and LV2 built successfully, and all 46 desktop tests passed with the video test run separately. The opt-in 30-minute generated-video run measured −0.125 ms at both ends and 0 ms drift. Physical camera sync and native Windows and macOS acceptance tests remain open. [Project tests](tests/recorder/RecordingProjectTests.cpp) · [Recorder guide](docs/RECORDING_PROJECTS.md)

On December 16, a Linux ALSA test opened the motherboard USB audio device at 48 kHz and 256 samples with two inputs and two outputs. The real callback supplied generated samples to the Recorder and cleared device output. Closing the device mid-session preserved 96,000 frames in each independent 32-bit float Processed WAV. After reopening, a second take saved 48,000 frames in each stem. ALSA reported zero driver overruns or underruns across both runs. Physical USB removal, analog overdub alignment, and extended sessions on other hardware remain open. [Project capture](src/features/recorder/ProjectRecording.cpp)

A second check used 44.1 kHz with 512-sample callbacks and 96 kHz with 256-sample callbacks on the same ALSA device. The original queue filled after 1.68 seconds during one 96 kHz capture. Recorder now reserves at least two seconds in the file writer queue before starting each take. With the larger queue, the device-close check saved 88,576 frames per stem at 44.1 kHz and 192,256 at 96 kHz. After reopening, both one-second takes reached their project boundary. Both configurations reported zero driver overruns or underruns. Like the 48 kHz check, this used generated audio and silent hardware outputs. The Recorder regression also verifies that a 1.5-second backlog at 96 kHz survives a deliberately oversized block. [Recorder FIFO](src/features/recorder/Recorder.cpp) · [Overrun regression](tests/recorder/RecorderTests.cpp)

## Studio hardware review

Use a desktop build with tests enabled. The validator is a standalone Python script. The contact sheets require Pillow. Run from the repository root on Linux.

```sh
python3 tools/blender/validate_assets.py
cmake --build build/verified --target cyfrin-hardware-review CyfrinTone_Standalone
/usr/bin/time -v build/verified/cyfrin-hardware-review build/hardware-review/studio
python3 tools/hardware/review.py build/hardware-review/studio
```

The [review executable](tests/ui/HardwareReview.cpp) instantiates the processor and real Studio components on the JUCE message thread without opening an audio device. Append a manifest ID such as `ten_band_eq` to capture one model into a separate directory. Run the [sheet generator](tools/hardware/review.py) on a complete capture directory. It checks portrait proportions, edge transparency and solid interiors for both sizes of each enclosure. An optional sibling directory named `before` with baseline stage images enables an eight-model comparison.

The complete set contains 787 PNGs across 91 pedals, 16 amp and preamp models and nine cabinets. Each has a 1× stage at 900 × 484 and a 2× compact view at 608 × 314 logical pixels, or 900 × 238 and 720 × 170 for cabinets. Gear (204 × 148) and chain (144 × 100) are captured at both scales. Pedals also have a bypass view. Inspect the sheets for clipped labels, cable placement, scale, matching finishes and control alignment, then use full-size snapshots to review details.

For each pedal and amp slider the harness changes its host parameter, checks that one visible slider moves, restores the parameter and checks the visible values. Each pedal footswitch must change the expected parameter, including hold for Freeze. These checks do not exercise every toggle, physical pointer gesture, MIDI controller or DAW. See [rendering measurements](PERFORMANCE.md#studio-hardware-rendering).

### Hardware source cleanup

The production sheets retain 20 pedal finishes. The cleanup removed 38 unused enclosure candidates and seven superseded parts, kept the washer crop, and retained the cable pairs from 16 legacy panels. The hardware PNG inventory fell from 201 files (153,533,639 bytes) to 193 (113,589,244 bytes). These savings apply to the source tree. The app already excluded the original sheets.

The [packer](tools/hardware/pack.py) rebuilt all 129 layers into an empty temporary directory from the 23 current inputs. Their SHA-256 hashes matched the pre-cleanup files. A separate [registration](tools/hardware/register.py) run on a copy of the manifest produced identical bytes. The read-only inventory check also covered 41 direct CMake resources. The [asset validator](tools/blender/validate_assets.py) passed and the existing Linux `CyfrinHardware` target was up to date. The 787 final review captures passed PNG integrity checks after cleanup.

### Portrait collection results

On Linux, the full run captured all 116 devices, checked the pedal and amp slider attachments and all 91 pedal switch bindings, and passed the 76 silhouette checks. The [pedal contact sheet](docs/hardware/pedals-stage.jpg) includes the existing frequency response views. The [comparison](docs/hardware/before-after.jpg) shows the original on the left and the portrait collection on the right. The [standalone screenshot](docs/hardware/studio.jpg) shows Ember in the stage, browser and chain.

The standalone app ran on Xvfb with a disposable configuration, input muted and ALSA routed to a null device. At 100% UI scale, the 1440 × 880 check covered the Ember gain drag, bypass LED, re-enable and Gear grid, followed by a resize to 1150 × 736. At 200%, the 2880 × 1760 check covered selecting Ember and comparing the stage and both thumbnails. Small secondary legends on dense noise gates remain difficult to read at compact sizes. Use Parameters to inspect exact values. Native Windows, macOS and DAW-specific scaling remain open.

The Linux Release build produced standalone, VST3 and LV2 binaries. All 51 CTest cases passed with `ctest --test-dir build/verified -j1 --output-on-failure` in 155.20 seconds. A prior concurrent run timed out in project-crash and failed the looper test. Both passed separately and in the final serial run. No physical playback or listening test was performed.

### Overhead controls and unframed lettering

The [initial comparison](docs/hardware/overhead-comparison.jpg) shows the previous view above and the approved direction below. The [full pedal collection](docs/hardware/pedals-stage.jpg) uses the same overhead projection, walnut and unframed lettering. The [standalone view](docs/hardware/overhead-studio.jpg) shows Seaglass in the browser, stage and chain. A muted Linux Xvfb run also covered Ember, Aureole, Relay, Ridgeline, Switchyard and Silverline, including 200% scaling on Ember.

The [review harness](tests/ui/HardwareReview.cpp) renders each pedal dial at five evenly spaced positions on a 128-pixel surface. It checks the direction of the moving indicator against the printed arc with a two-pixel tolerance at the measured radius. For chicken-head controls it measures the bright tip separately from the shadow and counterweight. All 2,100 positions on 420 pedal dials passed. During the pedal rollout, images changed for the 88 remaining pedals. The 21 captures for the three approved models and all 150 amp and cabinet captures matched the previous set byte for byte. The [packer](tools/hardware/pack.py) supports a read-only inventory check via `python3 tools/hardware/pack.py --check`.

This run used the hardware changes with the audio and routing sources from `f1839c1` in an isolated Release build. The isolated standalone, VST3 and LV2 builds succeeded. All 51 tests passed across runs. The recorder, recording-project and project-crash tests failed while the shared build was compiling, then passed in a separate serial rerun. A subsequent shared Linux Release build of `CyfrinTone_Standalone` linked successfully. The executable under `build/verified` opened a visible 1248 × 824 window and received focus. This was a startup check only.

### Amp and cabinet knob alignment

The [control examples](docs/hardware/control-styles.jpg) show Crownline, Foundry, Phosphor and Adaptive Silence. The [Vesper and Redvale preview](docs/hardware/front-controls.jpg) and [full collection](docs/hardware/rigs-stage.jpg) distinguish mounted amp controls from flat cabinet settings. The [hardware review](tests/ui/HardwareReview.cpp) checks five indicator positions per knob using the same two-pixel tolerance as the pedal review. All 3,055 positions passed across 420 pedal knobs, 128 amp and preamp knobs and 63 cabinet knobs. The seven controls per cabinet include blend and delay for the optional second microphone. The harness renders these two controls directly even when hidden.

The [manifest validator](tools/blender/validate_assets.py) checks for one diameter and finish per pedal and a maximum diameter of 28% of the enclosure width. The native test compares the JUCE drawing areas on each pedal after resizing. The final run was interrupted after 79 complete devices. Repeating the remaining 37 by exact asset ID completed the checks for all 116 devices. All 787 PNG files passed integrity checks and the sheet generator verified 76 silhouettes. The previous layout had 14 pedals with mixed sizes. The current layout uses one diameter per pedal on all 86 models with rotary controls. Five models have no rotary controls. A manifest comparison confirmed unchanged control centres, parameters and switch assignments.

For cabinet sliders, the harness checks the flat centre colour and measures the pointer independently of the amber arc. The optional mic controls are checked without opening a physical device. The [theme](src/ui/theme/StudioTheme.cpp) uses the parameter mapping to locate zero for pan, level and mic delay.

The Linux Release build in `build/verified` produced standalone, VST3 and LV2 binaries. The muted standalone ran in Xvfb at 100% and 200% UI scale with a null ALSA device. The five focused CTest cases passed with `ctest --test-dir build/verified -R '^(amp-playing-response|gear-browser|cabinet-room|cabinet-mic-position|noise-control-recall)$' --output-on-failure`. This pass did not cover DAW scaling, physical audio devices or listening.

### Cabinet floor preview

The Linux Release build produced standalone, VST3 and LV2 binaries. The [Foundry preview](docs/hardware/cabinet-floor.jpg) comes from the muted standalone at 200% UI scale. The standalone also ran at 100% with null audio. The gear browser, cabinet room, cabinet microphone position and noise control recall tests passed.

The [hardware review](tests/ui/HardwareReview.cpp) captured all nine cabinets at 900 × 238 (1×) and 720 × 170 (2×). For each foot, the pixel immediately below the projected base was darker than the foreground six percent of the preview height farther down. Pixel comparisons with the preceding run showed that all 18 panel changes stayed inside the preview. The 36 cabinet thumbnails and 13 Vesper and Phosphor captures were unchanged. The [asset audit](tools/hardware/pack.py) now covers 42 direct resources including the cabinet floor.

### Amplifier rack review

[Rookwell 45](docs/hardware/rookwell-rack.jpg), [Harbor 40](docs/hardware/amp-rack.jpg) and the [full collection](docs/hardware/rigs-stage.jpg) show the fitted rack in the Studio editor. On December 18, 2026, a geometry check compared the [mount table](src/ui/hardware/HardwareStage.cpp) with all 16 panel alpha masks. Using the longest opaque span at 45% of each image’s height, the calculated side gaps ranged from 2.45% to 2.56% of the opening. The minimum clearance above the handle or enclosure was 25.6 pixels in the original rack coordinates. All 32 foot anchors were within 1.3 source pixels of the contact edge.

The [native review](tests/ui/HardwareReview.cpp) captured all 16 amplifier and preamp models, nine cabinets, Phosphor and Adaptive Silence. It exercised the mounted slider bindings and five pointer positions on each of the 128 amp knobs. All 32 amp stage and compact captures changed below their toolbars. The other 132 images matched the previous rack layout pixel for pixel, including amp thumbnails, all cabinet captures and the two pedals.

The Linux Release build linked standalone, VST3 and LV2. Amp playing response, Gear browser, cabinet room, cabinet mic position and noise control recall passed. The standalone displayed Vesper in the rack at 100% and 200% UI scale on a private display with muted input and null audio. External DAW and other operating system display checks remain open.

## Multi-path routing

On December 18, 2026 the Linux Release build in `build/routing` compiled standalone, VST3 and LV2 with GCC 13.3, JUCE 8.0.12 and NAM Core 0.5.4. The final serial run passed all 54 tests in 154.07 seconds, including the separate amp and cabinet stages and post-amp insert. Earlier concurrent runs missed the recorder microphone save timeout and the video preview update threshold. The original assertions remain in place. Run in a disposable home and use a fresh directory for screenshots.

```sh
review=$(mktemp -d)
mkdir -p "$review/home"
export HOME="$review/home"
cmake --build build/routing --parallel 8
ctest --test-dir build/routing --output-on-failure -j1
build/routing/cyfrin-routing-review "$review/shots"
```

- [Core fixtures](tests/dsp/core/PathGraphTests.cpp) check nested and successive merges, width and processor limits, malformed graphs, undo/redo, template round trips, coherent gain, mono and stereo, pan, mute, solo, inversion and bypass. A 42,667 Hz fixture aligns 0, 64 and 128 samples at frame 128. A wet impulse returns after 960 + 7 intentional samples. Two independent loop effects return at 20 and 30 ms. A fourth-amp insert returns at sample 1,094 (960 musical plus 134 algorithmic). The codec migrates implicit pairs and rejects missing, reversed and foreign amp stages at rack validation. A nested recall fixture compares cleared and retained echoes with balance and merge compensation. The 500 Hz LR4 pair reconstructs amplitude at 50, 500 and 5,000 Hz and nulls against an in-phase input at the crossover.
- The 64-bit Linux linked allocator probe observed zero calls in the exercised 60 blocks of four-amp playback, crossover switching and pan adjustment. Its scope excludes unwrapped libraries and other processors. The Debug core routing tests passed AddressSanitizer, UndefinedBehaviorSanitizer and LeakSanitizer with NAM disabled. The [time-effect registry](src/core/audio/TimeEffects.cpp) tracks registration explicitly so GCC can check the table at compile time even when callbacks are instrumented. Leak detection ran outside the tracing sandbox.
- [Native JUCE checks](tests/ui/RoutingReview.cpp) exercise version 121 state recall and malformed input, automation file round trips, simulated browser and cross-path drops including before the third amp and before its cabinet, undo/redo, and a four-channel standalone bus with cue priority. A simulated MIDI CC learns Routing A and mutes its mapped return while preserving the other path. The WAV check reads all 768 left-channel samples of DI, processed, two paths and a merge and verifies impulses at 3 and 707. Offline reamping preserves both positions. In a disposable project, three extra muted tracks share the processed take ID and the adjusted start at frame 190. The test exports and reopens a portable project and recovers a simulated interrupted WAV rename.
- The four-NAM fixture checks latency with only the fourth capture loaded, then recalls four captures, an imported IR and a dual-mic factory cabinet. At 96 kHz, both live channels match the independent offline render over 4,096 frames to within 0.00001 per sample.
- Inspected the actual 1440 × 900 Studio component renders for [four amps](docs/routing/four-amps.png) and [Wet-Dry-Wet](docs/routing/wet-dry-wet.png). These use the native processor editor without opening a device. [Benchmarks](PERFORMANCE.md#multi-path-routing) report separate DSP and recording runs.

An earlier opt-in ALSA playback run used the [silent output fixture](tests/ui/RoutingReview.cpp) on USB 0db0:422d at 48 kHz, 256 frames and four output channels. It opened no inputs and zeroed all physical output buffers. Over 961 callbacks the longest internal render took 1,291.72 µs and the device reported zero xruns. Internal channel peaks were 0.050699, 0.103761, 0 and 0.0535048 with the auxiliary send panned right. This measured scheduling and digital routing before the final change to separate amp and cabinet nodes.

Advanced DAW automation and recall are deferred. Analog routing, hardware MIDI, live input, extended recording, listening and native Windows and macOS validation remain open.
