# Testing

Run `ctest --preset core` for the portable suite and `ctest --preset desktop` for the NAM-enabled build. The suite checks FFT partition boundaries, latency-aligned bypass, mono/stereo behavior, meters, delay timing, cabinet replacement, WAV limits, bounded parameters and a generated LSTM capture. The factory rigs render at 44.1, 48, 88.2 and 96 kHz under changing buffer sizes. The AudioProcessor wrapper is exercised by pluginval.

```sh
pluginval --strictness-level 5 --validate-in-process --validate \
  "build/desktop/CyfrinTone_artefacts/Release/VST3/Cyfrin Tone.vst3"
python3 tools/blender/validate_assets.py
```

Debug NAM builds enable Eigen's per-call allocation check during inference. The AddressSanitizer/UndefinedBehaviorSanitizer preset tests the portable build. On restricted environments where LeakSanitizer cannot inspect the process, run `ASAN_OPTIONS=detect_leaks=0 ctest --preset sanitized` and report that limitation.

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

## Standalone audio continuity

Use a named JACK dummy server at 48 kHz and an isolated standalone configuration with input monitoring enabled. Select Vesper Lead. Route a continuous 110 Hz test tone with harmonics to the guitar input and capture both app outputs with a separate JACK client. Run a 60-second idle baseline at 128 frames, then run three minutes at 128 frames and two minutes at 256 frames with repeated Vesper and Ember Gain sweeps. Allow about ten seconds of idle playback before and after the sweeps.

```sh
jackd -r -n cyfrin_sustain -d dummy -r 48000 -p 128
```

Set `JACK_DEFAULT_SERVER=cyfrin_sustain` for the app and test clients. Repeat with `-p 256` for the second buffer size. Count JACK xrun notifications and frame-position gaps, and look for streaks with both stereo channels below −140 dBFS. Check both channels for nonfinite and full-scale samples, and compare output RMS across the control sweeps to verify that they reach the audio engine. The local run saves per-second capture statistics, UI event times, and server logs under `out/reports/standalone-sustain/`. See [performance](PERFORMANCE.md) for the measured results.
