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
    "harbor_amp": ("HARBOR 40", "VINTAGE CLEAN", (0.068, 0.115, 0.145), "amplifier"),
    "sterling_amp": ("STERLING 65", "BLACK PANEL CLEAN", (0.016, 0.020, 0.023), "amplifier"),
    "fieldnote_amp": ("FIELDNOTE 25", "TWEED AMPLIFIER", (0.17, 0.105, 0.052), "amplifier"),
    "ironwake_amp": ("IRONWAKE 100", "MODERN HIGH GAIN", (0.040, 0.056, 0.068), "amplifier"),
    "crownline_amp": ("CROWNLINE 30", "BRITISH CLASS A", (0.087, 0.060, 0.106), "amplifier"),
    "rookwell_amp": ("ROOKWELL 45", "VINTAGE CRUNCH", (0.036, 0.026, 0.023), "amplifier"),
    "northwick_amp": ("NORTHWICK 80", "CLASSIC ROCK", (0.025, 0.031, 0.045), "amplifier"),
    "loxley_amp": ("LOXLEY 90", "HOT-ROD LEAD", (0.065, 0.029, 0.034), "amplifier"),
    "knob_brass": ("Brushed brass control", "", (0.46, 0.27, 0.091), "knob"),
    "amp_toggle_on": ("Metal toggle on", "", (0.26, 0.27, 0.28), "toggle"),
    "amp_toggle_off": ("Metal toggle off", "", (0.26, 0.27, 0.28), "toggle"),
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


def control_mount(label, parameter, x, z, face, radius, style, *, exposed_shaft=False):
    black, steel, cream, rubber, faceplate = style
    if exposed_shaft:
        cylinder("Control mounting nut", (x, face - 0.018, z), radius * 0.35, 0.032, steel, 6)
        cylinder("Exposed control shaft", (x, face - 0.045, z), radius * 0.16, 0.044, black)
    else:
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


TOGGLE_WIDTH = 0.43


def toggle_lever(position, on, steel):
    pivot = Vector(position)
    axis = Vector((0, -0.76, 0.65 if on else -0.65)).normalized()
    stem = cylinder("Polished toggle lever", pivot + axis * 0.072, 0.020, 0.144, steel, front=False)
    tip = cylinder("Machined lever tip", pivot + axis * 0.151, 0.030, 0.049, steel, front=False)
    for part in (stem, tip):
        part.rotation_euler = axis.to_track_quat("Z", "Y").to_euler()
    return [stem, tip]


def amp_toggle(parameter, label, x, face, z, steel, rubber, ink, *, label_rise=0.30, on=True):
    mount = cylinder("Switch hex collar", (x, face - 0.009, z), 0.094, 0.035, steel, 6)
    mount.rotation_euler.y = math.pi / 12
    cylinder("Recessed switch seat", (x, face - 0.030, z), 0.064, 0.012, rubber)
    lettering(label, (x, face - 0.014, z + label_rise), 0.070, ink)
    pivot = (x, face - 0.040, z)
    return parameter, label, pivot, TOGGLE_WIDTH, toggle_lever(pivot, on, steel), "toggle"


