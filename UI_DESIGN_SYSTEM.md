# Studio design

## Recorder arrangement

Keep take lanes collapsed by default. The first row remains the composite when users expand a page of up to four passes. Highlight the current source on each linked lane. A swipe changes the covered phrases together. Keep group routing independent from timing edits. Put clock labels and marker names on separate ruler rows. The amber line on an automated track shows its relative gain envelope. Red identifies a Touch envelope. The third meter column shows the Hall send in blue. The arm control and the Off, Auto and On monitor control have distinct states. Keep the idea input number at the start of the transport notice throughout opt-in capture. Master meters read the arrangement and the footer reads the combined output. [Recorder workflow](docs/RECORDING_PROJECTS.md)

Expose the headphone switch and send amount only when four standalone outputs are active. The track meter adds an amber playback send bar beside the blue Hall bar when the pair is enabled. Preserve the amount across project loads while resetting the output switch to prevent unexpected routing. Label the background render **Freezing** and offer **Cancel freeze** until publication.

The resizable JUCE editor docks Presets and Gear on either side of the hardware workspace. Compact strips identify the selected device and cabinet, and the signal chain below them shows all inserted modules in processing order on a shared surface. Gear groups the catalog and installed copies by category. The Pedals tab has a type filter, and the signal-chain menus use the same categories. Selecting **+ Add to chain** inserts the device and opens its controls. Selecting installed gear opens its device or highlights the cabinet. Gear scrolls when the list exceeds the available height. If the cabinet is removed, the selected device uses its space. Vesper 50 opens by default.

Solid charcoal surfaces and fine dividers define the workspace, sidebars, and control strips. The photographic walnut stage reaches the hardware area's edges. Gear List and Tiles place thumbnails directly on the sidebar surface. Gear uses list and grid icons for the view and distinct silhouettes for the catalog filters. These buttons have tooltips, accessible names, and an amber selected state. A gold rail marks the active Gear and Presets entries, and a separate gold outline shows keyboard focus. The signal chain uses direct routing lines and an outline around the selected hardware. Meter segments near the top of the range turn amber, and device and global bypass states include text labels.

Cast metal, fasteners, machined sockets, Tolex, woven cloth and silkscreen marks come from original Cycles scenes. The Ember and Vesper 50 models include seated plugs and curved cables. The knob center, footswitch and power jewel are projected from each Blender camera into the native layout. The footswitch and header button operate the same DSP parameter.

The **Parameters** button adds named numeric controls while the hardware knobs remain active. The cabinet row shows the active impulse response and exposes its bypass and cut filters. The footer centers each stereo LED pair on its gain knob, with the dBFS peak reading below the LEDs. Global output protection and DSP latency sit in the middle.

The 44-logical-pixel toolbar puts preset navigation to the right of the brand and groups workspace and rig controls at the far edge. The standalone **Settings** gear opens Audio/MIDI Settings and app state commands. The desktop supplies the title bar and window buttons. Each sidebar has a labeled icon toggle. The app remembers Gear visibility, and Presets hides at compact widths with a temporary toolbar override. Short layouts tighten the chain and monitor to leave more height for the center workspace. Studio applies UI scale to the content within the host editor bounds and caps it to fit the window.

The studio uses Roboto when available, with a native sans-serif fallback. Buttons, parameter labels and readouts use regular weight. Headings and selected device names use medium where the family provides it. Signal-chain tiles use a brass outline to show the destination while dragging.

## Source layout

`src/ui/screens/Editor.cpp` places the panels and coordinates preset changes, device selection, and file dialogs. The standalone window owns desktop shortcuts and provides settings, app state commands, and capture access to the editor.

The feature folders under `src/ui/components` keep each workspace and its supporting views together. `recorder` holds the Recorder and its arrangement editor, and `live` holds the Live workspace, scenes, and setlist controls. The app-wide toolbar and monitor live in `studio`. Shared visualization and A/B playback components live in `analyzer`.

