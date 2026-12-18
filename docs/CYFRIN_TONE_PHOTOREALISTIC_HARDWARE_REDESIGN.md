# CYFRIN TONE — PHOTOREALISTIC HARDWARE REDESIGN

For now, focus exclusively on improving the realism of all
hardware knobs and modernizing the physical appearance,
construction, materials and design variation of guitar
effects pedals.

Act as a senior industrial designer, photorealistic hardware
artist, professional audio software UI/UX designer and
C++20/JUCE graphics engineer.

The objective is to make every hardware component look like
an actual physical product photographed in a professional
recording studio.

Aim for visual quality comparable to premium commercial
guitar effects software such as Neural DSP, AmpliTube
and Guitar Rig.

Maintain an original Cyfrin Tone product identity.

## 1. IMPORTANT — DO NOT USE BLENDER

Do not use Blender for this implementation.

Previous Blender-generated hardware assets have not achieved
the desired level of photorealism.

Replace the existing Blender-dependent visual generation
workflow with a high-quality image-based hardware system.

Prioritize:

- Photorealistic AI-generated hardware assets.
- High-resolution product photography.
- Appropriately licensed photographic textures.
- Transparent PNG or lossless WebP assets.
- Layered image compositing.
- High-quality rotary knob filmstrips.
- Photographic material references.
- Native JUCE image rendering.
- Hardware-specific graphical assets.

Do not introduce another procedural 3D rendering pipeline
as a substitute for Blender.

Avoid relying primarily on:

- Flat vector illustrations.
- Simple procedural gradients.
- Basic geometric drawings.
- Artificial metallic effects.
- Generic circular knob graphics.
- Repeated enclosure templates.

Use native JUCE drawing for dynamic indicators, text,
interaction and supporting graphical elements where appropriate.

The primary hardware surfaces should come from convincing,
high-quality photographic-style assets.

## 2. Inspect the existing implementation

Before making changes:

- Read AGENTS.md.
- Read IMPLEMENTATION_GUIDE.md.
- Inspect existing hardware assets.
- Inspect JUCE rendering components.
- Inspect existing knob rendering.
- Inspect hardware asset manifests.
- Inspect pedal control mappings.
- Inspect equipment thumbnails.
- Inspect signal-chain thumbnails.
- Inspect actual application screenshots.

Identify which hardware components currently appear
artificial, repetitive, flat or unrealistic.

Preserve the existing application architecture, audio engine,
DSP functionality and overall workspace layout.

## 3. Photorealistic asset generation

Use available image generation tools to create original,
professional product photography-style hardware assets.

Generate assets with:

- Realistic physical construction.
- High-resolution surface details.
- Accurate material reflections.
- Natural photographic lighting.
- Physically convincing shadows.
- Realistic manufacturing details.
- Consistent camera perspective.
- Sharp edges and clean silhouettes.
- Transparent backgrounds where required.

Use a consistent front-facing camera orientation suitable
for interactive audio software.

Avoid excessive perspective distortion.

Maintain lighting consistency with the existing warm,
dark recording studio environment.

Generate individual hardware components separately when
required for interaction.

Use genuine image-generation tools when available.

Do not create simplistic procedural illustrations and
describe them as photorealistic assets.

If suitable image generation tools are unavailable,
document the limitation, prepare the asset integration
architecture and provide exact asset generation specifications.

Do not silently fall back to Blender.

## 4. Hardware knobs — Highest priority

Completely redesign the existing hardware knobs.

The current knobs appear too flat, uniform and digitally drawn.

Make them look like real physical knobs photographed
on premium guitar equipment.

Include realistic visual details such as:

- Three-dimensional cylindrical thickness.
- Knurled metal edges.
- Rubberized grip patterns.
- Machined aluminum caps.
- Brushed metallic surfaces.
- Injection-molded plastic materials.
- Subtle surface imperfections.
- Physical indicator grooves.
- Engraved markings.
- Realistic edge highlights.
- Contact shadows.
- Ambient occlusion.
- Mounting collars.
- Recessed mounting areas.
- Fine material texture.
- Accurate light reflections.