def toggle_sprite(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    toggle_lever((0, 0, 0), title == "Metal toggle on", steel)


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
    ring("Power jewel holder", (3.52, -1.022, 0.85), 0.085, 0.018, gold)
    cylinder("Power jewel", (3.52, -1.034, 0.85), 0.061, 0.045, lens)
    controls = []
    face_controls = [*AMP_CONTROLS[:5], ("amp_depth", "DEPTH"), *AMP_CONTROLS[5:]]
    for index, (parameter, label) in enumerate(face_controls):
        controls.append(control_mount(label, parameter, -2.43 + index * 0.68, 0.85, -0.985, 0.213,
                                      (black, gold, cream, rubber, steel), exposed_shaft=True))
    controls.append(amp_toggle("amp_on", "POWER", 3.01, -0.985, 0.85, steel, rubber, cream))
    return controls, None, (3.52, -1.060, 0.85, 0.114)


def vintage_clean_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    covering = material("Cream woven cabinet covering", (0.50, 0.38, 0.23), 0, 0.64, 78, 0.26)
    grille = material("Oxblood woven cloth", (0.14, 0.042, 0.032), 0, 0.70, 31, 0.65, True, 0.032)
    box("Rounded cabinet", (0, 0.04, 1.51), (6.83, 1.61, 2.64), covering, 0.20)
    box("Rounded front inset", (0, -0.77, 1.52), (6.54, 0.14, 2.38), rubber, 0.15)
    box("Inset grille surround", (-1.37, -0.85, 1.61), (3.46, 0.12, 2.04), gold, 0.20)
    box("Rounded grille", (-1.37, -0.918, 1.61), (3.27, 0.075, 1.86), grille, 0.16)
    for offset in (-0.23, 0.0, 0.23):
        box("Inset horizontal grille rib", (-1.36, -0.967, 1.30 + offset), (2.80, 0.045, 0.044), gold, 0.018)
    box("Enamel nameplate", (-1.38, -0.976, 2.07), (2.42, 0.09, 0.54), surface, 0.072)
    lettering(title, (-1.38, -1.028, 2.13), 0.245, cream)
    lettering(subtitle, (-1.38, -1.028, 1.96), 0.092, cream)
    box("Inset control plate", (1.73, -0.878, 1.53), (2.90, 0.19, 2.24), surface, 0.10)
    lettering("CYFRIN", (1.72, -0.984, 2.41), 0.080, cream)
    for side in (-1, 1):
        box("Isolation foot", (side * 2.43, 0.12, 0.16), (0.50, 0.90, 0.19), rubber, 0.072)
        for z in (0.53, 2.52):
            screw((1.73 + side * 1.27, -0.990, z), steel, rubber, side * z)
    handle(2.84, 1.80, steel, black)
    instrument = port("Instrument input", -2.76, -0.970, 0.55, steel, rubber)
    lettering("INPUT", (-2.24, -0.970, 0.48), 0.074, cream)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.92, 0, -0.39),
                [(-3.23, -1.36, 0.24), (-3.51, -1.39, -0.05), (-3.65, -1.38, -0.51)],
                1.18, steel, rubber, jacket)
    speaker = port("Rear speaker output", 2.85, 0.89, 0.72, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.70, 0, -0.71),
                [(3.22, 1.12, 0.22), (3.56, 0.95, -0.07), (3.65, 0.91, -0.54)],
                1.25, steel, rubber, jacket)
    lens = material("Amber glass", (0.20, 0.049, 0.012), 0.12, 0.21)
    ring("Power jewel holder", (2.74, -1.012, 2.49), 0.077, 0.017, gold)
    cylinder("Power jewel", (2.74, -1.027, 2.49), 0.059, 0.046, lens)
    positions = [(0.70, 1.98), (1.39, 1.98), (2.07, 1.98), (2.76, 1.98),
                 (0.70, 1.04), (2.07, 1.04), (2.76, 1.04), (1.39, 1.04)]
    face_controls = [*AMP_CONTROLS, ("amp_headroom", "HEADROOM")]
    controls = [control_mount(label, parameter, x, z, -0.989, 0.186, (black, gold, cream, rubber, steel), exposed_shaft=True)
                for (parameter, label), (x, z) in zip(face_controls, positions, strict=True)]
    controls.append(amp_toggle("amp_on", "POWER", 2.30, -0.990, 2.35, steel, rubber, cream, label_rise=0.20))
    return controls, None, (2.74, -1.05, 2.49, 0.104)


def black_panel_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    grille = material("Silver and charcoal woven cloth", (0.19, 0.205, 0.22), 0.16, 0.71, 41, 0.72, True, 0.034)
    box("Straight Tolex cabinet", (0, 0.07, 1.49), (8.10, 1.57, 2.57), black, 0.10)
    box("Face panel recess", (0, -0.72, 1.51), (7.80, 0.15, 2.29), rubber, 0.056)
    box("Silver grille surround", (0, -0.82, 1.02), (7.57, 0.13, 1.31), steel, 0.055)
    box("Woven grille panel", (0, -0.89, 1.02), (7.43, 0.095, 1.19), grille, 0.044)
    box("Top-mounted control panel", (0, -0.85, 2.13), (7.57, 0.18, 0.94), surface, 0.032)
    box("Control panel lower rail", (0, -0.956, 1.66), (7.55, 0.035, 0.036), steel, 0.007)
    for side in (-1, 1):
        box("Rounded lower corner protector", (side * 3.83, -0.73, 0.35), (0.36, 0.24, 0.34), steel, 0.069)
        box("Rubber cabinet foot", (side * 3.44, 0.09, 0.16), (0.54, 1.0, 0.17), rubber, 0.055)
        for z in (1.79, 2.47):
            screw((side * 3.63, -0.961, z), steel, rubber, side * z)

    handle(2.77, 1.87, steel, black)
    box("Raised offset nameplate", (-2.48, -0.958, 1.20), (2.03, 0.068, 0.46), black, 0.052)
    lettering(title, (-2.48, -0.997, 1.24), 0.226, cream)
    lettering(subtitle, (-2.48, -0.997, 1.09), 0.078, cream)
    lettering("CYFRIN", (2.58, -0.947, 0.60), 0.12, cream)
    instrument = port("Instrument input", -3.23, -0.976, 2.09, steel, rubber)
    lettering("INPUT", (-3.23, -0.963, 1.84), 0.077, cream)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.95, 0, -0.31),
                [(-3.96, -1.27, 1.73), (-4.25, -1.33, 1.25), (-4.32, -1.38, -0.52)],
                1.25, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.57, 0.96, 0.63, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.69, 0, -0.72),
                [(4.05, 1.30, 0.19), (4.27, 1.02, -0.10), (4.31, 0.92, -0.54)],
                1.32, steel, rubber, jacket)
    lens = material("Amber glass", (0.20, 0.049, 0.012), 0.12, 0.21)
    ring("Power jewel holder", (3.51, -0.983, 2.09), 0.081, 0.022, steel)
    cylinder("Power jewel", (3.51, -0.997, 2.09), 0.058, 0.043, lens)
    controls = []
    face_controls = [AMP_CONTROLS[0], ("amp_bright", "BRIGHT"), *AMP_CONTROLS[1:]]
    for index, (parameter, label) in enumerate(face_controls):
        x = -2.40 + index * 0.68
        if parameter == "amp_bright":
            controls.append(amp_toggle(parameter, label, x, -0.953, 2.09, steel, rubber, cream))
        else:
            controls.append(control_mount(label, parameter, x, 2.09, -0.953, 0.206,
                                          (black, steel, cream, rubber, steel), exposed_shaft=True))
    controls.append(amp_toggle("amp_on", "POWER", 3.04, -0.953, 2.09, steel, rubber, cream))
    return controls, None, (3.51, -1.034, 2.09, 0.105)


