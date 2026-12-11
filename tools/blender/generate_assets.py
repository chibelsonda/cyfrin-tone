"""Render original Cyfrin Tone equipment with Blender 4.5 LTS."""
import argparse
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector
from bpy_extras.object_utils import world_to_camera_view

GEAR = {
    "amp": ("VESPER 50", "VALVE AMPLIFIER", (0.26, 0.15, 0.05), "amplifier"),
    "cabinet": ("FOUNDRY 4×12", "CLOSED BACK · 4 SPEAKER", (0.13, 0.07, 0.035), "cabinet"),
    "gate": ("HUSH", "NOISE GATE", (0.15, 0.21, 0.20), "pedal"),
    "compressor": ("RELAY", "STUDIO COMPRESSOR", (0.19, 0.23, 0.30), "pedal"),
    "drive": ("EMBER", "TUBE DISTORTION", (0.32, 0.085, 0.035), "pedal"),
    "equalizer": ("VECTOR", "PARAMETRIC EQUALIZER", (0.19, 0.19, 0.23), "pedal"),
    "delay": ("AFTERIMAGE", "STEREO DELAY", (0.088, 0.19, 0.27), "pedal"),
    "reverb": ("ATRIUM", "HALL REVERB", (0.21, 0.13, 0.27), "pedal"),
    "chorus": ("TIDELIGHT", "STEREO CHORUS", (0.062, 0.36, 0.31), "pedal"),
    "flanger": ("SLIPSTREAM", "STEREO FLANGER", (0.37, 0.070, 0.115), "pedal"),
    "phaser": ("SUNDRIFT", "FOUR-STAGE PHASER", (0.37, 0.31, 0.065), "pedal"),
    "tremolo": ("LUMENFALL", "STEREO TREMOLO", (0.095, 0.23, 0.48), "pedal"),
    "harmonic_tremolo": ("SPLITBEAM", "HARMONIC TREMOLO", (0.32, 0.45, 0.29), "pedal"),
    "vibrato": ("PARALLAX", "STEREO VIBRATO", (0.29, 0.091, 0.24), "pedal"),
    "rotary": ("TURNTIDE", "ROTARY SPEAKER", (0.40, 0.19, 0.065), "pedal"),
    "vibe": ("AUREOLE", "OPTICAL VIBE", (0.24, 0.13, 0.39), "pedal"),
    "auto_pan": ("MERIDIAN", "STEREO AUTO-PAN", (0.075, 0.30, 0.47), "pedal"),
    "bucket_brigade": ("DRIFTWOOD", "BUCKET-BRIGADE DELAY", (0.38, 0.22, 0.085), "pedal"),
    "tape_echo": ("WINDLASS", "STEREO TAPE ECHO", (0.30, 0.13, 0.105), "pedal"),
    "ping_pong": ("CROSSWIND", "PING-PONG DELAY", (0.074, 0.32, 0.17), "pedal"),
    "reverse_delay": ("UNDERTOW", "REVERSE DELAY", (0.13, 0.18, 0.31), "pedal"),
    "multi_tap": ("WAYPOINT", "MULTI-TAP DELAY", (0.35, 0.12, 0.18), "pedal"),
    "ducking_delay": ("BREAKWATER", "DUCKING DELAY", (0.11, 0.29, 0.33), "pedal"),
    "modulated_delay": ("MOONWAKE", "MODULATED DELAY", (0.29, 0.19, 0.40), "pedal"),
    "shimmer_delay": ("STARFALL", "SHIMMER DELAY", (0.41, 0.30, 0.13), "pedal"),
    "room_reverb": ("STILLROOM", "ROOM REVERB", (0.20, 0.31, 0.21), "pedal"),
    "plate_reverb": ("SILVERLINE", "PLATE REVERB", (0.23, 0.29, 0.42), "pedal"),
    "spring_reverb": ("TWANGLINE", "SPRING REVERB", (0.34, 0.23, 0.11), "pedal"),
    "chamber_reverb": ("GLASSHOUSE", "CHAMBER REVERB", (0.32, 0.16, 0.24), "pedal"),
    "cathedral_reverb": ("HIGHVAULT", "CATHEDRAL REVERB", (0.105, 0.17, 0.32), "pedal"),
    "ambient_reverb": ("NIGHTBLOOM", "AMBIENT REVERB", (0.072, 0.24, 0.16), "pedal"),
    "shimmer_reverb": ("PRISMVEIL", "SHIMMER REVERB", (0.27, 0.16, 0.41), "pedal"),
    "reverse_reverb": ("BACKWASH", "REVERSE REVERB", (0.35, 0.18, 0.14), "pedal"),
    "convolution_reverb": ("STONEFIELD", "CONVOLUTION REVERB", (0.25, 0.28, 0.16), "pedal"),
    "graphic_eq": ("TERRACE", "FIVE-BAND GRAPHIC EQ", (0.12, 0.27, 0.34), "pedal"),
    "ten_band_eq": ("RIDGELINE", "TEN-BAND GRAPHIC EQ", (0.32, 0.15, 0.30), "pedal"),
    "high_pass": ("AIRLOCK", "HIGH-PASS FILTER", (0.42, 0.28, 0.075), "pedal"),
    "low_pass": ("DUSK", "LOW-PASS FILTER", (0.12, 0.16, 0.34), "pedal"),
    "wah": ("CINDER", "WAH PEDAL", (0.24, 0.075, 0.038), "pedal"),
    "auto_wah": ("GLINT", "AUTO-WAH", (0.065, 0.30, 0.25), "pedal"),
    "envelope_filter": ("KESTREL", "ENVELOPE FILTER", (0.30, 0.13, 0.30), "pedal"),
    "resonant_filter": ("APERTURE", "RESONANT FILTER", (0.38, 0.095, 0.13), "pedal"),
    "acoustic_simulator": ("LARKSPUR", "ACOUSTIC SIMULATOR", (0.46, 0.28, 0.13), "pedal"),
    "microphone": ("ROOM 41", "VIRTUAL MICROPHONE", (0.15, 0.15, 0.17), "microphone"),
    "knob": ("", "", (0.11, 0.10, 0.10), "knob"),
}