The controls must appear physically mounted on the
pedal or amplifier surface.

Avoid flat gray circles with simple gradients.

## 5. Multiple photorealistic knob families

Create a reusable collection of visually distinct knob assets.

Include:

1. Black knurled aluminum knob.
2. Silver machined aluminum knob.
3. Vintage cream chicken-head knob.
4. Vintage black skirted amplifier knob.
5. Rubberized precision grip knob.
6. Brushed metal cap with black cylindrical body.
7. Boutique ivory cylindrical knob.
8. Industrial dark metal knob.
9. Transparent acrylic knob.
10. Miniature precision knob.
11. Classic amplifier pointer knob.
12. Modern recessed indicator knob.

Each family must have distinguishable:

- Physical construction.
- Diameter.
- Height.
- Surface material.
- Grip texture.
- Indicator design.
- Edge construction.
- Lighting response.

Assign knob families intentionally according to the
hardware's character and function.

Avoid using identical knobs across the entire collection.

## 6. Layered rotary knob rendering

Implement a high-quality image-based rotary control system.

Separate the graphical layers where appropriate:

- Stationary mounting surface.
- Stationary contact shadow.
- Physical knob body.
- Rotating indicator.
- Rotating physical grip details where applicable.
- Stationary environmental reflections.
- Printed scale markings.
- Dynamic value indicators.

Support high-quality photographic knob filmstrips
where available.

For realistic asymmetric knobs, use appropriately prepared
rotation frames.

For rotationally symmetric knobs, use layered image
compositing where it produces convincing results.

Do not rotate the entire knob photograph if this causes
the lighting and contact shadows to rotate unnaturally.

Avoid independently generating inconsistent AI images for
every rotation frame.

Ensure stable geometry, materials and lighting throughout
the rotation range.

Preserve all existing interactions:

- Mouse dragging.
- Mouse wheel.
- Fine adjustment.
- Double-click reset.
- Numerical input.
- Keyboard controls.
- MIDI assignments.
- DAW automation.
- Preset synchronization.

Ensure accurate rotation centers and smooth interpolation.

## 7. Modern pedal enclosure redesign

Redesign all existing pedal bodies using high-resolution
photorealistic product imagery.

The current hardware collection contains too many pedals
using similar rectangular bodies, faceplates, knob layouts
and footswitch positions.

Introduce meaningful industrial design variation.

Create distinct enclosure families including:

- Compact miniature stompboxes.
- Standard boutique pedals.
- Wide horizontal pedals.
- Tall industrial pedals.
- Rounded die-cast enclosures.
- Modern beveled enclosures.
- Recessed control panels.
- Full-body painted enclosures.
- Two-piece metal construction.
- Angled control surfaces.
- Vintage-inspired enclosures.
- Premium digital effects pedals.
- Dual-footswitch enclosures where supported.

Vary the following:

- Body proportions.
- Physical silhouette.
- Corner radius.
- Bevel thickness.
- Enclosure depth.
- Faceplate construction.
- Screw placement.
- Knob arrangement.
- Knob diameter.
- Footswitch construction.
- LED position.
- Jack placement.
- Branding.
- Typography.
- Surface materials.
- Decorative graphics.

Do not achieve variation solely through different colors,
labels or parameter counts.

Each pedal must have a recognizable physical identity,
even when viewed as a small thumbnail.

## 8. Photorealistic materials

Use convincing photographic representations of:

- Powder-coated aluminum.
- Brushed aluminum.
- Anodized aluminum.
- Matte painted metal.
- Satin metallic paint.
- Polished stainless steel.
- Hammered metal.
- Textured die-cast metal.
- Vintage enamel paint.
- Rubberized surfaces.
- Machined metal.
- High-quality molded plastic.

Include subtle manufacturing details such as:

