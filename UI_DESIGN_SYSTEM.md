# Studio design

The resizable JUCE editor has full-height Presets and Gear sidebars around three stacked rows. The selected device appears above the cabinet, and the signal chain below them shows all inserted modules in processing order. Gear groups the catalog and installed copies by category. The Pedals tab has a type filter, and the signal-chain menus use the same categories. Selecting a card marked **+ Add to chain** inserts that device and opens its controls. Selecting an installed tile opens its device or highlights the cabinet. Gear scrolls when the list exceeds the available height. If the cabinet is removed, the selected device uses its space. Vesper 50 opens by default.

Dark charcoal panels and a photographic walnut studio stage frame the hardware. The header, footer, and panels use subtle highlights that extend evenly across their width and fade down the surface. Spacing and fine dividers separate sections and Gear rows. Brighter amber marks selection and keyboard focus, and meter segments near the top of the range turn amber. Device and global bypass states include text labels. Presets scroll when the available height is short, and the selected preset scrolls into view.

Cast metal, fasteners, machined sockets, Tolex, woven cloth and silkscreen marks come from original Cycles scenes. The Ember and Vesper 50 models include seated plugs and curved cables. The knob center, footswitch and power jewel are projected from each Blender camera into the native layout. The footswitch and header button operate the same DSP parameter.

The **Parameters** button adds named numeric controls while the hardware knobs remain active. The cabinet row shows the active impulse response and exposes its bypass and cut filters. The full-width footer groups each gain knob with its peak and RMS meter, with global output protection and DSP latency in the middle.

The toolbar puts preset navigation to the right of the brand and groups rig actions and a standalone fullscreen icon at the far edge. Short layouts tighten the chain and monitor to leave more height for the two center panels. The studio scales up on large displays so labels, hardware knobs and their hit areas grow together.

The studio uses Roboto when available, with a native sans-serif fallback. Buttons, parameter labels and readouts use regular weight. Headings and selected device names use medium where the family provides it. Signal-chain tiles use a brass outline to show the destination while dragging.

## Source layout

`src/ui/screens/Editor.cpp` places the panels and coordinates preset changes, device selection, file dialogs and fullscreen. The studio uses separate component, hardware, control and theme folders under `src/ui/`.

- `PresetLibrary` owns search, preset rows and the save and load buttons.
- `HardwareStage` owns the Blender artwork, control coordinates and parameter attachments for each device.
- `CabinetPanel` shows the active cabinet impulse response and binds the existing bypass and cut filters.
- `GearBrowser` and `SignalChain` use `GearTile` for selection and bypass feedback.
- `StudioToolbar` owns preset navigation, parameters, bypass and fullscreen controls.
- `MonitorView` owns the gain knobs, meters and protection control. `StudioTheme` and `StudioKnob` provide the shared rendering and controls.

## Noise control

Gear keeps Gates and Noise Control within Dynamics and matches the subgroup name in search. The pedal faces center each control legend on its knob or switch, with spacing based on that control row. The selectors show their choices through tooltips and the shared precision editor. Adaptive Silence has an Adaptive switch, and Quiet Spectrum places Freeze alongside its frequency and transient controls. The catalog previews keep the same enclosure finish and crop away the stage cables. [Hardware mappings](HARDWARE_ASSET_PIPELINE.md#noise-control-devices)