PEDAL_CONTROLS = {
    "gate": [("gate_threshold", "THRESHOLD"), ("gate_release", "RELEASE")],
    "compressor": [("comp_threshold", "THRESHOLD"), ("comp_ratio", "RATIO"), ("comp_attack", "ATTACK"),
                   ("comp_release", "RELEASE"), ("comp_makeup", "MAKEUP")],
    "drive": [("drive_gain", "GAIN"), ("drive_tone", "TONE"), ("drive_level", "LEVEL")],
    "equalizer": [("eq_frequency", "FREQUENCY"), ("eq_gain", "GAIN"), ("eq_q", "Q")],
    "delay": [("delay_time", "TIME"), ("delay_feedback", "FEEDBACK"), ("delay_mix", "MIX")],
    "chorus": [("chorus_rate", "RATE"), ("chorus_depth", "DEPTH"),
               ("chorus_width", "WIDTH"), ("chorus_mix", "MIX")],
    "flanger": [("flanger_rate", "RATE"), ("flanger_depth", "DEPTH"), ("flanger_feedback", "FEEDBACK"),
                ("flanger_width", "WIDTH"), ("flanger_mix", "MIX")],
    "phaser": [("phaser_rate", "RATE"), ("phaser_depth", "DEPTH"), ("phaser_feedback", "FEEDBACK"),
               ("phaser_width", "WIDTH"), ("phaser_mix", "MIX")],
    "tremolo": [("tremolo_rate", "RATE"), ("tremolo_depth", "DEPTH"),
                ("tremolo_shape", "SHAPE"), ("tremolo_width", "WIDTH")],
    "harmonic_tremolo": [("harmonic_tremolo_rate", "RATE"), ("harmonic_tremolo_depth", "DEPTH"),
                         ("harmonic_tremolo_crossover", "CROSSOVER"), ("harmonic_tremolo_width", "WIDTH")],
    "vibrato": [("vibrato_rate", "RATE"), ("vibrato_depth", "DEPTH"), ("vibrato_width", "WIDTH")],
    "rotary": [("rotary_rate", "RATE"), ("rotary_depth", "DEPTH"),
               ("rotary_width", "WIDTH"), ("rotary_mix", "MIX")],
    "vibe": [("vibe_rate", "RATE"), ("vibe_depth", "DEPTH"), ("vibe_width", "WIDTH"), ("vibe_mode", "MODE")],
    "auto_pan": [("auto_pan_rate", "RATE"), ("auto_pan_depth", "DEPTH"), ("auto_pan_shape", "SHAPE")],
    "bucket_brigade": [("bbd_time", "TIME"), ("bbd_feedback", "FEEDBACK"),
                       ("bbd_modulation", "MOD"), ("bbd_mix", "MIX")],
    "tape_echo": [("tape_time", "TIME"), ("tape_feedback", "FEEDBACK"), ("tape_wow", "WOW"),
                  ("tape_flutter", "FLUTTER"), ("tape_drive", "DRIVE"), ("tape_mix", "MIX")],
    "ping_pong": [("ping_pong_time", "TIME"), ("ping_pong_feedback", "FEEDBACK"),
                  ("ping_pong_start", "START"), ("ping_pong_mix", "MIX")],
    "reverse_delay": [("reverse_time", "TIME"), ("reverse_feedback", "FEEDBACK"),
                       ("reverse_tone", "TONE"), ("reverse_mix", "MIX")],
    "multi_tap": [("multi_tap_time", "TIME"), ("multi_tap_feedback", "FEEDBACK"),
                  ("multi_tap_spread", "SPREAD"), ("multi_tap_mix", "MIX")],
    "ducking_delay": [("ducking_time", "TIME"), ("ducking_feedback", "FEEDBACK"), ("ducking_amount", "DUCK"),
                      ("ducking_release", "RELEASE"), ("ducking_mix", "MIX")],
    "modulated_delay": [("mod_delay_time", "TIME"), ("mod_delay_feedback", "FEEDBACK"), ("mod_delay_rate", "RATE"),
                        ("mod_delay_depth", "DEPTH"), ("mod_delay_mix", "MIX")],
    "shimmer_delay": [("shimmer_time", "TIME"), ("shimmer_feedback", "FEEDBACK"),
                      ("shimmer_amount", "SHIMMER"), ("shimmer_mix", "MIX")],
    "reverb": [("reverb_decay", "DECAY"), ("reverb_damping", "DAMPING"), ("reverb_mix", "MIX")],
    "room_reverb": [("room_pre_delay", "PRE DELAY"), ("room_decay", "DECAY"), ("room_size", "SIZE"),
                    ("room_damping", "DAMPING"), ("room_diffusion", "DIFFUSION"), ("room_modulation", "MOD"),
                    ("room_low_cut", "LOW CUT"), ("room_high_cut", "HIGH CUT"), ("room_width", "WIDTH"),
                    ("room_mix", "MIX")],
    "plate_reverb": [("plate_pre_delay", "PRE DELAY"), ("plate_decay", "DECAY"), ("plate_size", "SIZE"),
                     ("plate_damping", "DAMPING"), ("plate_diffusion", "DIFFUSION"), ("plate_modulation", "MOD"),
                     ("plate_low_cut", "LOW CUT"), ("plate_high_cut", "HIGH CUT"), ("plate_width", "WIDTH"),
                     ("plate_mix", "MIX")],
    "spring_reverb": [("spring_pre_delay", "PRE DELAY"), ("spring_decay", "DECAY"), ("spring_size", "SIZE"),
                      ("spring_damping", "DAMPING"), ("spring_diffusion", "DIFFUSION"), ("spring_modulation", "MOD"),
                      ("spring_low_cut", "LOW CUT"), ("spring_high_cut", "HIGH CUT"), ("spring_width", "WIDTH"),
                      ("spring_mix", "MIX")],
    "chamber_reverb": [("chamber_pre_delay", "PRE DELAY"), ("chamber_decay", "DECAY"), ("chamber_size", "SIZE"),
                       ("chamber_damping", "DAMPING"), ("chamber_diffusion", "DIFFUSION"), ("chamber_modulation", "MOD"),
                       ("chamber_low_cut", "LOW CUT"), ("chamber_high_cut", "HIGH CUT"), ("chamber_width", "WIDTH"),
                       ("chamber_mix", "MIX")],
    "cathedral_reverb": [("cathedral_pre_delay", "PRE DELAY"), ("cathedral_decay", "DECAY"), ("cathedral_size", "SIZE"),
                         ("cathedral_damping", "DAMPING"), ("cathedral_diffusion", "DIFFUSION"),
                         ("cathedral_modulation", "MOD"), ("cathedral_low_cut", "LOW CUT"),
                         ("cathedral_high_cut", "HIGH CUT"), ("cathedral_width", "WIDTH"), ("cathedral_mix", "MIX")],
    "ambient_reverb": [("ambient_pre_delay", "PRE DELAY"), ("ambient_decay", "DECAY"), ("ambient_size", "SIZE"),
                       ("ambient_damping", "DAMPING"), ("ambient_diffusion", "DIFFUSION"), ("ambient_modulation", "MOD"),
                       ("ambient_low_cut", "LOW CUT"), ("ambient_high_cut", "HIGH CUT"), ("ambient_width", "WIDTH"),
                       ("ambient_mix", "MIX")],
    "shimmer_reverb": [("shimmer_reverb_pre_delay", "PRE DELAY"), ("shimmer_reverb_decay", "DECAY"),
                       ("shimmer_reverb_size", "SIZE"), ("shimmer_reverb_damping", "DAMPING"),
                       ("shimmer_reverb_diffusion", "DIFFUSION"), ("shimmer_reverb_amount", "SHIMMER"),
                       ("shimmer_reverb_modulation", "MOD"), ("shimmer_reverb_low_cut", "LOW CUT"),
                       ("shimmer_reverb_high_cut", "HIGH CUT"), ("shimmer_reverb_width", "WIDTH"),
                       ("shimmer_reverb_mix", "MIX")],
    "reverse_reverb": [("reverse_reverb_pre_delay", "PRE DELAY"), ("reverse_reverb_decay", "DECAY"),
                       ("reverse_reverb_size", "SIZE"), ("reverse_reverb_damping", "DAMPING"),
                       ("reverse_reverb_diffusion", "DIFFUSION"), ("reverse_reverb_length", "LENGTH"),
                       ("reverse_reverb_modulation", "MOD"), ("reverse_reverb_low_cut", "LOW CUT"),
                       ("reverse_reverb_high_cut", "HIGH CUT"), ("reverse_reverb_width", "WIDTH"),
                       ("reverse_reverb_mix", "MIX")],
    "convolution_reverb": [("convolution_reverb_pre_delay", "PRE DELAY"), ("convolution_reverb_decay", "DECAY"),
                           ("convolution_reverb_size", "SIZE"), ("convolution_reverb_damping", "DAMPING"),
                           ("convolution_reverb_diffusion", "DIFFUSION"), ("convolution_reverb_modulation", "MOD"),
                           ("convolution_reverb_low_cut", "LOW CUT"), ("convolution_reverb_high_cut", "HIGH CUT"),
                           ("convolution_reverb_width", "WIDTH"), ("convolution_reverb_mix", "MIX")],
    "graphic_eq": [("graphic_eq_low", "100"), ("graphic_eq_low_mid", "250"), ("graphic_eq_mid", "630"),
                   ("graphic_eq_high_mid", "1.6k"), ("graphic_eq_high", "4k")],
    "ten_band_eq": [("ten_band_eq_31", "31"), ("ten_band_eq_62", "63"), ("ten_band_eq_125", "125"),
                   ("ten_band_eq_250", "250"), ("ten_band_eq_500", "500"), ("ten_band_eq_1k", "1k"),
                   ("ten_band_eq_2k", "2k"), ("ten_band_eq_4k", "4k"), ("ten_band_eq_8k", "8k"),
                   ("ten_band_eq_16k", "16k")],
    "high_pass": [("high_pass_cutoff", "CUTOFF"), ("high_pass_slope", "SLOPE")],
    "low_pass": [("low_pass_cutoff", "CUTOFF"), ("low_pass_slope", "SLOPE")],
    "auto_wah": [("auto_wah_sensitivity", "SENSE"), ("auto_wah_range", "RANGE"),
                 ("auto_wah_attack", "ATTACK"), ("auto_wah_release", "RELEASE")],
    "envelope_filter": [("envelope_filter_cutoff", "CUTOFF"), ("envelope_filter_resonance", "RES"),
                        ("envelope_filter_depth", "DEPTH"), ("envelope_filter_sensitivity", "SENSE"),
                        ("envelope_filter_attack", "ATTACK"), ("envelope_filter_release", "RELEASE"),
                        ("envelope_filter_mode", "MODE")],
    "resonant_filter": [("resonant_filter_frequency", "FREQ"), ("resonant_filter_resonance", "RES"),
                        ("resonant_filter_mix", "MIX"), ("resonant_filter_mode", "MODE")],
    "acoustic_simulator": [("acoustic_simulator_body", "BODY"), ("acoustic_simulator_air", "AIR"),
                           ("acoustic_simulator_mix", "MIX"), ("acoustic_simulator_voice", "VOICE")],
}
AMP_CONTROLS = [("amp_gain", "GAIN"), ("amp_bass", "BASS"), ("amp_middle", "MID"), ("amp_treble", "TREBLE"),
                ("amp_presence", "PRESENCE"), ("amp_sag", "SAG"), ("amp_master", "MASTER")]
