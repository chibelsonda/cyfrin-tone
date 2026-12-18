# CYFRIN TONE — HARDWARE VISUAL REALISM AND PEDAL REDESIGN

For now, focus exclusively on improving the visual realism
of the hardware knobs and modernizing the physical design,
materials, construction and visual variation of all existing
guitar effects pedals.

Act as a senior industrial designer, photorealistic 3D hardware
artist, Blender specialist, audio software UI/UX designer,
and C++20/JUCE graphics engineer.

The objective is to achieve premium, photorealistic hardware
visuals comparable in production quality to professional
commercial guitar effects software such as Neural DSP,
AmpliTube and Guitar Rig.

Maintain an original Cyfrin Tone product identity.

## 1. Inspect the current implementation

Before making changes:

- Read AGENTS.md.
- Read IMPLEMENTATION_GUIDE.md.
- Inspect the existing hardware rendering architecture.
- Inspect the Blender asset generation pipeline.
- Inspect JUCE LookAndFeel implementations.
- Inspect knob rendering and rotation mechanisms.
- Inspect hardware asset manifests.
- Inspect pedal enclosure generation.
- Inspect equipment browser thumbnails.
- Inspect signal-chain hardware thumbnails.
- Review actual application screenshots.

Identify visual weaknesses, repeated hardware designs,
unrealistic materials and rendering limitations.

Preserve the existing application layout and functionality.

## 2. Photorealistic hardware knobs — Highest priority

Completely polish the existing hardware knobs.

The current knobs appear too flat, generic and digitally drawn.

Make them look like real physical rotary controls mounted
on professional guitar pedals and amplifiers.

Implement realistic details including:

- Three-dimensional cylindrical construction.
- Visible knob thickness.
- Beveled and chamfered edges.
- Realistic cylindrical sidewalls.
- Fine knurling.
- Rubberized grip textures.
- Machined aluminum surfaces.
- Brushed metal caps.
- Injection-molded plastic materials.
- Realistic edge highlights.
- Subtle material imperfections.
- Ambient occlusion.
- Contact shadows.
- Realistic reflections.
- Recessed mounting areas where appropriate.
- Physical indicator lines.
- Engraved or printed position markers.
- Realistic mounting collars.
- High-quality anti-aliasing.

Knobs must visually appear attached to the hardware surface.

Avoid flat circular shapes with simple gradients and white
indicator lines drawn over them.

Avoid excessive gloss, artificial reflections and exaggerated
shadows.

Maintain consistent lighting with the existing studio environment.

## 3. Create multiple knob families

Do not use a single universal knob design for every device.

Create a reusable collection of distinct hardware knob designs.

Include at least the following families where appropriate:

1. Black knurled aluminum.
2. Silver machined aluminum.
3. Vintage cream chicken-head.
4. Vintage black skirted.
5. Rubberized precision grip.
6. Brushed metal cap with black body.
7. Boutique cream cylindrical.
8. Industrial dark metal.
9. Transparent acrylic.
10. Miniature precision control.
11. Classic amplifier pointer knob.
12. Modern recessed indicator knob.

Each knob family should have appropriate:

- Geometry.
- Diameter.
- Height.
- Material.
- Surface finish.
- Grip pattern.
- Indicator design.
- Edge construction.
- Lighting response.

Assign knob families according to the industrial design
and intended character of each hardware model.

Maintain consistent knob styling within each individual pedal.

Do not randomly mix unrelated knob designs simply to create
visual variation.

## 4. Realistic knob rotation

All knobs must remain fully interactive.

Preserve:

- Mouse dragging.
- Mouse wheel adjustment.
- Fine adjustment.
- Double-click reset.
- Numerical parameter entry.
- Keyboard controls.
- MIDI mapping.
- DAW automation.
- Preset synchronization.
- Parameter value updates.

Ensure rotation accurately represents the actual parameter value.

Use physically convincing rotation behavior.

Keep environmental lighting, contact shadows and stationary
reflections consistent during knob rotation.

Do not rotate an entire pre-rendered knob image if doing so
causes fixed lighting and shadows to rotate unnaturally.

Use suitable techniques such as:

- Layered knob rendering.
- Pre-rendered rotation frames.
- Physically lit Blender filmstrips.
- Cached texture atlases.
- High-quality native JUCE rendering.

Select an approach based on measured visual quality,
memory usage and rendering performance.

Ensure smooth movement without visible jitter, wobbling,
pixelation or misaligned rotation centers.

## 5. Modernize pedal enclosure designs

Redesign the existing pedal bodies to look like professionally
manufactured physical guitar pedals.