- `PresetLibrary` owns search, preset rows and the header actions menu. It delegates rig capture and recall to Studio.
- `HardwareStage` caches device views per rack slot. It maps hardware artwork and manifest coordinates to native controls and owns the active parameter bindings. The device header contains **Parameters**.
- `CabinetPanel` shows the selected response and binds bypass, cut filters and modeled Room level. The Room knob sits beside the filters and uses the selected cabinet slot's automation. Dragging a mic moves its capsule sideways, and the **Position** callout edits offset, distance and directional aim. Releasing the drag or applying the callout queues one response on the asset worker.
- `GearBrowser` and `SignalChain` use `GearTile` for selection and bypass feedback.
- `StudioToolbar` owns preset navigation, workspace navigation, rig bypass, and the standalone settings gear.
- `MonitorView` owns the gain knobs, meters, input status, and protection control. `StudioLook` and the controls under `src/ui/controls` provide shared rendering and interaction.

Parameter attachments send control changes through JUCE's parameter state and keep controls current with automation. Structural edits use processor routing commands. The Studio timer pulls snapshots for meters, presets, asset status and transport state, keeping painting on the message thread. [Studio editor](src/ui/screens/Editor.cpp) · [Hardware controls](src/ui/hardware/HardwareStage.cpp)

Studio forms and alerts share left-aligned headings, aligned input fields, and fixed action rows. Longer forms use two columns where they fit. The content scrolls on shorter displays, and keyboard focus brings the active field into view. Primary and destructive actions have distinct styling. Audio/MIDI Settings and the Recorder mixer use the same dark palette in their native windows. [Dialog layout](src/ui/theme/StudioAlertWindow.cpp) · [Studio theme](src/ui/theme/StudioTheme.cpp)

## Noise control

Gear keeps Gates and Noise Control within Dynamics and matches the subgroup name in search. The pedal faces center each control legend on its knob or switch, with spacing based on that control row. The selectors show their choices through tooltips and the shared precision editor. Adaptive Silence has an Adaptive switch, and Quiet Spectrum places Freeze alongside its frequency and transient controls. The catalog previews keep the same enclosure finish and crop away the stage cables. [Hardware mappings](HARDWARE_ASSET_PIPELINE.md#noise-control-devices)


Recorder docks the multitrack timeline beneath its transport. The timeline uses the full workspace width when the camera preview is closed. The empty timeline offers New project and Open project. The Project menu manages the open song, and Takes & Video and Arrangement switch timelines beneath the shared transport. Backing audio appears as an independent arrangement track. The camera, transport, settings, and file actions use the shared Studio icons and tooltips. [Project workspace](src/ui/components/recorder/RecordingProjectView.cpp)


While stopped with available inputs armed, the arrangement title leads with estimated disk minutes. The tooltip distinguishes total volume capacity from the per-take limit. During recording, the transport notice uses the writer’s live estimate. Both views flag low capacity below two minutes and distinguish an unknown reading from a full volume.

On manual and automatic stops, Arrangement and Takes & Video show the current save step in the shared transport. Stop remains disabled during project finalization. The arrangement cursor takes the last playback position when a take finishes, even if the entire take fell between two UI polls. The signed clip offset changes placement independently of the playhead.

The Timeline menu groups **Select**, **Audition** and **Loop** by song region. An audition plays once and leaves the current edit selection and saved loop intact. **Punch crossfades** shows the saved duration with a check mark, including **Off** for hard cuts. It applies to future punches.

Arrangement keeps numbered track names, input routing, and a vertical ellipsis for track settings in a fixed left column. Standard lanes are 72 logical pixels tall. Mute and Solo sit above the labeled gain and pan readouts, with vertical stereo meters at the right edge. Input tracks also show Arm and Mon. The Recorder Mixer button opens a dock below the project timeline. Fine vertical dividers separate the scrolling channel strips, and the master stays at the right edge. Practice groups backing transport and metronome above the waveform, with loop markers visible and session and playback options in menus. Looper groups capture and editing above its clock and progress, with loop timing and MIDI in Settings. Live pairs compact preset navigation with labeled scene and footswitch targets. Common utility icons retain accessible names and tooltips. [Project mixer](docs/RECORDING_PROJECTS.md#sample-placement-and-mixer)