SWITCH_IDS = {"gate": "gate_on", "compressor": "comp_on", "drive": "drive_on", "amp": "amp_on",
              "equalizer": "eq_on", "delay": "delay_on", "reverb": "reverb_on", "chorus": "chorus_on",
              "flanger": "flanger_on", "phaser": "phaser_on", "tremolo": "tremolo_on",
              "harmonic_tremolo": "harmonic_tremolo_on", "vibrato": "vibrato_on", "rotary": "rotary_on",
              "vibe": "vibe_on", "auto_pan": "auto_pan_on", "bucket_brigade": "bbd_on", "tape_echo": "tape_on",
              "ping_pong": "ping_pong_on", "reverse_delay": "reverse_on", "multi_tap": "multi_tap_on",
              "ducking_delay": "ducking_on", "modulated_delay": "mod_delay_on", "shimmer_delay": "shimmer_on",
              "room_reverb": "room_on", "plate_reverb": "plate_on", "spring_reverb": "spring_on",
              "chamber_reverb": "chamber_on", "cathedral_reverb": "cathedral_on", "ambient_reverb": "ambient_on",
              "shimmer_reverb": "shimmer_reverb_on", "reverse_reverb": "reverse_reverb_on",
              "convolution_reverb": "convolution_reverb_on", "graphic_eq": "graphic_eq_on",
              "ten_band_eq": "ten_band_eq_on", "high_pass": "high_pass_on", "low_pass": "low_pass_on", "wah": "wah_on",
              "auto_wah": "auto_wah_on", "envelope_filter": "envelope_filter_on",
              "resonant_filter": "resonant_filter_on", "acoustic_simulator": "acoustic_simulator_on"}
ROTARY_OPTIONS = {"vibe_mode": ("CHORUS", "VIBRATO"), "ping_pong_start": ("LEFT", "RIGHT"),
                  "high_pass_slope": ("12", "24"), "low_pass_slope": ("12", "24"),
                  "envelope_filter_mode": ("LP", "BP", "HP"),
                  "resonant_filter_mode": ("LP", "BP", "HP", "NT"),
                  "acoustic_simulator_voice": ("CONCERT", "JUMBO")}