- Metallic grain.
- Directional brushing.
- Fine paint texture.
- Micro-scratches.
- Natural edge reflections.
- Slight surface imperfections.

Keep equipment visually premium and well maintained.

Avoid excessive scratches, dirt, rust and exaggerated wear.

## 9. Individual pedal design identities

Research real professional guitar pedal industrial designs
for visual inspiration.

Study the design diversity found in equipment from:

- BOSS
- Strymon
- Walrus Audio
- EarthQuaker Devices
- MXR
- Keeley
- JHS
- Eventide
- TC Electronic
- Wampler
- Electro-Harmonix
- Darkglass

Create original hardware designs without copying proprietary
artwork, branding or exact commercial product designs.

Use the following initial design directions.

### Hush — Noise Gate

- Compact matte graphite enclosure.
- Industrial micro-texture.
- Small knurled aluminum knobs.
- Minimalist construction.

### Relay — Noise Gate

- Modern industrial metal enclosure.
- Brushed aluminum controls.
- Recessed LED.
- Distinctive technical markings.

### Redvale Drive II — Overdrive/Distortion

- Boutique performance-oriented enclosure.
- Rich metallic paint.
- Bold physical knobs.
- Distinctive screen-printed graphics.
- Strong visual identity.

### Silverline — Reverb

- Premium satin aluminum enclosure.
- Elegant machined metal controls.
- Refined typography.
- Organized parameter groups.
- Professional studio-grade appearance.

### Ridgeline — Graphic Equalizer

- Wide professional metal enclosure.
- Photorealistic slider caps.
- Recessed slider tracks.
- Engraved frequency markings.
- Precision control scales.

### Undertow, Waypoint, Breakwater and Moonwake

Develop individual industrial design identities.

Avoid repeated blue rectangular enclosures with nearly
identical faceplates.

### Starfall, Daymark, Atrium, Stillroom and Twangline

Give each model a distinctive combination of enclosure
geometry, materials, controls and graphics.

Inspect the actual effect functionality before finalizing
each design.

Apply the same quality standards to every registered pedal.

## 10. Interactive hardware asset composition

Do not use a single flattened image containing all controls.

Generate clean enclosure assets without baked-in interactive
controls wherever practical.

Each device should support separate graphical components:

- Enclosure.
- Faceplate.
- Knobs.
- Footswitches.
- LEDs.
- Toggle switches.
- Sliders.
- Jacks.
- Cables.
- Shadows.
- Parameter labels.
- Dynamic indicators.

Static screws and purely decorative details may be included
in the enclosure image.

Correct any AI-generated text artifacts.

Prefer rendering accurate branding, parameter labels and
scale markings through controlled typography layers.

Ensure interactive components align perfectly with their
corresponding mounting positions.

## 11. Photorealistic footswitches

Improve the physical appearance of stomp switches.

Use realistic photographic assets featuring:

- Polished stainless steel.
- Hexagonal mounting nuts.
- Washers.
- Cylindrical switch shafts.
- Rounded metal caps.
- Natural reflections.
- Contact shadows.
- Realistic switch height.

Support subtle mechanical press animation.

Every footswitch must remain connected to its corresponding
actual effect behavior.

## 12. LEDs, jacks and cables

Improve hardware detailing with:

- Photorealistic LED lenses.
- Recessed LED mounting.
- Natural internal illumination.
- Subtle light spill.
- Chrome jack connectors.
- Threaded metal sockets.
- Physical mounting washers.
- Rubber cable insulation.
- Realistic strain relief.
- Natural cable curvature.
- Contact shadows.

Avoid excessive neon glow.

Update jack anchor coordinates to match each redesigned
pedal enclosure.

Ensure no disconnected or floating cables.

## 13. Asset organization

Use a reusable image-based asset library following the
existing project structure.

Suggested organization:

assets/
  hardware/
    knobs/
      aluminum-black/
      aluminum-silver/
      vintage-cream/
      vintage-skirted/
      rubber-grip/
      boutique-ivory/
    pedals/
      hush/
      relay/
      redvale-drive-ii/
      silverline/
      ridgeline/
    footswitches/
    leds/
    jacks/
    cables/
    sliders/
    textures/
    manifests/