def tweed_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    fabric = material("Honey cotton twill", (0.37, 0.19, 0.072), 0, 0.74, 37, 0.64, True, 0.042)
    grille = material("Dark chocolate basket weave", (0.064, 0.032, 0.018), 0, 0.75, 46, 0.78, True, 0.044)
    ink = material("Dark silk screen on brushed steel", (0.012, 0.018, 0.020), 0, 0.48)
    rail = material("Satin nickel control plate", (0.40, 0.36, 0.30), 0.66, 0.36, 150, 0.10)
    box("Shallow tweed cabinet", (0, 0.04, 1.49), (8.34, 1.29, 2.22), fabric, 0.19)
    box("Rebated brown panel surround", (0, -0.615, 1.47), (7.96, 0.13, 1.89), black, 0.097)
    box("Upper basket weave grille", (0, -0.694, 2.11), (7.77, 0.12, 0.57), grille, 0.079)
    box("Lower basket weave grille", (0, -0.694, 0.72), (7.77, 0.12, 0.34), grille, 0.056)
    box("Mid-mounted control strip", (0, -0.727, 1.40), (7.87, 0.14, 0.96), rail, 0.049)
    box("Steel upper lip", (0, -0.817, 1.87), (7.68, 0.04, 0.035), steel, 0.011)
    box("Steel lower lip", (0, -0.817, 0.93), (7.68, 0.04, 0.031), steel, 0.011)
    for side in (-1, 1):
        box("Tweed guard end", (side * 3.94, -0.688, 1.49), (0.24, 0.15, 1.46), gold, 0.062)
        box("Rubber cabinet foot", (side * 3.43, 0.04, 0.36), (0.52, 0.76, 0.15), rubber, 0.057)
        screw((side * 3.70, -0.819, 1.73), steel, rubber, side)
    handle(2.61, 1.65, steel, black)
    box("Offset engraved badge", (2.37, -0.784, 2.10), (2.51, 0.073, 0.35), surface, 0.039)
    lettering(title, (2.37, -0.827, 2.12), 0.206, cream)
    lettering(subtitle, (-2.74, -0.763, 2.09), 0.095, cream)
    lettering("CYFRIN", (0, -0.765, 0.69), 0.101, cream)

    instrument = port("Instrument input", -3.43, -0.816, 1.35, steel, rubber)
    lettering("INPUT", (-3.43, -0.808, 1.05), 0.073, ink)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.91, 0, -0.42),
                [(-3.99, -1.10, 1.05), (-4.26, -1.17, 0.52), (-4.34, -1.16, -0.55)],
                1.23, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.56, 0.75, 0.81, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.74, 0, -0.67),
                [(4.04, 1.08, 0.44), (4.21, 0.81, 0.04), (4.29, 0.70, -0.53)],
                1.19, steel, rubber, jacket)
    lens = material("Amber glass", (0.20, 0.049, 0.012), 0.12, 0.21)
    ring("Power jewel holder", (3.58, -0.833, 1.36), 0.083, 0.017, gold)
    cylinder("Power jewel", (3.58, -0.848, 1.36), 0.058, 0.039, lens)
    face_controls = [*AMP_CONTROLS[:6], ("amp_bias", "BIAS"), AMP_CONTROLS[-1]]
    controls = [control_mount(label, parameter, -2.72 + index * 0.72, 1.36, -0.806, 0.22,
                              (black, steel, ink, rubber, steel), exposed_shaft=True)
                for index, (parameter, label) in enumerate(face_controls)]
    controls.append(amp_toggle("amp_on", "POWER", 3.00, -0.806, 1.36, steel, rubber, ink))
    return controls, None, (3.58, -0.870, 1.36, 0.103)


