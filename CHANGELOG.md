# Changelog

## 0.1.0 development milestone

- Added the preset library, dedicated hardware workspace, Gear browser, signal-chain strip and split monitor footer.
- Split the studio panels and shared controls into independently editable components.
- Refined the toolbar and hardware workspace for compact windows and large displays.
- Arranged the center workspace into device, cabinet and signal-chain rows with full-height preset and Gear sidebars.
- Exposed the existing cabinet filters and bypass, added Gear category tabs and condensed the input and output monitor.
- Added fullscreen to the standalone studio with a toolbar toggle, F11 and Esc.
- Added the shared stereo DSP engine, JUCE standalone, VST3 and LV2 builds and the offline WAV renderer.
- Added the reference lead rig, three additional factory presets, serial signal-path editing, tempo sync and local state persistence.
- Added bounded WAV IR import and mono LSTM NAM loading, with audio-thread-safe asset handoff.
- Created original editable Blender scenes, layered Cycles renders, aligned physical knobs and footswitches, plus a precise parameter view.
- Rendered audio plugs and cables for Ember and Vesper 50 and applied a charcoal and warm brass palette to the studio.
- Added drag-and-drop serial routing, keyboard-accessible tile actions, and undo and redo for chain moves.
- Switched studio text to regular and medium weights for clearer fullscreen typography.
- Added serial effect insertion, removal and replacement, and wired the gate, compressor, EQ, delay and reverb into the studio.
- Added per-effect clipboard transfer and portable `.cyfrinfx` preset files.
- Added a second instance of each pedal with independent automation and session recall.
- Rendered every pedal straight-on with audio jacks and cables, grouped code by feature, and split each pedal's DSP into its own source and header.
- Added a two-branch split, automatic latency compensation, an automatable blend, and undo and redo for branch edits.
- Added independently controllable second amp and cabinet slots with separate NAM captures and cabinet IRs. Reported latency is fixed at 280 samples.
- Added Tidelight stereo chorus with a front-facing pedal, four automatable controls, and an independent duplicate slot.
- Rendered all seven pedals with thicker cables that hang straight down from their input and output plugs.
- Made Gear show the full catalog with one-click insertion for devices outside the current rig.
- Added Slipstream stereo flanger with automatable signed feedback and cable-free thumbnails throughout the Gear sidebar.
- Added Sundrift four-stage phaser with stereo sweep, signed feedback, and independent automation for the duplicate slot.
- Added Lumenfall stereo tremolo with a continuous Shape control from sine through triangle to softened square.
- Added Splitbeam harmonic tremolo with alternating bass and treble modulation and an adjustable crossover.
- Added Parallax stereo vibrato with a fully wet pitch sweep, stereo phase control and an independent duplicate slot.
- Added Turntide rotary speaker with separate horn and drum speed ramps and stereo pickup.
- Grouped Gear and signal-chain menus by effect type and added a pedal-type filter.
- Added Aureole optical vibe with a lamp-shaped sweep and a Chorus/Vibrato selector. Presets can store all 32 slots in one branch.
- Added Meridian stereo auto-pan with equal-power balance and a continuous Shape knob. Rigs can store all 34 slots in one branch.
- Added Driftwood bucket-brigade-style delay with darker repeats, stereo modulation and crossfaded time changes. Both delay pedals now expose tempo sync, beat divisions and standalone tap tempo.
- Added Windlass stereo tape echo with independent Wow and Flutter, tape Drive, and tempo sync.
- Added Crosswind ping-pong delay with a selectable starting side, alternating repeats, and tempo sync.
- Added a recorded DI-derived fixture, processed reference WAVs, automated checks and native build definitions.