def material(name, color, metal=0.0, roughness=0.4, grain=0, strength=0.12, weave=False, distance=0.023):
    result = bpy.data.materials.new(name)
    result.diffuse_color = (*color, 1)
    result.use_nodes = True
    nodes = result.node_tree.nodes
    links = result.node_tree.links
    base = nodes.get("Principled BSDF")
    base.inputs["Base Color"].default_value = (*color, 1)
    base.inputs["Metallic"].default_value = metal
    base.inputs["Roughness"].default_value = roughness
    if metal < 0.3:
        base.inputs["Coat Weight"].default_value = 0.17
        base.inputs["Coat Roughness"].default_value = 0.34
    if grain:
        coordinate = nodes.new("ShaderNodeTexCoord")
        noise = nodes.new("ShaderNodeTexNoise")
        links.new(coordinate.outputs["Object"], noise.inputs["Vector"])
        noise.inputs["Scale"].default_value = grain
        noise.inputs["Detail"].default_value = 2.5
        bump = nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = strength
        bump.inputs["Distance"].default_value = distance
        texture = noise.outputs["Fac"]
        if weave:
            axes = []
            for direction in ("X", "Z"):
                bands = nodes.new("ShaderNodeTexWave")
                bands.bands_direction = direction
                bands.inputs["Scale"].default_value = grain
                links.new(coordinate.outputs["Object"], bands.inputs["Vector"])
                axes.append(bands.outputs["Fac"])
            multiply = nodes.new("ShaderNodeMath")
            multiply.operation = "MULTIPLY"
            for index, layer in enumerate(axes):
                links.new(layer, multiply.inputs[index])
            texture = multiply.outputs[0]
        links.new(texture, bump.inputs["Height"])
        links.new(bump.outputs["Normal"], base.inputs["Normal"])
    return result


def bevel(obj, radius):
    if radius:
        modifier = obj.modifiers.new("Machined edges", "BEVEL")
        modifier.width = radius
        modifier.segments = 6
        modifier.harden_normals = True
        normals = obj.modifiers.new("Weighted normals", "WEIGHTED_NORMAL")
        normals.keep_sharp = True
    return obj


def box(name, position, size, surface, radius=0.04):
    bpy.ops.mesh.primitive_cube_add(size=1, location=position)
    obj = bpy.context.object
    obj.name = name
    obj.dimensions = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(surface)
    return bevel(obj, radius)


def cylinder(name, position, radius, depth, surface, segments=64, front=True):
    bpy.ops.mesh.primitive_cylinder_add(vertices=segments, radius=radius, depth=depth, location=position,
                                      rotation=(math.pi / 2, 0, 0) if front else (0, 0, 0))
    obj = bpy.context.object
    obj.name = name
    obj.data.materials.append(surface)
    for polygon in obj.data.polygons:
        polygon.use_smooth = len(polygon.vertices) == 4
    return bevel(obj, min(0.025, depth * 0.22))


def lettering(text, position, size, surface, align="CENTER"):
    curve = bpy.data.curves.new(text, "FONT")
    curve.body = text
    curve.align_x = align
    curve.size = size
    curve.space_character = 1.10
    curve.extrude = 0.0006
    curve.materials.append(surface)
    obj = bpy.data.objects.new(text, curve)
    bpy.context.collection.objects.link(obj)
    obj.location = position
    obj.rotation_euler = (math.pi / 2, 0, 0)
    return obj


def screw(position, metal, black, phase=0):
    x, y, z = position
    cylinder("Brushed screw head", (x, y, z), 0.050, 0.029, metal, 32)
    for angle in (phase, phase + math.pi / 2):
        slot = box("Recess detail", (x, y - 0.016, z), (0.060, 0.006, 0.009), black, 0.002)
        slot.rotation_euler.y = angle


def handle(z, width, metal, leather):
    for side in (-1, 1):
        box("Handle end plate", (side * width * 0.43, -0.02, z), (0.32, 0.28, 0.08), metal)
        box("Raised handle shoulder", (side * width * 0.37, -0.025, z + 0.105),
            (0.28, 0.20, 0.25), leather, 0.07)
    box("Leather handle", (0, -0.025, z + 0.21), (width * 0.82, 0.19, 0.17), leather, 0.07)


def ring(name, position, radius, thickness, surface):
    bpy.ops.mesh.primitive_torus_add(major_segments=72, minor_segments=18, location=position,
                                     rotation=(math.pi / 2, 0, 0),
                                     major_radius=radius, minor_radius=thickness)
    obj = bpy.context.object
    obj.name = name
    obj.data.materials.append(surface)
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
    return obj


def port(name, x, y, z, steel, rubber, axis=(0, -1, 0)):
    lug = cylinder(name + " hex nut", (x, y, z), 0.158, 0.100, steel, 6)
    insert = cylinder(name + " insulator", (x, y - 0.060, z), 0.108, 0.041, rubber)
    lip = ring(name + " contact lip", (x, y - 0.086, z), 0.071, 0.014, steel)
    bore = cylinder(name + " socket opening", (x, y - 0.086, z), 0.060, 0.003, rubber)
    center = Vector((x, y, z))
    direction = Vector(axis)
    if axis != (0, -1, 0):
        orientation = direction.to_track_quat("Z", "Y").to_euler()
        for part in (lug, insert, lip, bore):
            offset = y - part.location.y
            part.location = center + direction * offset
            part.rotation_euler = orientation
    return center + direction * 0.099


def cable_part(name, position, axis, radius, depth, surface):
    part = cylinder(name, position, radius, depth, surface, front=False)
    part.rotation_euler = axis.to_track_quat("Z", "Y").to_euler()
    part["audio_cable"] = True
    return part


def audio_cable(name, socket, axis, exit_direction, bends, scale, steel, rubber, jacket, *, jacket_radius=0.036):
    axis = Vector(axis).normalized()
    direction = Vector(exit_direction).normalized()
    socket = Vector(socket)
    shell = socket + axis * (0.18 * scale)
    cable_part(f"{name} · plug collar", socket + axis * (0.043 * scale), axis,
               0.109 * scale, 0.094 * scale, steel)
    cable_part(f"{name} · plug shell", shell, axis, 0.144 * scale, 0.208 * scale, rubber)
    cable_part(f"{name} · shell cap", shell + axis * (0.094 * scale), axis,
               0.137 * scale, 0.029 * scale, steel)

    boot = shell + direction * (0.19 * scale)
    cable_part(f"{name} · strain relief", boot, direction, 0.072 * scale, 0.153 * scale, rubber)
    for index, radius in enumerate((0.085, 0.078, 0.072)):
        cable_part(f"{name} · boot rib", boot + direction * ((index - 1) * 0.049 * scale),
                   direction, radius * scale, 0.021 * scale, rubber)
    tip = boot + direction * (0.068 * scale)

    curve = bpy.data.curves.new(f"{name} · jacket", "CURVE")
    curve.dimensions = "3D"
    curve.resolution_u = 24
    curve.bevel_depth = jacket_radius * scale
    curve.bevel_resolution = 5
    curve.materials.append(jacket)
    spline = curve.splines.new("BEZIER")
    points = [tip, tip + direction * (4.0 if not bends else 0.19 * scale)]
    points.extend(Vector(bend) for bend in bends)
    handle = "AUTO" if bends else "VECTOR"
    spline.bezier_points.add(len(points) - 1)
    for point, position in zip(spline.bezier_points, points):
        point.co = position
        point.handle_left_type = point.handle_right_type = handle
    lead = bpy.data.objects.new(curve.name, curve)
    lead["audio_cable"] = True
    bpy.context.collection.objects.link(lead)


