# Hardware asset pipeline

The built-in image generator produces the front-facing amp, cabinet, and pedal enclosures. The source references establish each model's shape and control layout. Amp heads retain individual designs and instrument leads. Pedal stages retain right-angle plugs with thick vertical cable runs. Gear and the signal chain use cable-free previews. [Generation prompts](docs/HARDWARE_ART_PROMPTS.md)

## Register photographic bodies

- Reuse an existing photographic shell or use the image generator for a new enclosure. Liftline uses the compact photographic shell and gets its own lettering and control layout from the editor.
- Keep the front face square to the camera and leave transparent space around the body. Use materials and lighting consistent with the rest of the studio.
- Center the product name and subtitle as a single typographic block within the usable face of its nameplate. Compare the space above and below the visible letters at full size. Inspect all related stage and thumbnail variants for spacing and legibility.
- Place the outer ink edges of OUT and IN at matching insets inside the photographed faceplate and center the letters on the jack line. On treadle pedals, use the fixed strips beside the rocker so the labels remain visible through its travel. Check the labels against the actual panel edges in the stage and preview.
- Use `assets/hardware/manifest.json` to register control centers, the footswitch, the indicator, and fader travel. Leave knob caps, amp switch levers, fader caps, and treadles out of stage plates so the native controls can draw and animate them.
- The compact, standard, and wide rotary pedals reuse three photographed shells. The native editor draws the model lettering, control legends, setting labels, and scale ticks from the catalog and manifest. Dedicated panels cover Ember, Stonewall, the two equalizers, and the three treadle pedals. The editor draws jack labels for both shared and dedicated photos, and draws Switchyard's right-angle plugs and straight cables on the stage. [Pedal artwork](src/ui/hardware/PedalArtwork.cpp) · [Switchyard prompt](docs/HARDWARE_ART_PROMPTS.md#switchyard-expression-pitch)
- Native pedal previews crop the photo at the body and use static control sprites. Amp previews use an edited photo of each assembled head. Cabinet previews use their body photo.

Blender 4.5 LTS still provides knob, lever, treadle, and microphone layers. The generator preserves manifest entries marked `imagegen` and skips their files. A distinct output directory can be used to render older reference scenes. The validator checks image dimensions, control registration metadata, and the Crossbeam overlay aspect ratio.

Each registered control uses a parameter ID from the portable parameter table. Its normalized anchor is relative to the stage image, with the origin at the upper left. The native editor maps the anchor to the image's fitted bounds so the control moves with the art when the window resizes. Keep stage and preview assets separate when a preview crops away cables. Register new image resources in the desktop CMake image list. [Native anchor mapping](src/ui/hardware/HardwareStage.cpp) · [Asset validator](tools/blender/validate_assets.py)

For a mounted knob, `sprite` selects the cap texture while the native slider draws the position marker. An amplifier can also define an `input_connection` sprite for the Studio stage. Its `width` is a fraction of the fitted panel width. The normalized `plugX` and `plugY` coordinates identify the plug centre within the sprite and align it to the panel's `input_legend` anchor.

An amp panel with native legends can set `numbered_dials` to draw 0–10 labels and tick marks around its mounted knobs. The scale follows each slider's rotary travel. The Parameters view continues to display the stored values in their original units.

A stage panel can define a `toggle_collar` RGBA sprite centered on the switch pivot. A mounted toggle opts into the artwork with `lever_tip` set to `black` or `nickel`. Studio draws the lever in its current position around the fixed collar.

```sh
blender -b -t 8 --python-exit-code 1 --python tools/blender/generate_assets.py -- \
  --samples 48 --resolution 1440 --sources out/blender
python3 tools/blender/validate_assets.py
```

`coil_d1_crossbeam.png` and `coil_d1_on_axis_crossbeam.png` use Crossbeam’s camera and canvas. The transparent layers show the same Coil D1 microphone and stand at each modeled position. The manifest links each layer to its cabinet, and the validator checks their aspect ratio against the photographed cabinet. Only the Cabinet panel draws the layers.

`coil_d1_25cm_crossbeam.png` and `coil_d1_25cm_edge_crossbeam.png` use the same microphone geometry positioned 25 cm from the baffle. The edge overlay shifts the capsule and boom toward the outside of the upper-left cone.

The four Coil D1 manifest entries also include a normalized `capsule` anchor projected by the same camera as the overlay. The Cabinet panel uses it to place the drag handle and find the nearest lateral position at the current distance.

`weft_r1_crossbeam.png` uses the same camera and shows the side-address ribbon, its stand, and its XLR lead at the modeled position.

`folio_c1_crossbeam.png` adds a side-address condenser layer on the same canvas, aimed at Crossbeam’s upper-right speaker.

`room_41_crossbeam.png` adds a spherical omnidirectional microphone, boom stand, and XLR cable. The camera and canvas match Crossbeam's, and the capsule models the position 1.10 m out from the baffle.

The editor reuses the rendered mic layers across the factory cabinets. The manifest locates each capsule in its source image, and the editor projects the modeled position onto each cabinet's speaker grid. Rendering and drag hit testing use the same projected capsule bounds.

[Blender background CLI documentation](https://docs.blender.org/manual/en/4.5/advanced/command_line/arguments.html)

## Stonewall enclosure

The built-in image generator produced Stonewall’s front-facing graphite enclosure. The stage layer includes the straight cables, footswitch, LED, and printed labels. The native editor draws the interactive knobs and LED state at the manifest coordinates. The cable-free assembly supplies the Gear and signal-chain previews. The Blender script preserves the `imagegen` manifest entry during a full render. [Stage layer](assets/hardware/limiter_panel.png) · [Cable-free assembly](assets/hardware/limiter.png)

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

The built-in image generation tool produced `assets/hardware/studio_stage.png` for the device and cabinet stages. Native controls and the separate amp panel images sit over the photograph. Northwick and Loxley use a second Cycles pass of the same geometry with the heaters and local valve lights enabled. Both passes share control coordinates. The manifest selects the brass rotary sprite and the editor draws its position marker.

```text
Generate an original wide 2.5:1 photographic background plate for Cyfrin Tone's guitar amplifier hardware stage. Straight-on eye-level view into an empty, dim recording studio alcove. A dark worn walnut equipment shelf starts at 78% of image height and spans the width below; show its shallow matte top and a slightly worn front lip near the bottom. Behind it, very soft-focused charcoal and umber acoustic treatment with broad vertical shadows and faint wood detail. A low amber tungsten key from upper left and a muted reflected glow near the shelf edge; the center stays dark and uncluttered so a separately composited amplifier is the subject. Natural studio photography, realistic wood grain, rich dark blacks with detail, subtle lens falloff, restrained warm contrast. Empty backdrop only, no equipment, people, typography, logos, borders, controls, lighting fixtures, bright dots, or decorative graphics. Landscape composition.
```

## Noise-control devices

The built-in imagegen tool produced seven front-on RGBA plates registered in the hardware manifest. The art uses two shared geometry references for control registration. The stage shows right-angle plugs and vertical cables, and the browser and chain crop to the enclosure. JUCE draws the labels, knob layers, movable switches and lamp state. Blender was unavailable on the development host for this pass. [Manifest](assets/hardware/manifest.json) · [Prompt and asset mappings](docs/HARDWARE_ART_PROMPTS.md#noise-control-enclosures)
