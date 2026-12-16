# Artist preset tuning report

The pass covers all fourteen existing Factory IDs against the baseline preset data at commit `cfa9d92`. It uses the original studio recording research, identical dry inputs for before and after, and the native C++ engine. Each preset has a microphone choice that follows Factory recall. Stored User rigs and recording projects continue to use their saved settings.

## Measurements

The nominal reference is the 7.6-second FreePats DI phrase. The original and optimized audition files use separate post-render gain adjustments to reach −23 LUFS over the source passage. The raw measurements below preserve the engine output. The hot check applies +8 dB upstream of the rig. The direct-note test uses a 329.63 Hz exponentially decaying probe with ambience and modulation bypassed. Its late-window RMS covers 2.35–2.60 seconds. The two-tone test measures selected sum and difference products from 173 and 257 Hz at 0.32 combined peak. Intermodulation describes distortion texture and is not a similarity score.

| Factory preset | Loudness before → after (LUFS) | Hot peak after (dBFS) | Soft-to-hot RMS before → after (dB) | Direct late note before → after (dBFS) | Intermodulation before → after (dBr) | Callback p95 before → after (μs) | Latency after (samples) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Always with Me, Always with You | -21.2 → -20.9 | -12.5 | 3.7 → 3.8 | -45.1 → -46.9 | -10.8 → -13.1 | 143.6 → 182.0 | 280 |
| Cryin' | -20.4 → -20.7 | -12.6 | 3.7 → 5.2 | -51.5 → -52.6 | -15.7 → -19.3 | 198.2 → 182.9 | 280 |
| Love Thing | -21.7 → -20.8 | -8.6 | 10.3 → 9.5 | -59.4 → -53.3 | -13.4 → -14.8 | 185.7 → 182.2 | 280 |
| For the Love of God | -20.9 → -21.0 | -12.1 | 3.6 → 3.6 | -43.5 → -46.6 | -12.5 → -13.0 | 281.0 → 270.1 | 280 |
| Tender Surrender | -18.0 → -20.9 | -7.9 | 6.9 → 7.6 | -50.7 → -50.9 | -14.4 → -17.7 | 196.1 → 187.2 | 280 |
| Sweet Child O' Mine | -20.6 → -20.8 | -13.2 | 4.8 → 4.6 | -51.9 → -51.9 | -13.3 → -13.7 | 197.9 → 190.1 | 280 |
| November Rain | -20.4 → -20.8 | -13.4 | 5.2 → 3.6 | -53.3 → -49.5 | -13.8 → -10.6 | 262.3 → 181.5 | 280 |
| Surfing with the Alien | -20.5 → -21.0 | -11.6 | 5.3 → 7.6 | -50.6 → -56.9 | -12.6 → -10.9 | 231.5 → 173.4 | 280 |
| Satch Boogie (Solo) | -20.3 → -20.9 | -14.0 | 6.7 → 6.3 | -57.5 → -55.4 | -10.4 → -10.0 | 198.8 → 155.6 | 280 |
| The Audience Is Listening (Solo) | -20.6 → -20.8 | -11.8 | 9.2 → 8.5 | -56.5 → -56.5 | -21.0 → -18.5 | 215.2 → 144.1 | 280 |
| Welcome to the Jungle (Solo) | -19.7 → -20.6 | -14.7 | 4.9 → 5.7 | -52.5 → -56.7 | -13.3 → -15.0 | 239.9 → 214.7 | 280 |
| Satch Boogie | -18.2 → -21.7 | -14.8 | 4.8 → 7.0 | -49.5 → -55.6 | -10.9 → -12.1 | 255.1 → 208.0 | 280 |
| The Audience Is Listening | -18.3 → -21.5 | -11.0 | 10.4 → 10.1 | -59.3 → -58.4 | -21.9 → -16.4 | 209.9 → 175.7 | 280 |
| Welcome to the Jungle | -18.5 → -21.8 | -13.9 | 4.6 → 5.9 | -53.3 → -55.5 | -13.5 → -15.0 | 222.3 → 223.4 | 280 |

The nominal Factory spread narrowed from 3.7 to 1.2 LUFS across the fourteen rigs. The bridge DI at +8 dB reached a maximum sample peak of -7.9 dBFS. The nominal stereo renders had correlations from 0.887 to 1.000. Their worst mono-fold RMS change was -0.26 dB. All 392 optimized matrix renders at 44.1, 48, 88.2 and 96 kHz and 32, 64, 128, 256, 512, 1024 and 2048 samples had finite rendered samples and stayed below full scale. A separate impulse check located the Jungle intro repeat exactly 15,264 samples after the direct peak at 48 kHz.