def cable_jacket():
    return material("Graphite instrument cable jacket", (0.049, 0.041, 0.039), 0.0, 0.35, 89, 0.14,
                    distance=0.008)


def control_mount(label, parameter, x, z, face, radius, style):
    black, steel, cream, rubber, faceplate = style
    ring("Machined control bushing", (x, face - 0.018, z), radius * 0.81, radius * 0.045, steel)
    cylinder("Recess around control shaft", (x, face - 0.021, z), radius * 0.77, 0.015, rubber)
    options = ROTARY_OPTIONS.get(parameter)
    steps = [10 * index / (len(options) - 1) for index in range(len(options))] if options else range(11)
    for step in steps:
        angle = math.radians(-135 + step * 27)
        distance = radius * 1.23
        thickness = radius * (0.11 if step in (0, 5, 10) else 0.07)
        marker = box("Silkscreen graduation", (x + distance * math.sin(angle), face - 0.010,
                     z + distance * math.cos(angle)), (0.009, 0.004, thickness), cream, 0.002)
        marker.rotation_euler.y = angle
    lettering(label, (x, face - 0.012, z + radius * 1.60), radius * 0.30, cream)
    if options:
        for index, option in enumerate(options):
            offset = 0.62 * index / (len(options) - 1) - 0.31
            lettering(option, (x + offset, face - 0.012, z - 0.35), 0.070, cream)
    visible = []
    axis = Vector((x, face - radius * 0.60, z))
    depth = radius * 0.49
    visible.append(cylinder("Dial skirt", (x, face - 0.064, z), radius * 0.94, 0.073, black))
    visible.append(cylinder("Splined phenolic dial", (x, face - 0.097 - depth / 2, z), radius * 0.84, depth, rubber))
    visible.append(cylinder("Dial face", (x, face - 0.107 - depth, z), radius * 0.73, 0.023, faceplate))
    for index in range(32):
        step = index * 2 * math.pi / 32
        visible.append(cylinder("Moulded spline", (x + radius * 0.829 * math.cos(step), face - 0.095 - depth / 2,
                           z + radius * 0.829 * math.sin(step)), radius * 0.048, depth * 0.95, black, 8))
    angle = math.radians(-45)
    pointer = box("Dial locator inlay", (x + radius * 0.54 * math.sin(angle), face - 0.125 - depth,
                  z + radius * 0.54 * math.cos(angle)), (radius * 0.07, 0.008, radius * 0.28), cream, 0.005)
    pointer.rotation_euler.y = angle
    visible.append(pointer)
    return (parameter, label, axis, radius * 2.33, visible, None)


def fader_mount(label, parameter, x, face, black, steel, cream, rubber, width):
    z, travel = 2.47, 1.42
    scale = width / 0.58
    location = (x, face - 0.012, z)
    box("Slider guide surround", location, (0.18, 0.026, travel + 0.16), steel, 0.025)
    box("Recessed slider channel", (x, face - 0.028, z), (0.096, 0.014, travel + 0.10), black, 0.023)
    for step in range(-2, 3):
        height = z + step * travel / 4
        for side in (-1, 1):
            box("Gain graduation", (x + side * 0.176 * scale, face - 0.014, height),
                ((0.099 if step == 0 else 0.065) * scale, 0.008, 0.011), cream, 0.002)
    lettering(label, (x, face - 0.018, 3.38), 0.137, cream)
    cap = box("Textured slider cap", (x, face - 0.102, z), (0.42 * scale, 0.15, 0.18 * scale), rubber, 0.035)
    mark = box("Slider centre mark", (x, face - 0.182, z), (0.26 * scale, 0.015, 0.020), cream, 0.005)
    return (parameter, label, location, width, [cap, mark], travel)


def amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    box("Tolex shell", (0, 0.06, 1.54), (8.39, 1.68, 2.78), black, 0.15)
    box("Recessed front frame", (0, -0.79, 1.53), (7.99, 0.17, 2.43), rubber, 0.105)
    box("Brass perimeter", (0, -0.886, 1.55), (7.87, 0.08, 2.29), gold, 0.075)
    box("Woven grille", (0, -0.921, 2.05), (7.72, 0.076, 1.23), cloth, 0.066)
    box("Dark brushed faceplate", (0, -0.933, 0.925), (7.73, 0.093, 0.97), surface, 0.056)
    for x in (-3.72, 3.72):
        for z in (0.53, 2.56):
            screw((x, -0.988, z), steel, rubber, x + z)
    for x in (-3.58, 3.58):
        box("Isolating foot", (x, 0.05, 0.13), (0.48, 1.03, 0.2), rubber, 0.073)
    handle(2.99, 2.4, steel, black)
    for x in (-3.79, 3.79):
        box("Upper enclosure guard", (x, 0.0, 2.89), (0.64, 1.47, 0.19), rubber, 0.083)
    for x in (-3.56, 3.56):
        box("Corner reinforcement", (x, -0.887, 2.62), (0.39, 0.23, 0.26), rubber, 0.06)
    box("Enamel badge", (0, -0.972, 2.07), (2.70, 0.10, 0.66), rubber, 0.065)
    lettering(title, (0, -1.027, 2.065), 0.29, cream)
    lettering(subtitle, (0, -1.027, 1.905), 0.091, cream)
    lettering("CYFRIN", (-3.14, -0.987, 1.14), 0.099, cream)
    instrument = port("Instrument input", -3.16, -1.006, 0.78, steel, rubber)
    lettering("INPUT", (-3.16, -0.989, 0.53), 0.083, cream)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.93, 0, -0.37),
                [(-3.78, -1.33, 0.45), (-4.08, -1.40, 0.05), (-4.14, -1.39, -0.56)],
                1.25, steel, rubber, jacket)
    # The speaker jack faces back. Only the hanging lead appears on the front view.
    speaker = port("Rear speaker output", 3.74, 0.931, 0.69, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.67, 0, -0.74),
                [(4.13, 1.31, 0.23), (4.26, 1.07, -0.06), (4.32, 0.92, -0.55)],
                1.32, steel, rubber, jacket)
    lens = material("Amber glass", (0.20, 0.049, 0.012), 0.12, 0.21)
    ring("Power jewel holder", (3.27, -1.022, 0.91), 0.134, 0.032, gold)
    cylinder("Power jewel", (3.27, -1.028, 0.91), 0.101, 0.076, lens)
    lettering("ACTIVE", (3.27, -0.988, 1.14), 0.083, cream)
    controls = []
    for index, (parameter, label) in enumerate(AMP_CONTROLS):
        controls.append(control_mount(label, parameter, -2.43 + index * 0.79, 0.85, -0.985, 0.229,
                                      (black, gold, cream, rubber, steel)))
    return controls, None, (3.27, -1.073, 0.91, 0.16)


