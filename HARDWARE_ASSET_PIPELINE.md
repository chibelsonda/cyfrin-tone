# Hardware asset pipeline

Blender 4.5 LTS generates the original hardware designs. Cycles renders transparent RGBA PNGs with an AgX view transform, physically based materials, weighted bevel normals and studio lights. The default CPU renderer requires no GPU. The CLI can select an available Cycles compute backend.

```sh
blender -b -t 8 --python-exit-code 1 --python tools/blender/generate_assets.py -- \
  --samples 48 --resolution 1440 --sources out/blender
python3 tools/blender/validate_assets.py
```

All 41 pedals and Vesper 50 use orthographic cameras aimed straight at their control faces. The generator saves an editable, assembled scene for each design. The assembled renders show the complete unit. Panel layers omit the moving knobs and fader caps so JUCE can draw them at their current positions. The same camera generates normalized control, footswitch, and indicator coordinates in `assets/hardware/manifest.json`. Vertical fader entries add the normalized travel distance. Cinder’s treadle entry adds its projected height and the Blender render that JUCE animates as the position changes. The precision controls appear below the active hardware.

Each pedal has right-angle plugs in its input and output jacks with thick jackets that run vertically below the strain reliefs. Both render layers include these connections. Vesper 50 has a front instrument plug and a speaker lead from the rear.

The right-hand Gear browser uses cable-free amp and pedal thumbnails rendered from the same scenes. The cabinet uses its standard render. Use `--thumbnails-only` to regenerate the thumbnail PNGs independently.

Use `--only drive amp --output out/previews` for focused iterations. `microphone.png` and its scene are available as original hardware artwork. Microphone positioning requires a validated acoustic implementation.

[Blender background CLI documentation](https://docs.blender.org/manual/en/4.5/advanced/command_line/arguments.html)