def modern_gain_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    oxide = material("Oxide red anodized aluminum", (0.28, 0.038, 0.022), 0.76, 0.39, 94, 0.15)
    grille = material("Charcoal steel mesh", (0.038, 0.045, 0.051), 0.51, 0.48, 36, 0.66, True, 0.043)
    lens = material("Amber glass", (0.20, 0.049, 0.012), 0.12, 0.21)
    box("Steel head chassis", (0, 0.04, 1.51), (8.30, 1.60, 2.53), black, 0.073)
    box("Vented front assembly", (0, -0.76, 1.44), (8.06, 0.24, 2.12), surface, 0.067)
    box("Recessed mesh surround", (0.87, -0.901, 2.43), (5.78, 0.09, 0.34), rubber, 0.048)
    box("Recessed ventilation mesh", (0.87, -0.954, 2.43), (5.60, 0.052, 0.26), grille, 0.037)
    for offset in (-0.067, 0.067):
        box("Air intake louver", (0.87, -1.016, 2.43 + offset), (5.48, 0.105, 0.038), surface, 0.017)
    for side in (-1, 1):
        x = side * 3.96
        box("Folded corner guard", (x, -0.59, 1.51), (0.35, 0.59, 2.49), steel, 0.070)
        box("Cabinet foot", (side * 3.66, 0.08, 0.20), (0.54, 0.96, 0.16), rubber, 0.051)
        for z in (0.52, 2.51):
            screw((x, -0.898, z), steel, rubber, side * z)
    handle(2.84, 2.18, steel, black)

    box("Recessed nameplate", (-2.92, -0.922, 1.18), (1.68, 0.14, 1.30), black, 0.045)
    box("Anodized nameplate rule", (-2.92, -1.003, 1.29), (1.44, 0.032, 0.042), oxide, 0.007)
    lettering("CYFRIN", (-2.92, -1.005, 1.68), 0.100, cream)
    lettering(title, (-2.92, -1.005, 1.41), 0.179, cream)
    lettering(subtitle, (-2.92, -1.005, 1.09), 0.088, cream)

    face = -1.10
    box("Recessed control panel surround", (0.95, -0.995, 1.30), (5.35, 0.21, 2.00), surface, 0.083)
    for row in (0.37, 2.24):
        box("Oxide red panel rail", (0.95, -1.091, row), (5.05, 0.083, 0.056), oxide, 0.019)
    first_row = AMP_CONTROLS[:4]
    second_row = [AMP_CONTROLS[4], ("amp_resonance", "RESONANCE"), *AMP_CONTROLS[5:]]
    controls = []
    for row, spec in ((1.72, first_row), (0.84, second_row)):
        for column, (parameter, label) in enumerate(spec):
            controls.append(control_mount(label, parameter, -1.07 + column * 1.04, row, face, 0.24,
                                          (black, steel, cream, rubber, steel), exposed_shaft=True))
    controls.append(amp_toggle("amp_tight", "TIGHT", 3.16, face, 1.72, steel, rubber, cream, label_rise=0.27, on=False))
    controls.append(amp_toggle("amp_on", "POWER", 3.16, face, 0.84, steel, rubber, cream, label_rise=0.27))
    ring("Power jewel holder", (3.16, face - 0.022, 0.54), 0.082, 0.016, steel)
    cylinder("Power jewel", (3.16, face - 0.033, 0.54), 0.058, 0.040, lens)

    instrument = port("Instrument input", -3.36, -0.947, 0.68, steel, rubber)
    lettering("INPUT", (-2.89, -1.005, 0.64), 0.077, cream)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.90, 0, -0.43),
                [(-3.91, -1.30, 0.43), (-4.25, -1.33, 0.03), (-4.28, -1.29, -0.55)],
                1.25, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.71, 0.86, 0.66, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.69, 0, -0.72),
                [(4.11, 1.17, 0.24), (4.31, 0.97, -0.11), (4.34, 0.88, -0.55)],
                1.28, steel, rubber, jacket)
    return controls, None, (3.16, face - 0.056, 0.54, 0.110)


