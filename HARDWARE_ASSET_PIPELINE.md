# Hardware asset pipeline

Blender 4.5 LTS generates the original hardware designs. Cycles renders transparent RGBA PNGs with an AgX view transform, physically based materials, weighted bevel normals and studio lights. The default CPU renderer requires no GPU. The CLI can select an available Cycles compute backend.

```sh
blender -b -t 8 --python-exit-code 1 --python tools/blender/generate_assets.py -- \
  --samples 48 --resolution 1440 --sources out/blender
python3 tools/blender/validate_assets.py
```

Sixty pedals and the fifteen circuit amp and preamp models use orthographic cameras aimed straight at their control faces. The generator saves an editable, assembled scene for each design. Bedrock uses a portrait, straight-on camera and eight individually modeled speaker cones. Bramble uses a straight-on camera with room for its handle, tweed enclosure, and single paper cone. Anvil uses a wide, straight-on camera that shows both drivers through its modeled wire grille. Windrow uses a portrait camera to frame its two stacked speakers and sage enclosure. Kindling's straight-on frame shows its navy enclosure, brass badge rail, and single speaker behind its grille. Lark's straight-on frame shows its ivory enclosure and single offset speaker behind the wire grille. Crossbeam uses a straight-on square frame for the two-by-two speaker array, wire grille, and tobacco covering. These cabinets fit entirely in the Cabinet panel. The assembled renders show the complete unit. Panel layers omit the moving knobs and fader caps so JUCE can draw them at their current positions. The amp panel PNGs retain the bare control shafts, toggle mounting collars, labels, and jack hardware. JUCE overlays separate metal-lever renders for both switch positions. The same camera generates normalized control, footswitch, and indicator coordinates in `assets/hardware/manifest.json`. Vertical fader entries add the normalized travel distance. Cinder and Headland have separate treadle renders. Each manifest entry supplies the projected height and artwork for JUCE to animate as the position changes. The precision controls appear below the active hardware.

Each pedal has right-angle plugs in its input and output jacks with thick jackets that run vertically below the strain reliefs. The Blender stage and assembled renders include these connections. The guitar and bass amp heads have a front instrument plug and a rear speaker lead. Alder has front instrument and line-out plugs. Vesper’s controls sit below its grille, Harbor’s form two straight rows beside the grille, Sterling’s sit above it, and Fieldnote’s run across the centre. Ironwake uses two rows on a recessed steel face with an upper ventilation grille and anodized rails. Crownline uses a single nickel strip above twin cloth vents and a centred badge. Rookwell places one row of controls below a copper-framed louvered grille, with its Power toggle and instrument jack on the left. Northwick uses two rows on a left-hand control panel beside a visible valve bay. Loxley places a single oxblood control strip above four valves behind copper-framed mesh. Juniper puts one row of controls on a champagne plate below an olive cloth grille and a walnut nameplate. Orison puts two rows on a centered titanium panel with angled bronze louvers on both sides. Strata uses a low graphite rack enclosure with front handles and a single control row below three vent banks. Marlow uses an ivory enclosure, two rows of brass knobs on a burgundy panel, and an offset cloth grille. Alder uses a single row on a brushed desktop enclosure with walnut end cheeks and input and line-out jacks on the front. Trestle places a brushed bronze control strip above a black ribbed grille and a centered badge.

The right-hand Gear browser uses cable-free amp and pedal thumbnails. The cabinet uses its standard render. Use `--thumbnails-only` to regenerate the thumbnail PNGs independently.

Use `--only drive amp --output out/previews` for focused iterations. `microphone.png` and its scene are available as original hardware artwork. Microphone positioning requires a validated acoustic implementation.

`coil_d1_crossbeam.png` and `coil_d1_on_axis_crossbeam.png` use Crossbeam’s camera and canvas. The transparent layers show the same Coil D1 microphone and stand at each modeled position. The manifest links each layer to its cabinet, and the validator checks that their dimensions agree. Only the Cabinet panel draws the layers.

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