The current collection contains too many pedals using nearly
identical enclosures with different colors and labels.

Introduce meaningful variation in physical construction.

Support designs such as:

- Compact miniature stompboxes.
- Standard boutique stompboxes.
- Wide horizontal pedals.
- Tall industrial pedals.
- Rounded die-cast enclosures.
- Beveled modern enclosures.
- Recessed faceplate designs.
- Full-body painted enclosures.
- Two-piece metal enclosures.
- Angled control panels.
- Vintage-inspired stompboxes.
- Premium digital multi-control pedals.
- Dual-footswitch enclosures where functionality supports them.

Vary the following between appropriate models:

- Enclosure proportions.
- Body silhouette.
- Corner radius.
- Edge bevel.
- Faceplate construction.
- Screw placement.
- Control layout.
- Knob size.
- Knob spacing.
- Footswitch design.
- LED placement.
- Input and output jack placement.
- Branding placement.
- Surface materials.
- Decorative graphic treatment.

Do not achieve variation solely through color changes.

Each pedal should be recognizable from its silhouette,
control arrangement and material identity.

## 6. Premium physical materials

Use physically based materials where supported by the existing
asset pipeline.

Include appropriate material variations:

- Powder-coated aluminum.
- Matte painted metal.
- Satin metallic paint.
- Brushed aluminum.
- Anodized aluminum.
- Polished stainless steel.
- Hammered metal.
- Textured die-cast metal.
- Vintage enamel paint.
- Rubberized surfaces.
- Machined metal.
- High-quality molded plastic.

Use subtle surface details including:

- Fine metallic grain.
- Directional brushing.
- Micro-scratches.
- Paint texture.
- Small manufacturing imperfections.
- Material roughness variation.
- Realistic edge reflections.

Keep hardware visually premium, professional and well maintained.

Avoid excessive scratches, dirt, rust and unnecessary wear.

## 7. Individual pedal design identities

Review every registered pedal and assign a deliberate
industrial design direction.

Suggested examples:

### Hush — Noise Gate

- Compact minimalist body.
- Matte graphite enclosure.
- Precision black knobs.
- Understated hardware detailing.

### Relay — Noise Gate

- Industrial enclosure.
- Machined metal controls.
- Modern technical markings.
- Distinct construction from Hush.

### Redvale Drive II — Overdrive/Distortion

- Boutique performance-oriented enclosure.
- Rich metallic paint.
- Bold physical knobs.
- Distinctive faceplate graphics.
- Strong visual identity.

### Silverline — Reverb

- Premium satin metal enclosure.
- Machined aluminum control caps.
- Refined typography.
- Carefully organized parameter groups.
- Elegant studio-quality appearance.

### Ridgeline — Graphic Equalizer

- Professional wide enclosure.
- Realistic slider caps.
- Recessed slider tracks.
- Printed frequency markings.
- Precision scale indicators.

### Undertow, Waypoint, Breakwater and Moonwake

Develop individual physical identities for these models.

Avoid the current repeated appearance of blue rectangular
enclosures with interchangeable faceplates.

### Starfall, Daymark, Atrium, Stillroom and Twangline

Give each model a distinctive and intentional combination
of geometry, materials, controls and graphics.

Inspect the actual function of every effect before deciding
its final industrial design.

Apply the same level of refinement to all remaining pedals.

## 8. Realistic footswitches

Improve the realism of physical stomp switches.

Include:

- Stainless steel construction.
- Realistic switch height.
- Metal mounting nuts.
- Washers.
- Cylindrical switch shafts.
- Rounded or beveled caps.
- Reflections and contact shadows.
- Subtle mechanical press animation.
- Appropriate active and bypass states.

Maintain accurate hit testing.

Ensure every functional footswitch controls the corresponding
actual effect behavior.

Do not add nonfunctional switches purely for decoration.

## 9. LEDs and illuminated controls

Improve indicator realism using:

- Recessed LED mounting.
- Transparent or translucent LED lenses.
- Realistic lens reflections.
- Subtle internal illumination.
- Restrained light spill.
- Physically convincing on/off states.

Avoid excessive glow and neon effects.

LED states must reflect actual DSP and bypass states.

## 10. Jacks, cables and physical detailing

Polish existing hardware connections.

Include:

- Realistic input and output sockets.
- Threaded metal connectors.
- Hexagonal mounting nuts.
- Jack washers.
- Rubber cable insulation.
- Realistic strain relief.
- Natural cable curvature.
- Contact shadows.
- Appropriate reflections.

Ensure cables connect correctly to each redesigned enclosure.