def class_a_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    plum = material("Deep plum grained vinyl", (0.088, 0.039, 0.063), 0, 0.55, 86, 0.23)
    grille = material("Claret and charcoal basket weave", (0.106, 0.042, 0.047), 0, 0.70, 39, 0.76, True, 0.034)
    panel = material("Warm brushed nickel", (0.36, 0.27, 0.19), 0.77, 0.34, 142, 0.11)
    ink = material("Charcoal silkscreen", (0.018, 0.014, 0.017), 0.09, 0.46)
    lens = material("Amber glass", (0.20, 0.049, 0.012), 0.12, 0.21)
    box("Rounded vinyl head cabinet", (0, 0.06, 1.49), (8.32, 1.55, 2.58), plum, 0.20)
    box("Full-width front aperture", (0, -0.735, 1.48), (7.97, 0.15, 2.24), rubber, 0.16)
    box("Solid grille divider", (0, -0.845, 0.98), (2.40, 0.14, 1.03), surface, 0.17)
    for side in (-1, 1):
        x = 2.45 * side
        box("Rounded copper grille bezel", (x, -0.847, 0.98), (2.79, 0.12, 1.04), gold, 0.20)
        box("Inset woven vent", (x, -0.911, 0.98), (2.68, 0.09, 0.92), grille, 0.17)
        for i in range(3):
            box("Raised grille molding", (x, -0.970, 0.78 + 0.20 * i), (2.46, 0.085, 0.038), surface, 0.016)
        box("Lower cabinet foot", (3.47 * side, 0.04, 0.16), (0.52, 0.92, 0.20), rubber, 0.071)
        for z in (0.50, 2.52):
            screw((3.80 * side, -0.932, z), steel, rubber, side * z)
    handle(2.88, 2.22, steel, black)

    box("Stamped central badge", (0, -0.947, 1.01), (2.01, 0.10, 0.69), black, 0.094)
    lettering("CYFRIN", (0, -1.004, 1.22), 0.089, cream)
    lettering(title, (0, -1.004, 0.96), 0.201, cream)
    lettering(subtitle, (0, -1.004, 0.78), 0.084, cream)

    face, z = -0.949, 2.01
    box("Inset nickel control face", (0, -0.879, 2.02), (7.68, 0.14, 1.10), panel, 0.087)
    box("Panel bottom trim", (0, -0.962, 1.51), (7.28, 0.047, 0.038), gold, 0.012)
    face_controls = [*AMP_CONTROLS[:5], ("amp_cut", "CUT"), *AMP_CONTROLS[5:]]
    controls = [control_mount(label, parameter, -2.52 + i * 0.68, z, face, 0.221,
                              (black, steel, ink, rubber, steel), exposed_shaft=True)
                for i, (parameter, label) in enumerate(face_controls)]
    controls.append(amp_toggle("amp_chime", "CHIME", 2.84, face, z, steel, rubber, ink, on=False))
    controls.append(amp_toggle("amp_on", "POWER", 3.44, face, z, steel, rubber, ink))
    ring("Power jewel bezel", (3.44, face - 0.025, 1.72), 0.082, 0.016, gold)
    cylinder("Power jewel", (3.44, face - 0.037, 1.72), 0.057, 0.038, lens)

    instrument = port("Instrument input", -3.39, face, 1.91, steel, rubber)
    lettering("INPUT", (-3.39, face - 0.014, 2.29), 0.081, ink)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.93, 0, -0.37),
                [(-3.98, -1.36, 1.56), (-4.28, -1.36, 0.90), (-4.33, -1.30, -0.54)],
                1.20, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.72, 0.87, 0.69, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.70, 0, -0.71),
                [(4.19, 1.13, 0.22), (4.31, 0.94, -0.07), (4.35, 0.87, -0.53)],
                1.23, steel, rubber, jacket)
    return controls, None, (3.44, face - 0.063, 1.72, 0.106)


def vintage_crunch_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    leather = material("Russet brown vinyl", (0.19, 0.059, 0.023), 0, 0.53, 74, 0.28)
    copper = material("Patinated copper trim", (0.34, 0.17, 0.086), 0.8, 0.42, 118, 0.13)
    grille = material("Charcoal woven intake mesh", (0.042, 0.042, 0.031), 0.23, 0.61, 37, 0.69, True, 0.039)
    lens = material("Amber glass", (0.20, 0.049, 0.012), 0.12, 0.21)
    box("Straight brown vinyl cabinet", (0, 0.04, 1.49), (8.37, 1.54, 2.69), leather, 0.124)
    box("Recessed black front shell", (0, -0.745, 1.48), (8.03, 0.17, 2.41), black, 0.087)
    box("Horizontal copper grille frame", (0.68, -0.851, 2.07), (5.94, 0.11, 1.07), copper, 0.11)
    box("Braced vent recess", (0.68, -0.918, 2.07), (5.74, 0.049, 0.92), rubber, 0.073)
    box("Inset mesh behind louvers", (0.68, -0.945, 2.07), (5.57, 0.055, 0.75), grille, 0.049)
    for z in (1.86, 2.00, 2.14, 2.28):
        box("Folded intake louver", (0.68, -0.982, z), (5.43, 0.14, 0.063), surface, 0.019)
    for x in (-1.02, 2.40):
        box("Louver bridge", (x, -1.051, 2.07), (0.085, 0.062, 0.79), copper, 0.024)
    box("Embossed left fascia", (-3.02, -0.882, 2.07), (1.55, 0.181, 1.06), surface, 0.088)
    lettering("CYFRIN", (-3.02, -0.980, 2.36), 0.086, cream)
    lettering(title, (-3.02, -0.980, 2.11), 0.175, cream)
    lettering(subtitle, (-3.02, -0.980, 1.91), 0.071, cream)
    box("Badge underline", (-3.02, -0.986, 1.82), (1.10, 0.032, 0.033), copper, 0.008)
    for side in (-1, 1):
        x = side * 3.90
        for z in (0.31, 2.68):
            box("Metal corner guard", (x, -0.585, z), (0.47, 0.43, 0.21), steel, 0.061)
            screw((x, -0.816, z), steel, black, side * z)
        box("Raised cabinet foot", (side * 3.56, 0.04, 0.13), (0.51, 0.83, 0.19), rubber, 0.053)
    handle(2.91, 2.47, copper, black)

    face, z = -0.984, 0.94
    box("Black enamel control panel", (0, -0.902, 0.91), (7.77, 0.16, 1.08), surface, 0.058)
    box("Upper panel seam", (0, -0.992, 1.46), (7.58, 0.03, 0.027), copper, 0.008)
    for x in (-3.86, 3.86):
        screw((x, face - 0.010, 0.49), steel, rubber, x)
    knobs = [*AMP_CONTROLS[:5], ("amp_channel_mix", "CH. MIX"), *AMP_CONTROLS[5:]]
    controls = [control_mount(label, parameter, -2.28 + i * 0.727, z, face, 0.220,
                              (black, copper, cream, rubber, steel), exposed_shaft=True)
                for i, (parameter, label) in enumerate(knobs)]
    lettering("NORMAL", (1.14, face - 0.014, 0.56), 0.062, cream)
    lettering("BRIGHT", (1.57, face - 0.014, 0.56), 0.062, cream)
    controls.append(amp_toggle("amp_on", "POWER", -3.53, face, z, steel, rubber, cream))
    controls.append(amp_toggle("amp_boost", "BOOST", 3.49, face, z, steel, rubber, cream, on=False))
    ring("Power jewel bezel", (-3.53, face - 0.025, 0.58), 0.084, 0.017, copper)
    cylinder("Power jewel", (-3.53, face - 0.038, 0.58), 0.059, 0.038, lens)

    instrument = port("Instrument input", -2.88, face, 0.82, steel, rubber)
    lettering("INPUT", (-2.88, face - 0.014, 1.21), 0.075, cream)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.85, 0, -0.52),
                [(-3.34, -1.34, 0.46), (-3.84, -1.34, 0.05), (-4.13, -1.29, -0.54)],
                1.20, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.76, 0.88, 0.72, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.71, 0, -0.70),
                [(4.19, 1.16, 0.28), (4.34, 0.96, -0.09), (4.36, 0.87, -0.54)],
                1.22, steel, rubber, jacket)
    return controls, None, (-3.53, face - 0.064, 0.58, 0.106)