def cabinet(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    box("Enclosure", (0, 0, 1.43), (4.44, 1.37, 2.8), black, 0.15)
    box("Recessed baffle", (0, -0.69, 1.44), (4.08, 0.12, 2.43), rubber, 0.07)
    box("Woven front grille", (0, -0.775, 1.44), (3.97, 0.11, 2.33), cloth, 0.06)
    for x in (-2.03, 2.03):
        for z in (0.25, 2.6):
            box("Corner protector", (x, -0.57, z), (0.32, 0.48, 0.30), rubber, 0.06)
            screw((x, -0.823, z), steel, rubber)
    for x in (-1.69, 1.69):
        box("Rubber foot", (x, 0, 0.048), (0.42, 0.7, 0.15), rubber)
    handle(2.84, 1.63, steel, black)
    box("Logo badge", (0, -0.862, 2.12), (2.21, 0.11, 0.56), surface, 0.042)
    lettering(title, (0, -0.93, 2.10), 0.22, cream)
    lettering(subtitle, (0, -0.929, 1.97), 0.075, cream)


def pedal_connections(width, top, jack_z, black, steel, rubber, cream):
    jacket = cable_jacket()
    for name, side in (("Output", -1), ("Input", 1)):
        axis = (side, 0, 0)
        socket = port(f"{name} jack", side * (width / 2 + 0.02), 0.035, jack_z, steel, rubber, axis=axis)
        audio_cable(f"{name} patch cable", socket, axis, (0, 0, -1), (),
                    1.38, steel, rubber, jacket, jacket_radius=0.048)
    lettering("OUT", (-width / 2 + 0.29, -0.499, jack_z + 0.12), 0.071, cream)
    lettering("IN", (width / 2 - 0.27, -0.499, jack_z + 0.12), 0.071, cream)
    cylinder("Barrel jack nut", (0.58, -0.02, top), 0.142, 0.11, black, 48, front=False)
    cylinder("Barrel jack sleeve", (0.58, -0.02, top + 0.055), 0.092, 0.008, steel, 48, front=False)
    cylinder("Barrel jack recess", (0.58, -0.02, top + 0.060), 0.055, 0.006, rubber, 48, front=False)

def pedal_footswitch(asset_id, switch_z, led_x, led_z, steel, cream):
    halo = material("Brushed footswitch bezel", (0.28, 0.29, 0.31), 0.85, 0.26, 110, 0.08)
    switch = cylinder("Six-sided footswitch nut", (0, -0.542, switch_z), 0.237, 0.092, halo, 6)
    switch.rotation_euler.y = math.radians(15)
    ring("Compression washer", (0, -0.602, switch_z), 0.168, 0.023, steel)
    cylinder("Footswitch barrel", (0, -0.637, switch_z), 0.118, 0.095, halo)
    cylinder("Footswitch cap", (0, -0.700, switch_z), 0.162, 0.068, steel)
    ring("Cap lathe detail", (0, -0.733, switch_z), 0.123, 0.005, halo)
    ring("Indicator ferrule", (led_x, -0.517, led_z), 0.072, 0.016, steel)
    lens = material("Indicator lens", (0.11, 0.033, 0.011), 0.12, 0.20)
    cylinder("Amber indicator lens", (led_x, -0.531, led_z), 0.058, 0.042, lens)
    lettering("BYPASS", (0, -0.502, 0.42), 0.090, cream)
    return (SWITCH_IDS[asset_id], 0, -0.74, switch_z, 0.57), (led_x, -0.558, led_z, 0.103)



def wah_pedal(asset_id, title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    width, top = 2.84, 4.68
    box("Rubber isolation base", (0, 0.48, 2.40), (width - 0.045, 0.22, 4.51), rubber, 0.16)
    box("Cast treadle chassis", (0, 0.03, 2.415), (width, 0.96, 4.53), surface, 0.18)
    box("Lower switch deck", (0, -0.459, 0.75), (2.57, 0.065, 0.94), black, 0.10)
    box("Recessed rocker well", (0, -0.484, 2.78), (2.24, 0.063, 3.61), black, 0.17)
    for side in (-1, 1):
        box("Rocker support rail", (side * 1.055, -0.534, 2.77), (0.13, 0.19, 3.22), surface, 0.049)
        pivot = cylinder("Rocker pivot cap", (side * 1.084, -0.548, 2.79), 0.14, 0.073, steel, front=False)
        pivot.rotation_euler.y = math.pi / 2
        for z in (0.53, 4.39):
            screw((side * 1.15, -0.506, z), steel, black, z)

    pedal_connections(width, top, 3.52, black, steel, rubber, cream)
    switch, indicator = pedal_footswitch(asset_id, 0.84, 0.63, 0.84, steel, cream)

    treadle_z = 2.84
    treadle = [
        box("Cast rocker plate", (0, -0.658, treadle_z), (1.73, 0.24, 3.18), black, 0.13),
        box("Rubber tread pad", (0, -0.796, treadle_z), (1.59, 0.089, 3.02), rubber, 0.12),
        box("Brass badge", (0, -0.845, 2.80), (1.38, 0.024, 0.55), gold, 0.055),
        lettering(title, (0, -0.865, 2.88), 0.175, cream),
        lettering(subtitle, (0, -0.865, 2.67), 0.089, cream),
    ]
    for index in range(14):
        z = 1.50 + index * 0.206
        if abs(z - 2.80) > 0.32:
            treadle.append(box("Molded grip rib", (0, -0.852, z), (1.42, 0.038, 0.107), rubber, 0.034))

    return [("wah_position", "Position", (0, -0.8, treadle_z), 1.84, treadle, ("treadle", 3.30))], switch, indicator


def pedal(asset_id, title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    specs = PEDAL_CONTROLS[asset_id]
    has_faders = asset_id in ("graphic_eq", "ten_band_eq")
    wide_panel = asset_id == "ten_band_eq"
    has_second_row = len(specs) > 3
    has_third_row = len(specs) >= 10
    four_over_three = len(specs) == 7
    width = 5.85 if wide_panel else 3.95 if has_third_row or has_faders or four_over_three else 3.45 if has_second_row else 3.11
    top = 4.68
    centre = (top + 0.15) / 2
    face = -0.478
    box("Rubber isolation base", (0, 0.48, centre), (width - 0.045, 0.22, top - 0.17), rubber, 0.16)
    box("Cast enclosure", (0, 0.03, centre), (width, 0.96, top - 0.15), surface, 0.18)
    face_color = material("Satin pedal face inset", (0.039, 0.034, 0.033), 0.26, 0.39, 75, 0.08)
    box("Face inset", (0, -0.459, 2.41), (width - 0.28, 0.065, 4.12), face_color, 0.13)
    box("Silkscreen rule", (0, -0.499, 3.69), (width - 0.65, 0.006, 0.012), gold, 0.002)
    lettering("CYFRIN", (0, -0.499, 4.31), 0.130, cream)
    lettering(title, (0, -0.499, 3.96), min(0.29, 2.48 / (len(title) * 0.69)), cream)
    lettering(subtitle, (0, -0.499, 3.79), 0.087, cream)
    for x in (-width / 2 + 0.23, width / 2 - 0.23):
        for z in (0.52, 4.32):
            screw((x, -0.504, z), steel, black, x + z)
    pedal_connections(width, top, 3.42, black, steel, rubber, cream)

    controls = []
    for index, (parameter, label) in enumerate(specs):
        if has_faders:
            spacing, control_width = (0.51, 0.46) if wide_panel else (0.64, 0.58)
            x = (index - (len(specs) - 1) / 2) * spacing
            controls.append(fader_mount(label, parameter, x, -0.505, black, steel, cream, rubber, control_width))
            continue
        if has_third_row:
            middle_columns = len(specs) - 7
            row = 0 if index < 4 else 1 if index < 4 + middle_columns else 2
            start = (0, 4, 4 + middle_columns)[row]
            columns = (4, middle_columns, 3)[row]
            x = (index - start - (columns - 1) / 2) * (0.85 if columns == 4 else 0.98)
            z = 3.14 - row * 0.73
        elif four_over_three:
            x, z = ((index - 1.5) * 0.89, 2.91) if index < 4 else ((index - 5) * 0.96, 1.94)
        elif len(specs) in (4, 6):
            columns = len(specs) // 2
            spacing = 1.14 if columns == 2 else 0.91
            x = (index % columns - (columns - 1) / 2) * spacing
            z = 2.91 if index < columns else 1.94
        elif has_second_row:
            x, z = ((index - 1) * 0.91, 2.91) if index < 3 else ((index - 3.5) * 1.03, 1.94)
        else:
            x, z = ((index - (len(specs) - 1) / 2) * 0.93, 2.89)
        controls.append(control_mount(label, parameter, x, z, -0.505, 0.215 if has_third_row else 0.273,
                                      (black, steel, cream, rubber, steel)))

    switch, indicator = pedal_footswitch(asset_id, 0.87, 0, 1.28 if has_third_row else 1.365, steel, cream)
    return controls, switch, indicator

def microphone(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    cylinder("Anodised microphone body", (0, 0.0, 1.20), 0.45, 1.45, surface, front=False)
    cylinder("Grille base", (0, 0, 1.92), 0.53, 0.18, steel, front=False)
    cylinder("Grille mesh", (0, 0, 2.35), 0.52, 0.84, cloth, front=False)
    cylinder("Grille upper cap", (0, 0, 2.79), 0.52, 0.10, steel, front=False)
    cylinder("XLR rear shell", (0, 0, 0.40), 0.27, 0.20, black, front=False)
    for z in (2.05, 2.32, 2.59):
        cylinder("Grille support band", (0, 0, z), 0.535, 0.055, steel, front=False)


def knob(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    cylinder("Machined skirt", (0, -0.07, 0), 0.83, 0.15, black, 96)
    cylinder("Knob body", (0, -0.255, 0), 0.72, 0.35, rubber, 96)
    cylinder("Satin aluminum crown", (0, -0.445, 0), 0.60, 0.063, surface, 96)
    for step in range(44):
        angle = step * 2 * math.pi / 44
        cylinder("Flute", (0.71 * math.cos(angle), -0.24, 0.71 * math.sin(angle)), 0.026, 0.29, black, 12)


def area(name, location, aim, power, size, color):
    bpy.ops.object.light_add(type="AREA", location=location)
    obj = bpy.context.object
    obj.name = name
    obj.rotation_euler = (Vector(aim) - obj.location).to_track_quat("-Z", "Y").to_euler()
    obj.data.energy = power
    obj.data.shape = "DISK"
    obj.data.size = size
    obj.data.color = color


def render_gear_thumbnail(scene, output, asset_id):
    cables = [obj for obj in scene.objects if obj.get("audio_cable") and not obj.hide_render]
    for obj in cables:
        obj.hide_render = True
    samples = scene.cycles.samples
    scene.cycles.samples = min(samples, 24)
    scene.render.resolution_percentage = max(1, min(100, 38400 // scene.render.resolution_x))
    scene.render.filepath = str(output / f"{asset_id}_thumb.png")
    bpy.ops.render.render(write_still=True)
    scene.render.resolution_percentage = 100
    scene.cycles.samples = samples
    for obj in cables:
        obj.hide_render = False


def render_treadle(scene, path, spec, moving_parts):
    hidden = [obj for obj in scene.objects if obj.type not in ("CAMERA", "LIGHT")
              and obj not in moving_parts and not obj.hide_render]
    for obj in hidden:
        obj.hide_render = True
    render = scene.render
    render.use_border = render.use_crop_to_border = True
    render.border_min_x = spec["x"] - spec["diameter"] / 2
    render.border_max_x = spec["x"] + spec["diameter"] / 2
    render.border_min_y = 1 - spec["y"] - spec["height"] / 2
    render.border_max_y = 1 - spec["y"] + spec["height"] / 2
    render.filepath = str(path)
    bpy.ops.render.render(write_still=True)
    render.use_border = render.use_crop_to_border = False
    for obj in hidden:
        obj.hide_render = False


def render(asset_id, configuration, output, sources, resolution, samples, device, thumbnails_only=False):
    title, subtitle, color, kind = configuration
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = samples
    scene.cycles.seed = 185
    scene.cycles.use_denoising = True
    scene.cycles.device = "CPU"
    if device != "CPU":
        cycles = bpy.context.preferences.addons["cycles"].preferences
        cycles.compute_device_type = device
        cycles.refresh_devices()
        accelerated = [item for item in cycles.devices if item.type == device]
        if not accelerated:
            raise RuntimeError(f"No {device} Cycles devices were found")
        for item in cycles.devices:
            item.use = item in accelerated
        scene.cycles.device = "GPU"

    scene.world = bpy.data.worlds.new("Neutral studio")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.105, 0.119, 0.15, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.27
    scene.view_settings.view_transform = "AgX"
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.resolution_percentage = 100
    widths = {"amplifier": 9.2, "cabinet": 5.25, "pedal": 5.12, "microphone": 3.55, "knob": 1.83}
    if kind == "knob":
        width, height = 256, 256
        aim = (0, 0, 0)
        camera_spot = (0, -12, 0)
    elif kind == "pedal":
        height = int(resolution * 0.83)
        width = int(height * (1.61 if asset_id == "ten_band_eq" else 1.22))
        aim = (0, -0.06, 2.42)
        camera_spot = (0, -14, 2.42)
    else:
        width = resolution if kind == "amplifier" else int(resolution * 0.68)
        height = int(width * (0.42 if kind == "amplifier" else 0.69 if kind == "cabinet" else 0.95))
        aim = (0, 0, 1.57 if kind == "amplifier" else 1.49)
        camera_spot = (0, -14, 1.57) if kind == "amplifier" else (1.40, -14, 3.78)
    scene.render.resolution_x, scene.render.resolution_y = width, height
    bpy.ops.object.camera_add(location=camera_spot)
    camera = bpy.context.object
    camera.rotation_euler = (Vector(aim) - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.type = "ORTHO"
    # The wider pedal frame adds room beside the jacks at the same vertical scale.
    camera.data.ortho_scale = widths[kind] * (width / height if kind == "pedal" else 1.0)
    scene.camera = camera
    area("Broad key", (-4.8, -5.4, 7.0), aim, 1460, 4.1, (1, 0.86, 0.71))
    area("Cool fill", (3.8, -3.3, 3.1), aim, 440, 4.8, (0.72, 0.82, 1))
    area("Edge light", (2.7, 2.8, 5.6), aim, 1000, 3.2, (1, 0.81, 0.55))
    area("Soft front", (0, -6.0, 0.3), aim, 175, 4.6, (0.83, 0.88, 1))

    surfaces = [
        material("Faceplate finish", color, 0.21 if kind == "pedal" else 0.73, 0.37, 96, 0.15),
        material("Fine grained black Tolex", (0.021, 0.020, 0.018), 0, 0.52, 72, 0.23),
        material("Brushed stainless", (0.36, 0.39, 0.41), 0.87, 0.25, 108, 0.12, False, 0.010),
        material("Satin brass piping", (0.52, 0.32, 0.12), 0.80, 0.32),
        material("Warm silkscreen", (0.81, 0.75, 0.59), 0.10, 0.55),
        material("Woven speaker textile", (0.047, 0.039, 0.030), 0.0, 0.74, 35, 0.70, True, 0.034),
        material("Black molded rubber", (0.025, 0.025, 0.028), 0.0, 0.58, 31),
    ]
    model = {"amplifier": amplifier, "cabinet": cabinet, "pedal": pedal, "microphone": microphone, "knob": knob}[kind]
    if asset_id == "wah":
        model = wah_pedal
    layout = model(asset_id, title, subtitle, *surfaces) if kind == "pedal" else model(title, subtitle, *surfaces)
    bpy.context.view_layer.update()

    if kind in ("amplifier", "pedal"):
        render_gear_thumbnail(scene, output, asset_id)
    if thumbnails_only:
        return None

    def anchor(location, diameter):
        origin = world_to_camera_view(scene, camera, Vector(location))
        rim = world_to_camera_view(scene, camera, Vector(location) + Vector((diameter * 0.5, 0, 0)))
        return {"x": round(origin.x, 5), "y": round(1 - origin.y, 5),
                "diameter": round(abs(rim.x - origin.x) * 2, 5)}

    manifest = {"id": asset_id, "image": f"{asset_id}.png", "width": width, "height": height,
                "title": title, "category": kind}
    scene.render.filepath = str(output / f"{asset_id}.png")
    if sources:
        bpy.ops.wm.save_as_mainfile(filepath=str(sources / f"{asset_id}.blend"), compress=True)
    bpy.ops.render.render(write_still=True)
    if layout:
        controls, switch, led = layout
        manifest["panel"] = f"{asset_id}_panel.png"
        manifest["controls"] = []
        for parameter, label, position, diameter, moving_parts, travel in controls:
            spec = {"parameter": parameter, "label": label, **anchor(position, diameter)}
            if travel is None:
                spec.update(type="rotary", sprite="knob.png")
            elif isinstance(travel, tuple):
                _, treadle_height = travel
                upper = world_to_camera_view(scene, camera, Vector(position) + Vector((0, 0, treadle_height / 2)))
                lower = world_to_camera_view(scene, camera, Vector(position) - Vector((0, 0, treadle_height / 2)))
                sprite = f"{asset_id}_treadle.png"
                spec.update(type="treadle", height=round(abs(upper.y - lower.y), 5), sprite=sprite)
                render_treadle(scene, output / sprite, spec, moving_parts)
            else:
                upper = world_to_camera_view(scene, camera, Vector(position) + Vector((0, 0, travel / 2)))
                lower = world_to_camera_view(scene, camera, Vector(position) - Vector((0, 0, travel / 2)))
                spec.update(type="vertical_fader", travel=round(abs(upper.y - lower.y), 5))
            manifest["controls"].append(spec)
            for part in moving_parts:
                part.hide_render = True
        if switch:
            parameter, x, y, z, diameter = switch
            manifest["switch"] = {"parameter": parameter, **anchor((x, y, z), diameter)}
        if led:
            x, y, z, diameter = led
            manifest["indicator"] = anchor((x, y, z), diameter)
        scene.render.filepath = str(output / manifest["panel"])
        bpy.ops.render.render(write_still=True)
    return manifest


def main():
    args = argparse.ArgumentParser()
    args.add_argument("--output", type=Path, default=Path("assets/hardware"))
    args.add_argument("--sources", type=Path)
    args.add_argument("--resolution", type=int, default=1120)
    args.add_argument("--samples", type=int, default=32)
    args.add_argument("--device", choices=("CPU", "CUDA", "OPTIX", "HIP", "METAL", "ONEAPI"), default="CPU")
    args.add_argument("--only", nargs="+", choices=GEAR)
    args.add_argument("--thumbnails-only", action="store_true", help="Render cable-free Gear thumbnails")
    options = args.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    output = options.output.resolve()
    sources = options.sources.resolve() if options.sources else None
    output.mkdir(parents=True, exist_ok=True)
    if sources:
        sources.mkdir(parents=True, exist_ok=True)
    manifest_path = output / "manifest.json"
    registry = {}
    if options.only and manifest_path.exists():
        registry = {entry["id"]: entry for entry in json.loads(manifest_path.read_text())["hardware"]}
    for asset_id in options.only or GEAR:
        configuration = GEAR[asset_id]
        if options.thumbnails_only and configuration[3] not in ("amplifier", "pedal"):
            continue
        entry = render(asset_id, configuration, output, sources, options.resolution, options.samples,
                       options.device, options.thumbnails_only)
        if entry is not None:
            registry[asset_id] = entry
            manifest_path.write_text(json.dumps({"version": 2, "hardware": list(registry.values())}, indent=2) + "\n")


if __name__ == "__main__":
    main()