Update jack anchor coordinates whenever pedal geometry changes.

Prevent floating connectors, disconnected cables and clipping
through the enclosure.

## 11. Typography and faceplate graphics

Modernize pedal branding and parameter labeling.

Use:

- Professional industrial typography.
- Screen-printed parameter labels.
- Engraved markings where appropriate.
- Intentional control grouping.
- Appropriate spacing.
- Clear knob position scales.
- Legible effect names.
- Distinctive but restrained graphics.

Avoid using identical typography layouts on every pedal.

Maintain consistent Cyfrin Tone branding while allowing
individual models to have their own identity.

Prevent overlapping labels, controls, screws and connectors.

## 12. Blender asset generation

Use the existing Blender hardware-generation pipeline wherever
it provides the best visual quality.

Actually generate and render the hardware assets.

Use physically accurate materials, realistic geometry,
appropriate bevels, studio lighting and high-quality rendering.

Create reusable parametric hardware components for:

- Knobs.
- Enclosures.
- Footswitches.
- LEDs.
- Screws.
- Jacks.
- Washers.
- Toggle switches.
- Slider caps.

Maintain separate graphical layers for interactive components.

Generate transparent assets where required.

Do not bake interactive knob indicators, dynamic LEDs or
changing control states permanently into the static enclosure.

Preserve accurate normalized control coordinates, rotation
centers, hit areas and parameter mappings.

If Blender is unavailable, document the limitation and
continue with available native rendering improvements.

## 13. Consistency throughout the application

Every redesigned hardware model must use matching visuals in:

- Main hardware editor.
- Equipment browser.
- Signal chain.
- Preset previews.
- Equipment selection dialogs.
- Other existing hardware representations.

Use a single authoritative hardware identity and asset mapping
for each model.

Do not allow the selected pedal to display a different model
in the signal chain or equipment browser.

Regenerate all affected thumbnails.

Remove or invalidate stale generated asset caches.

## 14. Performance requirements

Preserve real-time audio performance.

- No image rendering inside the audio callback.
- No texture loading inside the audio callback.
- No Blender execution during normal audio processing.
- No unnecessary image decoding during repaint.
- Cache reusable graphical resources.
- Avoid excessive texture memory consumption.
- Repaint only affected UI regions where practical.
- Support high-DPI displays.
- Maintain smooth interactive control movement.

Measure rendering performance and memory usage.

Use appropriately sized assets for thumbnails and full-size
hardware editors.

## 15. Strict development boundaries

This iteration is focused exclusively on hardware visual quality.

Do not change:

- DSP algorithms.
- Amplifier sound.
- Existing effect processing.
- Preset parameter values.
- Audio routing.
- Recording functionality.
- Existing parameter identifiers.
- MIDI assignments.
- DAW automation compatibility.
- Application architecture unnecessarily.
- Overall application layout.

Preserve existing functionality.

Follow AGENTS.md, SOLID, DRY, KISS, YAGNI, RAII and existing
documentation standards.

## 16. Visual validation

Compile and launch the native application.

Capture and inspect actual application screenshots.

Verify every hardware model at:

- Full editor size.
- Equipment browser thumbnail size.
- Signal-chain thumbnail size.
- Different window sizes.
- High-DPI display scales.

Check for:

- Flat-looking knobs.
- Repeated pedal bodies.
- Unrealistic lighting.
- Incorrect knob rotation.
- Floating controls.
- Misaligned labels.
- Clipped graphics.
- Incorrect cable placement.
- Unreadable parameters.
- Incorrect equipment thumbnails.
- Excessive visual similarity between unrelated models.

Generate a contact sheet showing all redesigned pedals
side by side.

Review the entire collection for visual diversity.

Compare before-and-after screenshots.

Fix confirmed visual issues and render again.

## 17. Definition of done

The task is complete when:

- Hardware knobs look physically convincing.
- Knobs have realistic depth, materials and lighting.
- Pedal enclosures have meaningful design variation.
- Each pedal has a recognizable visual identity.
- Footswitches and connectors look realistic.
- All controls remain functional.
- Equipment thumbnails match the actual hardware.
- Existing audio processing remains unchanged.
- Native application compilation succeeds where supported.
- Actual screenshots have been inspected.
- Visual and performance limitations are documented.

Do not stop after changing colors, gradients or shadows.

Do not provide only design recommendations or mockups.

Implement the actual hardware improvements in the existing
C++20/JUCE application and asset generation pipeline.

Prioritize visual realism, physical authenticity and
professional industrial design over development speed.

Begin implementation now.