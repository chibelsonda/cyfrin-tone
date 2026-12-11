# Studio design

The resizable JUCE editor has full-height Presets and Gear sidebars around three stacked rows. The selected device appears above the cabinet, and the signal chain below them shows Ember, Vesper 50 and the cabinet in processing order. Selecting a tile in Gear or in the chain opens its device or highlights the cabinet. Vesper 50 opens by default.

Charcoal panels and a warm stage backdrop frame the product photography. Brass marks focus, selection and signal flow. Device and global bypass states include text labels. The footer places input and output levels next to their respective gain controls.

Cast metal, fasteners, machined sockets, Tolex, woven cloth and silkscreen marks come from original Cycles scenes. The Ember and Vesper 50 models include seated plugs and curved cables. The knob center, footswitch and power jewel are projected from each Blender camera into the native layout. The footswitch and header button operate the same DSP parameter.

The **Parameters** button adds named numeric controls while the hardware knobs remain active. The cabinet row shows the active impulse response and exposes its bypass and cut filters. The full-width footer groups each gain knob with its peak and RMS meter, with global output protection and DSP latency in the middle.

The toolbar puts preset navigation to the right of the brand and groups rig actions and a standalone fullscreen icon at the far edge. Short layouts tighten the chain and monitor to leave more height for the two center panels. The studio scales up on large displays so labels, hardware knobs and their hit areas grow together.

## Source layout

`Editor.cpp` places the panels and coordinates preset changes, device selection, file dialogs and fullscreen. The panels live in `src/juce/ui/`.

- `PresetLibrary` owns search, preset rows and the save and load buttons.
- `HardwareStage` owns the Blender artwork, control coordinates and parameter attachments for each device.
- `CabinetPanel` shows the active cabinet impulse response and binds the existing bypass and cut filters.
- `GearBrowser` and `SignalChain` use `GearTile` for selection and bypass feedback.
- `StudioToolbar` owns preset navigation, parameters, bypass and fullscreen controls.
- `MonitorView` owns the gain knobs, meters and protection control. `StudioTheme` and `StudioKnob` provide the shared rendering and controls.