def power_valves(positions, depth, base, scale, plate, rubber):
    glass = material("Thin vacuum-tube glass", (0.78, 0.60, 0.43), 0, 0.19)
    glass.node_tree.nodes.get("Principled BSDF").inputs["Transmission Weight"].default_value = 0.9
    filament = material("Oxide filament", (0.23, 0.047, 0.008), 0.32, 0.42)
    filament_shader = filament.node_tree.nodes.get("Principled BSDF")
    filament_shader.inputs["Emission Color"].default_value = (1.0, 0.17, 0.008, 1)
    for x in positions:
        cylinder("Phenolic valve socket", (x, depth, base), 0.132, 0.090 * scale, rubber, front=False)
        cylinder("Glass power valve", (x, depth, base + 0.43 * scale), 0.109, 0.75 * scale, glass, front=False)
        for offset in (-0.040, 0.040):
            box("Valve plate", (x + offset, depth - 0.005, base + 0.39 * scale), (0.025, 0.060, 0.41 * scale), plate, 0.009)
        heater = cylinder("Valve heater", (x, depth - 0.042, base + 0.30 * scale), 0.017, 0.30 * scale, filament, 16, front=False)
        heater["panel_emitter"] = True
        light = bpy.data.lights.new("Local valve light", "POINT")
        light.color = (1.0, 0.24, 0.055)
        light.energy = 0
        light.shadow_soft_size = 0.075
        glow = bpy.data.objects.new(light.name, light)
        glow.location = (x, depth - 0.122, base + 0.32 * scale)
        glow["panel_light"] = True
        bpy.context.collection.objects.link(glow)


