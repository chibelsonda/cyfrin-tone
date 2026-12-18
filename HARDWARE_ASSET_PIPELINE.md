# Hardware asset pipeline

## Register photographic bodies

The [current visual brief](docs/CYFRIN_TONE_PHOTOREALISTIC_HARDWARE_REDESIGN.md) supersedes the [earlier Blender brief](docs/CYFRIN_TONE_HARDWARE_VISUAL_REALISM_AND_PEDAL_REDESIGN.md). Studio uses original transparent photographic-style images. Building and running the app needs only the checked-in runtime PNGs and manifest.

### Sources and selection

[Master sheets](assets/hardware/studio/masters) retain the production regions of the original built-in OpenAI image generator output. The [exact prompts](assets/hardware/studio/PROMPTS.md) and [cell assignments](tools/hardware/collection.py) document their origin. These are synthetic product images. No vendor artwork, textures or trademarks were imported. Keep the masters for future exports. Review the project's distribution rights if adding externally licensed files.

The [AmpliTube 5 pedalboard reference](https://thefxchain.com/products/ik-multimedia-amplitube-5-upgrade) informed the large dial groups, cast shadows and faceplate hierarchy. Compact and multi-control proportions were compared with [BOSS](https://www.boss.info/us/products/ds-1/), [Wampler](https://www.wamplerpedals.com/products/distortion-overdrive/tumnus/), [JHS](https://jhspedals.info/products/3-series-screamer), [Keeley](https://robertkeeley.com/product/keeley-compressor-plus/), [Strymon](https://www.strymon.net/product/bigsky/), [Eventide](https://www.eventideaudio.com/pedals/h90/) and [TC Electronic](https://www.tcelectronic.com/en/products/0709-agd). Other visual references included the [MXR fader layout](https://www.jimdunlop.com/content/manuals/M108.pdf), [Darkglass control groups](https://www.darkglass.com/pages/microtubes-b7k-manual) and printing on [Walrus](https://www.walrusaudio.com/blogs/news/pre-order-the-fathom-multi-function-reverb-now), [EarthQuaker](https://www.earthquakerdevices.com/afterneath/) and [Electro-Harmonix](https://www.ehx.com/products/op-amp-big-muff-pi/) pedals. Reference images are excluded from the application.

All 91 pedals use portrait rectangles with straight edges and slightly rounded corners, including the ten-band EQ and treadles. The final direction on enclosure shape takes precedence over the earlier requests for different silhouettes. There are 12 mini, 59 classic and 20 wider portrait models. The three sizes and 20 photographic finishes use 38 case and thumbnail pairs. Related pedals deliberately share tooling. The Redvale pedals use a common red enamel body and capped controls. The [portrait sheet](assets/hardware/studio/masters/portrait.png) holds four finishes and the [enclosure sheet](assets/hardware/studio/masters/enclosures.png) holds the other 16. Both use the row order in the collection table. Relay remains the compressor in the registered catalog.

### Overhead pedal collection

All 91 pedals use a top view. The first row of [overhead.png](assets/hardware/studio/masters/overhead.png) supplies the ivory, black skirted and brushed silver caps. Its second row supplies the stationary washer, moving button and amber lens. Six [other caps](assets/hardware/studio/masters/overhead_dials.png) and three [ribbed grips](assets/hardware/studio/masters/grip_dials.png) complete the 12 finishes. The grip sheet supplies the scalloped silver cap, nickel-trimmed graphite knob and fluted black knob in that order. Its indicators stop inside the metal rims. Packing fits the caps to 256-pixel square canvases and creates 192-pixel switch and lens layers. Crownline and Trestle use the same silver cap as Phosphor. Marlow uses the fluted black grip. The seven cabinet controls sit outside the physical equipment and use [flat interface dials](src/ui/theme/StudioTheme.cpp) without image layers.

Each pedal uses one finish and diameter across all its rotary controls. The [layout generator](tools/hardware/register.py) reserves clearance for scales in the widest row and limits each dial to 28% of the enclosure width. Three-row panels have a tighter vertical limit. Switches, faders and treadles have separate dimensions. The [validator](tools/blender/validate_assets.py) checks the registered diameters and the [native review](tests/ui/HardwareReview.cpp) compares the fitted JUCE slider areas at both stage sizes.

The top view uses a centred shaft and circular sweep. The plunger presses along the viewing axis, reducing its shadow and apparent diameter while the washer remains fixed. Lever photos align at the retaining nut. The stage centre-crops [walnut.png](assets/hardware/studio/masters/walnut.png) to fill the available space without stretching the grain. The amp rack and cabinet preview share a [floor-level view](#studio-backdrop). The model name and CYFRIN wordmark print directly on the finish without frames.

### Repacking

Run these commands from the repository root with Python 3.10 or newer, Pillow and FFmpeg. The [16 cable pairs](assets/hardware/studio/masters/plugs) keep the full height of their original panels. The packer splits each pair at the column specified in `CONNECTIONS`. The barrel and washer use a separate [source crop](assets/hardware/studio/masters/washer.png). Switchyard uses the wah connector at the original expression pedal height and reduced width.

```sh
python3 tools/hardware/pack.py
python3 tools/hardware/register.py
python3 tools/hardware/pack.py --check
python3 tools/blender/validate_assets.py
```

Use `pack.py --check` to audit the existing inventory without modifying the files. It checks atlas inputs, generated PNGs, direct CMake resources and UI references. The manifest validator is a standalone Python script. Regenerate the [runtime layers](assets/hardware/studio/layers) after updating an atlas or changing a crop. JUCE embeds these layers and the full-resolution walnut surface. The source atlases stay out of the binary. The [registration script](tools/hardware/register.py) retains the original parameter IDs, control types, option order and switch bindings from the [manifest](assets/hardware/manifest.json). Register any new control bindings there first. Run the [native review](TESTING.md#studio-hardware-review) after a rebuild.

### Layer contracts

- Cases are 512 pixels tall with a transparent margin. Thumbnail sources are 224 pixels tall. Both use one crop and identical normalized geometry. The editor composes the labels at 864 pixels high. The studio floor and amp rack stay separate from the equipment.
- [PedalArtwork](src/ui/hardware/PedalArtwork.cpp) aligns the two independent side plugs to the opaque sidewalls at their original jack heights. Their downward cable runs are visible on stage. Browser and chain thumbnails use the same enclosure, printing and neutral control positions without leads. The amp catalog uses a reduced version of the selected amp panel. The existing cabinet and microphone photos retain their original placement.
- The 12 families use 256-pixel square RGBA masters at runtime. The grip, contact shadow and studio reflection stay fixed. The inlay, pointer or raised cream blade follows the JUCE slider angle. Each cap has its shaft at the centre of its square layer. Both axes use the same radius so the pointer follows the printed scale. The validator rejects off-centre registrations. The optional vertical strip format stores equally sized square frames in increasing value order, including both endpoints, with lighting and pointer baked into each frame. The production set uses layered indicators. No per-angle AI frames were generated.
- [HardwareStage](src/ui/hardware/HardwareStage.cpp) binds the stomp button to effect enable, except for Freeze, which uses hold and displays the processor's holding state. The button animates the plunger locally on release. All hardware imagery, label composition and input handling belong on the UI thread.

Each registered control uses a parameter ID from the portable parameter table. Its normalized anchor is relative to the stage image, with the origin at the upper left. The native editor maps the anchor to the image's fitted bounds so the control moves with the art when the window resizes. Keep stage and preview assets separate when a preview crops away cables. Register new image resources in the desktop CMake image list. [Native anchor mapping](src/ui/hardware/HardwareStage.cpp) · [Asset validator](tools/blender/validate_assets.py)

For a mounted knob, `sprite` selects the cap texture while the native slider draws the position marker. An amplifier can also define an `input_connection` sprite for the Studio stage. Its `width` is a fraction of the fitted panel width. The normalized `plugX` and `plugY` coordinates identify the plug centre within the sprite and align it to the panel's `input_legend` anchor.

An amp panel with native legends can set `numbered_dials` to draw 0–10 labels and tick marks around its mounted knobs. The scale follows each slider's rotary travel. The Parameters view continues to display the stored values in their original units.

A stage panel can define a `toggle_collar` RGBA sprite centered on the switch pivot. A mounted toggle opts into the artwork with `lever_tip` set to `black` or `nickel`. Studio draws the lever in its current position around the fixed collar.

## Existing microphone layers

The legacy scene generator is retained for historical microphone assets. It is independent of the new photographic hardware packer.

`coil_d1_crossbeam.png` and `coil_d1_on_axis_crossbeam.png` use Crossbeam’s camera and canvas. The transparent layers show the same Coil D1 microphone and stand at each modeled position. The manifest links each layer to its cabinet, and the validator checks their aspect ratio against the photographed cabinet. Only the Cabinet panel draws the layers.

`coil_d1_25cm_crossbeam.png` and `coil_d1_25cm_edge_crossbeam.png` use the same microphone geometry positioned 25 cm from the baffle. The edge overlay shifts the capsule and boom toward the outside of the upper-left cone.

The four Coil D1 manifest entries also include a normalized `capsule` anchor projected by the same camera as the overlay. The Cabinet panel uses it to place the drag handle and find the nearest lateral position at the current distance.

`weft_r1_crossbeam.png` uses the same camera and shows the side-address ribbon, its stand, and its XLR lead at the modeled position.

`folio_c1_crossbeam.png` adds a side-address condenser layer on the same canvas, aimed at Crossbeam’s upper-right speaker.

`room_41_crossbeam.png` adds a spherical omnidirectional microphone, boom stand, and XLR cable. The camera and canvas match Crossbeam's, and the capsule models the position 1.10 m out from the baffle.

The editor reuses the rendered mic layers across the factory cabinets. The manifest locates each capsule in its source image, and the editor projects the modeled position onto each cabinet's speaker grid. Rendering and drag hit testing use the same projected capsule bounds.

[Blender background CLI documentation](https://docs.blender.org/manual/en/4.5/advanced/command_line/arguments.html)

## Stonewall enclosure

Only the side connections remain from this earlier panel.

The built-in image generator produced Stonewall’s front-facing graphite enclosure. The [cable pair](assets/hardware/studio/masters/plugs/limiter.png) preserves both sides. The current previews use the registered portrait case.

<details>
<summary>Image generation prompts</summary>

### Enclosure

```text
Use case: product-mockup. Game-ready isolated photorealistic hardware asset for the CYFRIN TONE guitar desktop application. Straight-on studio product photograph of the bare enclosure of an original guitar limiter stompbox. Camera exactly perpendicular to the front control face of the pedal, symmetrical upright portrait view, zero yaw, pitch and roll, no perspective, entire enclosure and both jacks visible with generous clearance on all sides. Approximately 3:4 width to height for the rectangular body. Satin dark graphite powder-coated cast aluminum case with rounded corners, subtle visible grain, soft worn bevels, dark brushed-metal face plate, four tiny slotted steel corner screws, a restrained copper-colored thin horizontal rule. Warm softbox from above-left, believable machining, crisp contrast and clean black details. Upper 25 percent contains only exact centered cream silver silkscreen text on three lines: "CYFRIN", "STONEWALL", "PEAK LIMITER". The middle and bottom are completely blank plain face plate for app controls, except corner screws; no printed labels, no markings, no mounting holes, no switches, no LEDs, no knobs, no other text. Two short matching silver quarter-inch jack sockets protrude horizontally at exactly the same height, at about 38 percent down the body, left and right edges, no plugs or cables. Transparent background with true alpha, no scenery, no floor or cast shadows outside the body.
```

### Stage layer

```text
Use case: precise-object-edit. Image 1 is the edit target. Prepare a stage-ready hardware layer for a guitar effects UI. Keep the original STONEWALL graphite enclosure front-facing and upright at its proportions and preserve its finish, upper text and copper rule. Add short black nickel 90-degree plugs fully inserted into both existing lateral jacks, thick black rubber cables dropping perfectly straight vertically from each plug to the very bottom edge of the image. Keep both cables parallel and identical at this view. Add a small round unlit amber LED in a nickel bezel centered around 69% down the body, and a single realistic chrome metal footswitch in a hex nut centered at 82% down the body. Small warm-gray silkscreen text "BYPASS" centered just below the footswitch. Place three evenly spaced exact small cream text labels "DRIVE", "CEILING", "RELEASE" on ONE single row across the upper-middle of the face about 36% down from the top of the body, with their horizontal centers at about 25%, 50%, and 75% of the enclosure width. Leave all the space immediately under these labels as blank graphite face for adding interactive knobs later. Preserve the transparent background. No knobs, no rotary markers, no other controls; preserve the exact camera orientation and clean coherent product photography. Frame the complete enclosure and plugs within the canvas and leave a small gap below the enclosure before the bottom canvas edge.
```

### Cable-free preview

```text
Use case: precise-object-edit. Image 1 is the edit target. Make a cable-free miniature catalog photo of the exact same photorealistic guitar limiter pedal for the CYFRIN TONE app. Remove the two connected black plugs and cables from the edges, retaining the short silver quarter-inch jack sockets against the edges of the case. Add exactly three matching dark gray vintage circular knobs with tiny ivory pointer lines, one centered directly below each of the three existing DRIVE, CEILING, and RELEASE labels. Knobs with ribbed grip, recessed gray faces, soft natural shadows; outer diameter roughly 17 percent of the face width. Keep all the original enclosure proportions, silkscreen text, finish, copper rule, position, amber LED, chrome footswitch, and the same straight-on view. True transparent background. Entire enclosure and both bare jack sockets within frame.
```

</details>

## Studio backdrop

The [cabinet floor](assets/hardware/cabinet_floor.png) is a 2172 × 724 RGB image of walnut planks and a studio wall. The [source prompt](assets/hardware/studio/PROMPTS.md#cabinet_floorpng) describes the camera and lighting. [CabinetPanel](src/ui/hardware/CabinetPanel.cpp) centre-crops the background to preserve perspective. Each model's projection records the centres of both feet and the lowest opaque row, measured relative to the full source image. Update these values when replacing a cabinet. The feet sit 90% down the preview, leaving visible floor below their contact shadows. Microphone painting and hit testing use the same fitted cabinet bounds.

The [open studio rack](assets/hardware/amp_rack.png) is a transparent 2060 × 763 frame over the same floor. [HardwareStage](src/ui/hardware/HardwareStage.cpp) fits each amp between the uprights. The support plane is at row 614 of the original frame. Only the two perforated sections change height. Repeat the complete pair of holes at row 172, adjusting the plain metal around them to fit between the fasteners. Keep the shelf, screws and vent strip proportional when registering a new frame. See the [rack prompt](assets/hardware/studio/PROMPTS.md#amp_rackpng) and [Harbor 40 preview](docs/hardware/amp-rack.jpg).

The mount table follows `AmpModel` order. Measure both visible chassis edges at 45% of the source height, the highest point of the handle or enclosure and the contact point of each foot. Normalize those measurements against the full source image. The visible chassis fills 95% of the opening between columns 107 and 1954. Allow 26 frame pixels above the handle before scaling. See [Rookwell 45](docs/hardware/rookwell-rack.jpg). All switches, dial targets and the separate Redvale plug use the same fitted panel rectangle. Each half of the image can contain one cable at the lower edge. At panel load, the renderer measures each cable centre on the last row and 11 pixels above it. It extends the final cross-section along a curve that follows the measured exit angle and becomes vertical at the stage edge. Northwick and Loxley retain matched powered and unpowered exposures and identical control coordinates. The rack stays out of Gear thumbnails.

## Noise-control devices

The original panels supplied the plugs and cables. The current enclosure and control layouts are registered by the Studio packer above.

The built-in imagegen tool produced the seven original RGBA plates. The art uses two shared geometry references for control registration. The stage shows right-angle plugs and vertical cables, and the browser and chain crop to the enclosure. JUCE draws the labels, knob layers, movable switches and lamp state. Blender was unavailable on the development host for this pass. [Manifest](assets/hardware/manifest.json) · [Prompt and asset mappings](docs/HARDWARE_ART_PROMPTS.md#noise-control-enclosures)
