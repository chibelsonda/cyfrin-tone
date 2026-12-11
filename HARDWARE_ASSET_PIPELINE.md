# Hardware asset pipeline

Blender 4.5 LTS generates the original hardware designs. Cycles renders transparent RGBA PNGs with an AgX view transform, physically based materials, weighted bevel normals and studio lights. The default CPU renderer requires no GPU. The CLI can select an available Cycles compute backend.

```sh
blender -b -t 8 --python-exit-code 1 --python tools/blender/generate_assets.py -- \
  --samples 48 --resolution 1440 --sources out/blender
python3 tools/blender/validate_assets.py
```

All 41 pedals and the nine circuit amp heads use orthographic cameras aimed straight at their control faces. The generator saves an editable, assembled scene for each design. The assembled renders show the complete unit. Panel layers omit the moving knobs and fader caps so JUCE can draw them at their current positions. The amp panel PNGs retain the bare control shafts, toggle mounting collars, labels, and jack hardware. JUCE overlays separate metal-lever renders for both switch positions. The same camera generates normalized control, footswitch, and indicator coordinates in `assets/hardware/manifest.json`. Vertical fader entries add the normalized travel distance. Cinder’s treadle entry adds its projected height and the Blender render that JUCE animates as the position changes. The precision controls appear below the active hardware.

Each pedal has right-angle plugs in its input and output jacks with thick jackets that run vertically below the strain reliefs. Both render layers include these connections. Each amp has a front instrument plug and a rear speaker lead. Vesper’s controls sit below its grille, Harbor’s form two straight rows beside the grille, Sterling’s sit above it, and Fieldnote’s run across the centre. Ironwake uses two rows on a recessed steel face with an upper ventilation grille and anodized rails. Crownline uses a single nickel strip above twin cloth vents and a centred badge. Rookwell places one row of controls below a copper-framed louvered grille, with its Power toggle and instrument jack on the left. Northwick uses two rows on a left-hand control panel beside a visible valve bay. Loxley places a single oxblood control strip above four valves behind copper-framed mesh.

The right-hand Gear browser uses cable-free amp and pedal thumbnails rendered from the same scenes. The cabinet uses its standard render. Use `--thumbnails-only` to regenerate the thumbnail PNGs independently.

Use `--only drive amp --output out/previews` for focused iterations. `microphone.png` and its scene are available as original hardware artwork. Microphone positioning requires a validated acoustic implementation.

[Blender background CLI documentation](https://docs.blender.org/manual/en/4.5/advanced/command_line/arguments.html)

## Studio backdrop

The built-in image generation tool produced `assets/hardware/studio_stage.png` for the device and cabinet stages. Native controls and the separate amp panel images sit over the photograph. Northwick and Loxley use a second Cycles pass of the same geometry with the heaters and local valve lights enabled. Both passes share control coordinates. The manifest selects the brass rotary sprite and the editor draws its position marker.

```text
Generate an original wide 2.5:1 photographic background plate for Cyfrin Tone's guitar amplifier hardware stage. Straight-on eye-level view into an empty, dim recording studio alcove. A dark worn walnut equipment shelf starts at 78% of image height and spans the width below; show its shallow matte top and a slightly worn front lip near the bottom. Behind it, very soft-focused charcoal and umber acoustic treatment with broad vertical shadows and faint wood detail. A low amber tungsten key from upper left and a muted reflected glow near the shelf edge; the center stays dark and uncluttered so a separately composited amplifier is the subject. Natural studio photography, realistic wood grain, rich dark blacks with detail, subtle lens falloff, restrained warm contrast. Empty backdrop only, no equipment, people, typography, logos, borders, controls, lighting fixtures, bright dots, or decorative graphics. Landscape composition.
```