Each hardware manifest should define appropriate:

- Asset references.
- Normalized control coordinates.
- Knob family.
- Knob dimensions.
- Rotation center.
- Rotation range.
- Parameter identifier.
- Hit area.
- LED position.
- Footswitch position.
- Jack anchors.
- Display scale.
- Layer order.

Reuse shared components without making all hardware
look identical.

Use appropriate asset licensing and record asset provenance.

## 14. Consistency throughout the application

Every redesigned pedal must use matching assets in:

- Main hardware editor.
- Equipment browser.
- Signal chain.
- Preset previews.
- Equipment selection dialogs.

Generate all thumbnails from the authoritative hardware
composition.

Do not maintain unrelated images for different views of
the same hardware model.

Regenerate outdated thumbnails.

Invalidate stale graphics caches.

Verify that each selected device matches its corresponding
signal-chain image.

## 15. Performance and rendering optimization

Preserve excellent real-time audio performance.

- No image loading inside the audio callback.
- No texture decoding inside the audio callback.
- No rendering operations inside the audio callback.
- Cache reusable image assets.
- Avoid repeated image decoding.
- Use appropriately sized thumbnail assets.
- Support high-DPI displays.
- Avoid excessive memory consumption.
- Repaint only affected graphical regions where practical.
- Maintain smooth knob interaction.

Generate high-resolution master assets and optimized
runtime variants.

Measure actual rendering performance and memory usage.

## 16. Strict development boundaries

Focus exclusively on visual hardware improvements.

Do not modify:

- DSP algorithms.
- Amplifier sound.
- Effect processing.
- Factory preset values.
- Audio signal routing.
- Multitrack recording.
- Parameter identifiers.
- MIDI assignments.
- DAW automation compatibility.
- Overall workspace layout.

Preserve the current studio background and application theme.

Do not introduce Blender or require Blender installation.

Do not remove existing source assets until their replacements
are verified.

Follow AGENTS.md, existing coding conventions, SOLID, DRY,
KISS, YAGNI, RAII and Doxygen documentation standards.

## 17. Visual quality validation

Compile and launch the native application.

Capture actual screenshots of every redesigned hardware model.

Generate a contact sheet showing every pedal side by side.

Inspect the complete collection for:

- Photorealism.
- Physical depth.
- Material authenticity.
- Repeated hardware geometry.
- Repeated faceplate designs.
- Unrealistic knobs.
- Incorrect shadows.
- Inconsistent lighting.
- Incorrect rotation behavior.
- Floating controls.
- Misaligned graphical components.
- Unreadable labels.
- Incorrect thumbnails.
- Clipped graphics.

Test multiple window sizes and display scaling levels.

Compare original and redesigned hardware screenshots.

Fix confirmed visual issues and inspect the output again.

Do not claim photorealistic quality without reviewing
the actual rendered results.

## 18. Definition of done

The implementation is complete when:

- Knobs look like genuine physical rotary controls.
- Pedals look like professionally manufactured equipment.
- Hardware materials appear authentic.
- Every pedal has a recognizable design identity.
- Pedal bodies have meaningful physical variation.
- Interactive controls remain fully functional.
- Lighting and shadows remain consistent.
- Signal-chain thumbnails match actual hardware.
- Existing audio functionality remains unchanged.
- Native application compilation succeeds where supported.
- Actual application screenshots have been inspected.
- No Blender dependency is required for the new assets.
- Remaining asset and validation limitations are documented.

Do not stop after changing colors, gradients and shadows.

Do not substitute simplistic procedural graphics for
photorealistic assets.

Do not provide only recommendations or mockups.

Proceed with the actual implementation, asset integration,
visual verification and necessary corrections.

Prioritize photographic realism, physical authenticity,
industrial design diversity and professional visual quality.

Begin implementation now.