def classic_rock_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    covering = material("Midnight blue grained vinyl", (0.032, 0.071, 0.124), 0, 0.54, 76, 0.25)
    vents = material("Dark woven steel mesh", (0.039, 0.046, 0.056), 0.60, 0.54, 43, 0.68, True, 0.039)
    ribs = material("Anodized vent ribs", (0.093, 0.103, 0.123), 0.68, 0.40, 98, 0.13)
    lens = material("Amber glass", (0.20, 0.049, 0.012), 0.12, 0.21)
    cap = material("Brushed brass dial caps", (0.54, 0.33, 0.14), 0.73, 0.29, 96, 0.13)
    box("Blue vinyl enclosure", (0, 0.04, 1.48), (8.34, 1.63, 2.63), covering, 0.15)
    box("Inset brushed front subframe", (0, -0.805, 1.48), (7.97, 0.16, 2.35), rubber, 0.12)
    box("Nickel aperture bead", (0, -0.894, 1.49), (7.78, 0.069, 2.17), steel, 0.082)
    box("Control face assembly", (-1.80, -0.944, 1.49), (4.07, 0.12, 2.09), surface, 0.068)
    box("Left panel nameplate rail", (-1.85, -1.016, 2.45), (3.90, 0.075, 0.28), ribs, 0.049)
    lettering(title, (-2.43, -1.062, 2.405), 0.151, cream)
    lettering(subtitle, (-0.95, -1.062, 2.42), 0.076, cream)
    box("Thin upper panel rule", (-1.81, -1.017, 1.46), (3.77, 0.027, 0.022), steel, 0.006)

    box("Right recessed vent surround", (2.06, -0.941, 1.78), (3.49, 0.14, 1.50), ribs, 0.097)
    box("Right vent mesh insert", (2.06, -0.990, 1.78), (3.23, 0.052, 1.24), vents, 0.069)
    power_valves((1.08, 2.06, 3.04), -1.056, 1.30, 1.0, ribs, rubber)
    for i in range(10):
        box("Vertical chamfered grille rib", (0.68 + i * 0.306, -1.135, 1.75), (0.052, 0.06, 1.07), ribs, 0.018)
    box("Vent centre badge", (2.06, -1.147, 2.30), (1.05, 0.067, 0.25), surface, 0.030)
    lettering("CYFRIN", (2.06, -1.185, 2.253), 0.108, cream)
    box("Lower switch fascia", (2.06, -0.952, 0.717), (3.48, 0.15, 0.76), surface, 0.069)
    for side in (-1, 1):
        x = side * 3.91
        for z in (0.36, 2.62):
            box("Dark corner reinforcement", (x, -0.687, z), (0.45, 0.49, 0.23), black, 0.067)
            screw((x, -0.950, z), steel, rubber, z + x)
        box("Isolating cabinet foot", (side * 3.45, 0.05, 0.14), (0.52, 0.83, 0.17), rubber, 0.052)
    handle(2.88, 2.25, steel, black)

    face = -1.012
    top_row = AMP_CONTROLS[:4]
    bottom_row = [AMP_CONTROLS[4], ("amp_damping", "DAMPING"), *AMP_CONTROLS[5:]]
    controls = []
    for z, knobs in ((1.83, top_row), (0.82, bottom_row)):
        for i, (parameter, label) in enumerate(knobs):
            controls.append(control_mount(label, parameter, -3.08 + i * 0.91, z, face, 0.227,
                                          (black, steel, cream, rubber, cap), exposed_shaft=True))
    switch_face = -1.033
    controls.append(amp_toggle("amp_lead", "LEAD", 1.69, switch_face, 0.82, steel, rubber, cream, label_rise=0.14, on=False))
    controls.append(amp_toggle("amp_on", "POWER", 2.76, switch_face, 0.82, steel, rubber, cream, label_rise=0.14))
    ring("Power jewel bezel", (3.43, switch_face - 0.024, 0.82), 0.084, 0.016, gold)
    cylinder("Power jewel", (3.43, switch_face - 0.039, 0.82), 0.061, 0.038, lens)

    instrument = port("Instrument input", -3.51, face, 0.61, steel, rubber)
    lettering("INPUT", (-3.00, face - 0.014, 0.46), 0.075, cream)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.87, 0, -0.49),
                [(-3.96, -1.39, 0.34), (-4.23, -1.37, 0.05), (-4.35, -1.34, -0.55)],
                1.20, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.74, 0.90, 0.69, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.72, 0, -0.69),
                [(4.16, 1.19, 0.24), (4.29, 0.99, -0.13), (4.36, 0.90, -0.56)],
                1.24, steel, rubber, jacket)
    return controls, None, (3.43, switch_face - 0.068, 0.82, 0.110)


