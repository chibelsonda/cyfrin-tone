# Hardware asset pipeline

Blender 4.5 LTS generates the original hardware designs. Cycles renders transparent RGBA PNGs with an AgX view transform, physically based materials, weighted bevel normals and studio lights. The default CPU renderer requires no GPU. The CLI can select an available Cycles compute backend.

```sh
blender -b -t 8 --python-exit-code 1 --python tools/blender/generate_assets.py -- \
  --samples 48 --resolution 1440 --sources out/blender
python3 tools/blender/validate_assets.py
```

Ember and Vesper 50 use orthographic cameras aimed straight at their control faces. The generator saves an editable, assembled scene for each design. The assembled renders show the complete unit. Panel layers omit moving knobs so the runtime can draw the centered knob sprite with a live pointer. The same camera generates normalized knob, footswitch, and indicator coordinates in `assets/hardware/manifest.json`. JUCE uses the matching Ember and Vesper panel layers. The precision controls appear below the same active hardware.

Ember has right-angle plugs in its input and output jacks. Vesper 50 has a front instrument plug and a speaker lead from the rear. The plugs, strain reliefs and cable curves render into both layers. Ember's wider camera frame accommodates its cables at the same vertical scale. The cables represent the physical connections visually.

Use `--only drive amp --output out/previews` for focused iterations. `microphone.png` and its scene are available as original hardware artwork. Microphone positioning requires a validated acoustic implementation.

[Blender background CLI documentation](https://docs.blender.org/manual/en/4.5/advanced/command_line/arguments.html)