Benchmarks used one pinned AMD Ryzen 9 9900X core per rig at 48 kHz and 128 frames, after 32 warm-up blocks. Each timed run processed 12,000 stereo blocks, excluding setup and file I/O. The highest optimized p95 was 270 μs against the 2,667 μs block interval. The measured engine delay is 280 samples (5.83 ms at 48 kHz), excluding device buffering. These are local offline measurements.

The regression suite exercises the Factory IDs, stage enablement, cabinet/microphone recall, preset state round trips, Sweet Child’s wah scenes and drive bounds, and Jungle’s 318 ms repeat. The Linux Standalone, VST3 and LV2 targets built in Release mode. All 48 CTest suites passed on the final full-suite run. The video preview test missed its timing threshold on an earlier run and passed on retry. All 43 unrelated factory presets produced byte-identical 48 kHz renders before and after the changes. The focused Tone Match and artist regression tests also passed after the cabinet candidate microphone check was added. [Verification](../TESTING.md#artist-preset-recording-research-and-retune)

## Signal chains and control changes

Values use the native units in the parameter table. The arrows below show actual before and after values from the engine’s complete parameter banks, including changes back to defaults when a stage was removed. The signal chain rows identify intentional bypass. The complete exact banks are in `measurements/before.tsv` and `measurements/after.tsv` alongside the listening files.

### Always with Me, Always with You

The previous gate, wider chorus, and unfiltered echo left less room for quiet direct notes and made the space more prominent. Removing the gate, pairing a ribbon with the Anvil, and filtering the echo return keeps the melody forward. Intermodulation fell by 2.3 dB on the same two-tone input.

- Before — Soft Noise Gate → Blues Overdrive → Vesper 50 → Anvil 2×12 / Factory mic → Stereo Chorus → Stereo Delay.
- After — Blues Overdrive → Vesper 50 → Anvil 2×12 / Weft R1 ribbon → Stereo Chorus → Digital Delay → Plate Reverb.
- Controls — `output` -9.4 → -9 dB, `amp_gain` 58 → 55 %, `amp_middle` 2.8 → 3.1 dB, `amp_treble` -1.3 → -0.5 dB, `cab_low_cut` 72 → 74 Hz, `cab_high_cut` 6500 → 6600 Hz, `delay_time` 352 → 348 ms, `delay_feedback` 22 → 30 %, `delay_mix` 18 → 19 %, `chorus_rate` 0.55 → 0.43 Hz, `chorus_depth` 23 → 16 %, `chorus_width` 78 → 72 %, `chorus_mix` 12 → 9 %, `plate_pre_delay` 12 → 21 ms, `plate_decay` 2.1 → 1.65 s, `plate_damping` 8000 → 4550 Hz, `plate_mix` 30 → 10 %, `blues_gain` 48 → 53 %, `blues_body` 60 → 57 %, `blues_tone` 47 → 49 %, `blues_level` 2 → 1 dB, `digital_delay_time` 350 → 355 ms, `digital_delay_feedback` 35 → 22 %, `digital_delay_damping` 12000 → 4850 Hz, `digital_delay_mix` 28 → 17 %, `soft_gate_threshold` -60 → -65 dBFS, `soft_gate_softness` 40 → 65 %, `soft_gate_knee` 8 → 12 dB.

### Cryin'

The Ironwake and input gate gave the previous rig a modern preamp sound. Switching to pedal clipping into Sterling and reducing the candidate compressor ratio restored picking range. The nominal −8 to +8 dB DI spread increased by 1.5 dB.

- Before — Soft Noise Gate → Compressor → British Distortion → Ironwake 100 → Bramble 1×12 / Factory mic → Stereo Delay → Plate Reverb.
- After — Compressor → British Distortion → Sterling 65 → Bramble 1×12 / Folio C1 condenser → Digital Delay → Plate Reverb.
- Controls — `output` -4.5 → 1.7 dB, `comp_threshold` -27 → -28 dB, `comp_ratio` 2.6 → 1.6 :1, `comp_attack` 17 → 21 ms, `comp_release` 180 → 240 ms, `comp_makeup` 2 → 1 dB, `amp_gain` 48 → 47 %, `amp_bass` -0.4 → -0.5 dB, `amp_middle` 3.2 → 4 dB, `amp_treble` -2.9 → -2.3 dB, `amp_presence` -0.7 → 0.5 dB, `amp_sag` 23 → 22 %, `cab_low_cut` 82 → 81 Hz, `cab_high_cut` 6950 → 6100 Hz, `delay_time` 397 → 348 ms, `delay_feedback` 22 → 30 %, `delay_mix` 12 → 19 %, `plate_pre_delay` 28 → 27 ms, `plate_decay` 2.7 → 2.45 s, `plate_mix` 17 → 16 %, `amp_tight` 1 → 0, `british_drive` 18 → 28 %, `british_tight` 23 → 22 %, `british_tone` 50 → 42 %, `british_level` -12 → -5 dB, `digital_delay_time` 350 → 401 ms, `digital_delay_feedback` 35 → 19 %, `digital_delay_damping` 12000 → 4700 Hz, `digital_delay_mix` 28 → 14 %, `soft_gate_threshold` -60 → -65 dBFS, `soft_gate_softness` 40 → 65 %, `soft_gate_knee` 8 → 12 dB.

### Love Thing

The previous factory mic and longer wet return made the lead feel less intimate in the design. The new setup pulls the modeled mic back, increases the partially blended drive, and shortens both returns. Output gain recovers the loss at the mic.

- Before — Transparent Overdrive → Northwick 80 → Foundry 4×12 / Factory mic → Digital Delay → Plate Reverb.
- After — Transparent Overdrive → Northwick 80 → Foundry 4×12 / Coil D1 25 cm → Digital Delay → Plate Reverb.
- Controls — `output` -3.1 → 2.8 dB, `amp_gain` 52 → 53 %, `amp_middle` 4 → 3.7 dB, `amp_treble` -2.7 → -2.1 dB, `amp_sag` 24 → 20 %, `cab_high_cut` 7250 → 6700 Hz, `plate_decay` 2.2 → 1.75 s, `plate_mix` 14 → 12 %, `transparent_gain` 12 → 18 dB, `transparent_tone` -0.5 → -1.2 dB, `transparent_blend` 73 → 70 %, `digital_delay_time` 352 → 337 ms, `digital_delay_feedback` 21 → 17 %, `digital_delay_damping` 5600 → 4900 Hz, `digital_delay_mix` 14 → 12 %.

### For the Love of God

The previous detune occupied more of the foreground. The new ribbon voicing reduces detune mix while retaining a wide hall. The quiet threshold is entirely pickup- and interface-dependent, so the factory rig omits the gate.

- Before — Soft Noise Gate → Cinder wah (bypassed) → British Distortion → Orison 55 → Anvil 2×12 / Factory mic → Detune → Stereo Delay → Hall Reverb.
- After — Cinder wah (bypassed) → British Distortion → Orison 55 → Anvil 2×12 / Weft R1 ribbon → Detune → Digital Delay → Hall Reverb.
- Controls — `output` -3.1 → -4.7 dB, `amp_gain` 59 → 57 %, `amp_middle` 3.5 → 4 dB, `cab_low_cut` 80 → 85 Hz, `cab_high_cut` 6750 → 6650 Hz, `delay_time` 420 → 348 ms, `delay_feedback` 28 → 30 %, `delay_mix` 22 → 19 %, `reverb_decay` 3.2 → 3 s, `reverb_damping` 4600 → 4850 Hz, `amp_sustain` 67 → 61 %, `british_drive` 24 → 26 %, `british_tone` 47 → 49 %, `digital_delay_time` 350 → 428 ms, `digital_delay_feedback` 35 → 25 %, `digital_delay_damping` 12000 → 5100 Hz, `digital_delay_mix` 28 → 20 %, `detune_cents` 8 → 7 cents, `detune_width` 90 → 83 %, `detune_mix` 25 → 17 %, `soft_gate_threshold` -60 → -65 dBFS, `soft_gate_softness` 40 → 65 %, `soft_gate_knee` 8 → 12 dB.

### Tender Surrender

The previous rig was one of the loudest factory leads on the measured phrase. A lighter Briar send, less bloom, and an angled dynamic mic leave room for the attack. The plate is shorter and lower in the mix.

- Before — Soft Noise Gate → Blues Overdrive → Juniper 35 → Foundry 4×12 / Factory mic → Plate Reverb.
- After — Blues Overdrive → Juniper 35 → Foundry 4×12 / Coil D1 angled → Plate Reverb.
- Controls — `amp_gain` 50 → 49 %, `amp_bass` 1 → 0.5 dB, `amp_middle` 2.8 → 3 dB, `amp_sag` 31 → 26 %, `cab_low_cut` 75 → 78 Hz, `cab_high_cut` 6400 → 6900 Hz, `plate_pre_delay` 19 → 18 ms, `plate_decay` 1.85 → 1.53 s, `plate_mix` 16 → 12 %, `amp_bloom` 65 → 58 %, `blues_gain` 27 → 22 %, `blues_body` 55 → 51 %, `blues_tone` 49 → 52 %, `soft_gate_threshold` -60 → -65 dBFS, `soft_gate_softness` 40 → 65 %, `soft_gate_knee` 8 → 12 dB.

### Sweet Child O' Mine

The earlier preset had more pedal drive and a longer plate. The retune keeps Loxley Cascade, voices the angled dynamic mic, and reduces pedal drive while raising its send. The 220 Hz probe guided both the nominal distortion floor and the hot-input ceiling. Cinder is bypassed in scene A and enabled in B.

- Before — Cinder wah (bypassed) → British Distortion → Loxley 90 → Anvil 2×12 / Factory mic → Plate Reverb.
- After — Cinder wah (bypassed) → British Distortion → Loxley 90 → Anvil 2×12 / Coil D1 angled → Plate Reverb.
- Controls — `output` -3.8 → -5.1 dB, `amp_gain` 53 → 54 %, `amp_middle` 4.3 → 4.5 dB, `amp_treble` 0.5 → 0.3 dB, `cab_high_cut` 6500 → 6750 Hz, `plate_pre_delay` 30 → 29 ms, `plate_decay` 2.6 → 2.43 s, `plate_damping` 5200 → 4900 Hz, `plate_mix` 33 → 31 %, `british_drive` 25 → 22 %, `british_level` -16 → -14 dB.

### November Rain

The earlier rack used pedal clipping and less amp gain. The first solo now uses Loxley Cascade alone for distortion. The ribbon and lower cabinet cut round the high end. The late direct note measures louder on the decay probe, with a smaller soft-to-hot response and increased intermodulation on the hot synthetic probe.

- Before — Soft Noise Gate → British Distortion → Loxley 90 → Anvil 2×12 / Factory mic → Plate Reverb.
- After — Loxley 90 → Anvil 2×12 / Weft R1 ribbon → Plate Reverb.
- Controls — `input` -3 → -1 dB, `output` -2.9 → -5.9 dB, `amp_gain` 56 → 68 %, `amp_bass` 0.4 → 0 dB, `amp_middle` 4.5 → 4 dB, `amp_treble` -1.6 → -3.4 dB, `amp_presence` 0.3 → -0.8 dB, `amp_sag` 28 → 27 %, `cab_low_cut` 75 → 78 Hz, `cab_high_cut` 6100 → 5650 Hz, `plate_pre_delay` 19 → 28 ms, `plate_decay` 2.25 → 2.45 s, `plate_damping` 4400 → 4100 Hz, `plate_mix` 14 → 19 %, `amp_focus` 30 → 27 %, `amp_cascade` 0 → 1, `british_drive` 29 → 55 %, `british_tight` 20 → 46 %, `british_level` -14 → -13 dB, `soft_gate_threshold` -60 → -65 dBFS, `soft_gate_softness` 40 → 65 %, `soft_gate_knee` 8 → 12 dB.

### Surfing with the Alien

The earlier Northwick and tube saturation supplied a British amp edge. Rivet supplies more of the clipping into a clean-style Sterling and a close condenser. The synthetic intermodulation rose while the recorded input-level swing grew. The gate uses a lower threshold and range.

- Before — Soft Noise Gate → Cinder wah (bypassed) → Tube Saturation → Northwick 80 → Anvil 2×12 / Factory mic → Detune → Digital Delay.
- After — Soft Noise Gate → Cinder wah (bypassed) → Hard-Clipping Distortion → Sterling 65 → Anvil 2×12 / Folio C1 on-axis → Detune → Digital Delay.
- Controls — `output` -3.9 → 0.5 dB, `amp_gain` 59 → 41 %, `amp_middle` 4.5 → 2.3 dB, `amp_treble` 1.5 → 0.2 dB, `amp_presence` 1.8 → 0.8 dB, `amp_sag` 23 → 17 %, `cab_low_cut` 83 → 84 Hz, `cab_high_cut` 7200 → 7400 Hz, `amp_damping` 45 → 0 %, `amp_lead` 1 → 0, `hard_clip_drive` 47 → 31 %, `hard_clip_filter` 36 → 53 %, `hard_clip_asymmetry` 0 → 37 %, `hard_clip_level` -12 → -2 dB, `tube_saturation_drive` 49 → 40 %, `tube_saturation_tone` 60 → 50 %, `tube_saturation_level` -5 → -6 dB, `digital_delay_time` 285 → 281 ms, `digital_delay_mix` 11 → 9 %, `detune_cents` 14 → 12 cents, `detune_width` 52 → 66 %, `detune_mix` 19 → 23 %, `soft_gate_threshold` -60 → -72 dBFS, `soft_gate_range` 15 → 10 dB.

### Satch Boogie (Solo)

The earlier small open-back cabinet and tube stage softened the separation from the riff. A close on-axis dynamic on Foundry gives the solo its own attack with the same amp and pedal families as the riff.

- Before — Tube Saturation → Northwick 80 → Bramble 1×12 / Factory mic → Digital Delay.
- After — Hard-Clipping Distortion → Northwick 80 → Foundry 4×12 / Coil D1 on-axis → Digital Delay.
- Controls — `amp_gain` 60 → 62 %, `amp_middle` 3.7 → 4 dB, `cab_low_cut` 84 → 88 Hz, `cab_high_cut` 6800 → 6850 Hz, `hard_clip_drive` 47 → 19 %, `hard_clip_filter` 36 → 47 %, `hard_clip_asymmetry` 0 → 35 %, `hard_clip_level` -12 → -9 dB, `tube_saturation_drive` 45 → 40 %, `tube_saturation_tone` 54 → 50 %, `tube_saturation_level` -7 → -6 dB, `digital_delay_time` 228 → 231 ms, `digital_delay_feedback` 15 → 14 %, `digital_delay_damping` 5200 → 4950 Hz, `digital_delay_mix` 11 → 10 %.

### The Audience Is Listening (Solo)

The solo keeps the British-voiced amp and hard-clipped onset, with a closer angled mic and slightly longer echo. The separate riff now uses the evidence-backed American combo direction.

- Before — Hard-Clipping Distortion → Loxley 90 → Anvil 2×12 / Factory mic → Digital Delay → Plate Reverb.
- After — Hard-Clipping Distortion → Loxley 90 → Anvil 2×12 / Coil D1 angled → Digital Delay → Plate Reverb.
- Controls — `output` 0 → -1.4 dB, `amp_gain` 56 → 57 %, `amp_middle` 3.7 → 4 dB, `cab_high_cut` 6800 → 7050 Hz, `plate_decay` 1.37 → 1.48 s, `plate_mix` 10 → 11 %, `amp_focus` 38 → 40 %, `hard_clip_drive` 12 → 15 %, `hard_clip_filter` 49 → 48 %, `digital_delay_time` 225 → 246 ms, `digital_delay_feedback` 15 → 16 %, `digital_delay_damping` 4900 → 5300 Hz, `digital_delay_mix` 10 → 11 %.

### Welcome to the Jungle (Solo)

The earlier solo carried an echo and plate. The short room and close dynamic provide a drier break with less competition from repeat notes.

- Before — Soft Noise Gate → British Distortion → Loxley 90 → Anvil 2×12 / Factory mic → Digital Delay → Plate Reverb.
- After — Soft Noise Gate → British Distortion → Loxley 90 → Anvil 2×12 / Coil D1 on-axis → Room Reverb.
- Controls — `output` -3.7 → -7 dB, `amp_gain` 59 → 62 %, `amp_middle` 4.2 → 4.3 dB, `amp_treble` 0.8 → 0.6 dB, `cab_low_cut` 85 → 92 Hz, `room_decay` 0.55 → 0.73 s, `room_damping` 5500 → 5400 Hz, `room_mix` 28 → 7 %, `plate_pre_delay` 14 → 12 ms, `plate_decay` 1.26 → 2.1 s, `plate_mix` 11 → 30 %, `british_drive` 27 → 22 %, `british_tone` 55 → 52 %, `digital_delay_time` 248 → 350 ms, `digital_delay_feedback` 14 → 35 %, `digital_delay_damping` 5000 → 12000 Hz, `digital_delay_mix` 8 → 28 %.

### Satch Boogie

The previous tube stage and cabinet differed from the researched riff chain. Rivet and Northwick with the 25 cm edge position are the app approximation for the DS-1, Marshall and more distant mic. Bass filtering and a short room keep the spaces between chords audible.

- Before — Soft Noise Gate → Tube Saturation → Northwick 80 → Anvil 2×12 / Factory mic → Room Reverb.
- After — Soft Noise Gate → Hard-Clipping Distortion → Northwick 80 → Foundry 4×12 / Coil D1 25 cm edge → Room Reverb.
- Controls — `output` -4 → -2.7 dB, `amp_gain` 68 → 62 %, `amp_middle` 3.4 → 3.2 dB, `amp_sag` 18 → 16 %, `cab_low_cut` 86 → 100 Hz, `cab_high_cut` 7300 → 7500 Hz, `room_decay` 0.64 → 0.58 s, `room_mix` 8 → 7 %, `amp_damping` 57 → 63 %, `hard_clip_drive` 47 → 17 %, `hard_clip_filter` 36 → 53 %, `hard_clip_asymmetry` 0 → 34 %, `hard_clip_level` -12 → -9 dB, `tube_saturation_drive` 48 → 40 %, `tube_saturation_tone` 57 → 50 %, `tube_saturation_level` -4 → -6 dB.

### The Audience Is Listening

The previous Loxley riff shared its main amp with the solo. A Fieldnote tweed and open-back Bramble give the riff a distinct American combo response based on Vai’s Fender Deluxe account.

- Before — Hard-Clipping Distortion → Loxley 90 → Foundry 4×12 / Factory mic → Room Reverb.
- After — Hard-Clipping Distortion → Fieldnote 25 → Bramble 1×12 / Coil D1 on-axis → Room Reverb.
- Controls — `output` 1.3 → -1 dB, `amp_gain` 52 → 59 %, `amp_bass` -1.2 → -1 dB, `amp_middle` 2.5 → 2.2 dB, `amp_treble` 1.2 → 0.7 dB, `amp_presence` 1.6 → 1.2 dB, `amp_sag` 17 → 15 %, `cab_low_cut` 93 → 98 Hz, `cab_high_cut` 7100 → 7350 Hz, `room_decay` 0.7 → 0.56 s, `room_mix` 10 → 8 %, `amp_bias` 50 → 48 %, `amp_focus` 34 → 0 %, `hard_clip_drive` 8 → 17 %, `hard_clip_level` -10 → -5 dB.

### Welcome to the Jungle

The earlier rack already had the documented 318 ms timing. The new mic and upstream gain preserve that timing while Daymark’s mix raises the first repeat. The measured repeat is 2.8 dB below the direct peak.

- Before — Soft Noise Gate → British Distortion → Loxley 90 → Foundry 4×12 / Factory mic → Digital Delay.
- After — Soft Noise Gate → British Distortion → Loxley 90 → Foundry 4×12 / Coil D1 on-axis → Digital Delay.
- Controls — `output` -4.5 → -4.8 dB, `amp_middle` 3.3 → 3.5 dB, `amp_sag` 19 → 17 %, `cab_low_cut` 88 → 96 Hz, `cab_high_cut` 7300 → 7250 Hz, `british_drive` 21 → 17 %, `british_level` -12 → -14 dB, `digital_delay_damping` 6700 → 7100 Hz, `digital_delay_mix` 38 → 42 %.

## Audio files and limitations

Open `out/reports/artist-tone-review` in the local workspace. Each preset folder has `original.wav` and `optimized.wav` for the shared DI, an additional `*-played.wav` pair using played techniques or rhythm excerpts, and `comparison.json`. The measurement folder contains raw comparison tables, spectral analysis, both parameter banks, and benchmark results. The reference inputs and license attribution are listed in the artifact README. Reproduce a fixed-block render with:

```sh
build/desktop/cyfrin-render --render tests/fixtures/audio/reference-di.wav output.wav satriani-always-with-me --block-size 128
```

No human listening or isolated-stem comparison was performed in this pass. Studio controls that the original recording sources did not establish remain engineering approximations. The rendered DI set verifies a recorded bridge source, a recorded neck humbucker, and original played technique excerpts. A controlled comparison with low-output single coils, high-output humbuckers and active pickups remains open. Source separation, acoustic feedback, and the mastering chain were outside the preset retune. No artist recording is included in the artifacts. [Recording research](ARTIST_TONE_RESEARCH.md) · [Pickup and calibration guide](ARTIST_PRESET_GUIDE.md)