def hot_rodded_lead_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    copper = material("Blackened copper vent trim", (0.28, 0.137, 0.075), 0.80, 0.42, 126, 0.11)
    cap = material("Turned brass dial caps", (0.46, 0.27, 0.091), 0.73, 0.37, 96, 0.13)
    lens = material("Amber glass", (0.20, 0.049, 0.012), 0.12, 0.21)
    box("Low-profile black vinyl enclosure", (0, 0.06, 1.50), (8.39, 1.61, 2.39), black, 0.16)
    box("Recessed front frame", (0, -0.802, 1.49), (8.08, 0.15, 2.18), rubber, 0.12)
    box("Oxblood control panel", (0, -0.909, 1.97), (7.84, 0.12, 1.08), surface, 0.070)
    for z in (1.45, 2.45):
        box("Copper panel edge", (0, -0.978, z), (7.67, 0.028, 0.026), copper, 0.008)
    for side in (-1, 1):
        x = side * 3.92
        for z in (0.41, 2.55):
            box("Wraparound metal corner", (x, -0.693, z), (0.47, 0.47, 0.25), steel, 0.074)
            screw((x, -0.935, z), steel, black, side * z)
        box("Cabinet foot", (side * 3.42, 0.05, 0.224), (0.47, 0.91, 0.18), rubber, 0.056)
    handle(2.78, 2.37, copper, black)

    box("Lower valve-window frame", (-0.81, -0.916, 0.955), (5.76, 0.127, 0.92), copper, 0.076)
    box("Recessed valve backing", (-0.81, -0.988, 0.955), (5.50, 0.048, 0.74), cloth, 0.055)
    power_valves((-2.55, -1.40, -0.25, 0.90), -1.053, 0.63, 0.78, copper, rubber)
    for x in (-3.35, -2.04, -0.88, 0.28, 1.68):
        box("Raised protective grille rib", (x, -1.132, 0.955), (0.058, 0.066, 0.63), copper, 0.022)
    box("Lower enamel nameplate", (2.95, -0.974, 0.967), (1.80, 0.16, 0.69), surface, 0.079)
    lettering("CYFRIN", (2.95, -1.062, 1.161), 0.081, cream)
    lettering(title, (2.95, -1.062, 0.925), 0.191, cream)
    lettering(subtitle, (2.95, -1.062, 0.763), 0.077, cream)

    face, z = -0.975, 1.98
    knobs = [*AMP_CONTROLS[:4], ("amp_focus", "FOCUS"), *AMP_CONTROLS[4:]]
    controls = [control_mount(label, parameter, -2.68 + i * 0.721, z, face, 0.217,
                              (black, steel, cream, rubber, cap), exposed_shaft=True)
                for i, (parameter, label) in enumerate(knobs)]
    controls.append(amp_toggle("amp_cascade", "CASCADE", 3.01, face, z, steel, rubber, cream, on=False))
    controls.append(amp_toggle("amp_on", "POWER", 3.55, face, z, steel, rubber, cream))
    ring("Power jewel bezel", (3.55, face - 0.024, 1.70), 0.075, 0.015, gold)
    cylinder("Power jewel", (3.55, face - 0.039, 1.70), 0.055, 0.038, lens)

    instrument = port("Instrument input", -3.47, face, 1.92, steel, rubber)
    lettering("INPUT", (-3.47, face - 0.013, 2.29), 0.076, cream)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.84, 0, -0.54),
                [(-3.94, -1.36, 1.62), (-4.21, -1.37, 1.20), (-4.35, -1.32, -0.55)],
                1.22, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.73, 0.91, 0.73, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.73, 0, -0.68),
                [(4.18, 1.18, 0.27), (4.31, 0.98, -0.08), (4.36, 0.91, -0.56)],
                1.23, steel, rubber, jacket)
    return controls, None, (3.55, face - 0.068, 1.70, 0.105)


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
    if title == "Brushed brass control":
        cylinder("Rolled brass edge", (0, -0.440, 0), 0.621, 0.073, gold, 96)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=96, ring_count=48, radius=1, location=(0, -0.467, 0))
        dial = bpy.context.object
        dial.name = "Turned convex brass cap"
        dial.scale = (0.591, 0.067, 0.591)
        dial.data.materials.append(surface)
        for polygon in dial.data.polygons:
            polygon.use_smooth = True
    else:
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
    widths = {"amplifier": 9.2, "cabinet": 5.25, "pedal": 5.12, "microphone": 3.55, "knob": 1.83, "toggle": TOGGLE_WIDTH}
    if kind in ("knob", "toggle"):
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
    camera.data.ortho_scale = 7.65 if asset_id == "harbor_amp" else widths[kind] * (width / height if kind == "pedal" else 1.0)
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
    model = {"amplifier": amplifier, "cabinet": cabinet, "pedal": pedal, "microphone": microphone,
             "knob": knob, "toggle": toggle_sprite}[kind]
    if asset_id == "wah":
        model = wah_pedal
    if asset_id == "harbor_amp":
        layout = vintage_clean_amplifier(title, subtitle, *surfaces)
    elif asset_id == "sterling_amp":
        layout = black_panel_amplifier(title, subtitle, *surfaces)
    elif asset_id == "fieldnote_amp":
        layout = tweed_amplifier(title, subtitle, *surfaces)
    elif asset_id == "ironwake_amp":
        layout = modern_gain_amplifier(title, subtitle, *surfaces)
    elif asset_id == "crownline_amp":
        layout = class_a_amplifier(title, subtitle, *surfaces)
    elif asset_id == "rookwell_amp":
        layout = vintage_crunch_amplifier(title, subtitle, *surfaces)
    elif asset_id == "northwick_amp":
        layout = classic_rock_amplifier(title, subtitle, *surfaces)
    elif asset_id == "loxley_amp":
        layout = hot_rodded_lead_amplifier(title, subtitle, *surfaces)
    else:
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
                spec.update(type="rotary", sprite="knob_brass.png" if asset_id in ("northwick_amp", "loxley_amp") else "knob.png")
            elif travel == "toggle":
                spec.update(type="toggle")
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
        emitters = {obj.active_material for obj in scene.objects if obj.get("panel_emitter")}
        if emitters:
            for emitter in emitters:
                emitter.node_tree.nodes.get("Principled BSDF").inputs["Emission Strength"].default_value = 5.0
            for light in scene.objects:
                if light.get("panel_light"):
                    light.data.energy = 2.2
            manifest["powered_panel"] = f"{asset_id}_panel_lit.png"
            scene.render.filepath = str(output / manifest["powered_panel"])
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
