"""Render original Cyfrin Tone equipment with Blender 4.5 LTS."""

# The manifest carries normalized camera projections for native controls.
# Photos registered as imagegen are preserved by regeneration.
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
    "juniper_amp": ("JUNIPER 35", "BOUTIQUE BLUES", (0.41, 0.34, 0.23), "amplifier"),
    "orison_amp": ("ORISON 55", "BOUTIQUE MELODIC LEAD", (0.23, 0.26, 0.29), "amplifier"),
    "strata_amp": ("STRATA 120", "PROGRESSIVE HIGH GAIN", (0.040, 0.054, 0.067), "amplifier"),
    "marlow_amp": ("MARLOW 80", "SOLID STATE JAZZ", (0.093, 0.027, 0.042), "amplifier"),
    "alder_preamp": ("ALDER DI", "ACOUSTIC PREAMPLIFIER", (0.046, 0.128, 0.124), "amplifier"),
    "trestle_amp": ("TRESTLE 300", "BASS AMPLIFIER", (0.33, 0.26, 0.19), "amplifier"),
    "knob_brass": ("Brushed brass control", "", (0.46, 0.27, 0.091), "knob"),
    "amp_toggle_on": ("Metal toggle on", "", (0.26, 0.27, 0.28), "toggle"),
    "amp_toggle_off": ("Metal toggle off", "", (0.26, 0.27, 0.28), "toggle"),
    "cabinet": ("FOUNDRY 4×12", "CLOSED BACK · 4 SPEAKER", (0.13, 0.07, 0.035), "cabinet"),
    "bedrock_cabinet": ("BEDROCK 8×10", "SEALED BASS CABINET", (0.051, 0.104, 0.118), "cabinet"),
    "bramble_cabinet": ("BRAMBLE 1×12", "OPEN-BACK GUITAR CABINET", (0.105, 0.029, 0.042), "cabinet"),
    "anvil_cabinet": ("ANVIL 2×12", "CLOSED-BACK GUITAR CABINET", (0.21, 0.148, 0.077), "cabinet"),
    "windrow_cabinet": ("WINDROW 2×10", "OPEN-BACK GUITAR CABINET", (0.030, 0.062, 0.061), "cabinet"),
    "kindling_cabinet": ("KINDLING 1×8", "PRACTICE CABINET", (0.116, 0.083, 0.044), "cabinet"),
    "lark_cabinet": ("LARK 1×10", "OPEN-BACK GUITAR CABINET", (0.109, 0.034, 0.026), "cabinet"),
    "crossbeam_cabinet": ("CROSSBEAM 4×10", "OPEN-BACK GUITAR CABINET", (0.038, 0.081, 0.111), "cabinet"),
    "coil_d1_crossbeam": ("COIL D1", "CLOSE DYNAMIC MICROPHONE", (0.060, 0.074, 0.092), "microphone"),
    "coil_d1_on_axis_crossbeam": ("COIL D1", "ON-AXIS DYNAMIC MICROPHONE", (0.060, 0.074, 0.092), "microphone"),
    "coil_d1_25cm_crossbeam": ("COIL D1", "25 CM DYNAMIC MICROPHONE", (0.060, 0.074, 0.092), "microphone"),
    "coil_d1_25cm_edge_crossbeam": ("COIL D1", "25 CM CONE EDGE DYNAMIC MICROPHONE", (0.060, 0.074, 0.092), "microphone"),
    "weft_r1_crossbeam": ("WEFT R1", "FIGURE-EIGHT RIBBON MICROPHONE", (0.070, 0.055, 0.044), "microphone"),
    "folio_c1_crossbeam": ("FOLIO C1", "CARDIOID CONDENSER MICROPHONE", (0.080, 0.168, 0.137), "microphone"),
    "room_41_crossbeam": ("ROOM 41", "OMNIDIRECTIONAL ROOM MICROPHONE", (0.065, 0.083, 0.102), "microphone"),
    "gate": ("HUSH", "NOISE GATE", (0.15, 0.21, 0.20), "pedal"),
    "compressor": ("RELAY", "STUDIO COMPRESSOR", (0.19, 0.23, 0.30), "pedal"),
    "drive": ("EMBER", "TUBE DISTORTION", (0.32, 0.085, 0.035), "pedal"),
    "transparent_overdrive": ("LUCENT", "TRANSPARENT OVERDRIVE", (0.25, 0.35, 0.42), "pedal"),
    "blues_overdrive": ("BRIAR", "BLUES OVERDRIVE", (0.53, 0.31, 0.12), "pedal"),
    "mid_boost_overdrive": ("KEYSTONE", "MID-BOOST OVERDRIVE", (0.14, 0.33, 0.22), "pedal"),
    "british_distortion": ("REDCREST", "BRITISH DISTORTION", (0.48, 0.075, 0.055), "pedal"),
    "hard_clip_distortion": ("RIVET", "HARD CLIPPING DISTORTION", (0.16, 0.19, 0.39), "pedal"),
    "modern_distortion": ("GRAVEMARK", "MODERN HIGH-GAIN DISTORTION", (0.20, 0.225, 0.27), "pedal"),
    "metal_distortion": ("SLAGLINE", "METAL DISTORTION", (0.245, 0.18, 0.27), "pedal"),
    "silicon_fuzz": ("QUILL", "SILICON FUZZ", (0.62, 0.49, 0.095), "pedal"),
    "germanium_fuzz": ("PATINA", "GERMANIUM FUZZ", (0.115, 0.32, 0.245), "pedal"),
    "octave_fuzz": ("HALATION", "OCTAVE FUZZ", (0.58, 0.54, 0.42), "pedal"),
    "tube_saturation": ("FILAMENT", "TUBE SATURATION", (0.40, 0.17, 0.105), "pedal"),
    "tape_saturation": ("OXIDE", "TAPE SATURATION", (0.275, 0.29, 0.16), "pedal"),
    "clean_crunch": ("DAYBREAK", "CLEAN-TO-CRUNCH DRIVE", (0.21, 0.24, 0.53), "pedal"),
    "optical_compressor": ("PHOSPHOR", "OPTICAL COMPRESSOR", (0.61, 0.48, 0.32), "pedal"),
    "fet_compressor": ("LATCH", "FET COMPRESSOR", (0.10, 0.30, 0.43), "pedal"),
    "guitar_sustainer": ("LONGLEAF", "GUITAR SUSTAINER", (0.24, 0.39, 0.17), "pedal"),
    "noise_suppressor": ("STILLWIRE", "NOISE SUPPRESSOR", (0.46, 0.43, 0.39), "pedal"),
    "volume_pedal": ("HEADLAND", "VOLUME PEDAL", (0.048, 0.22, 0.19), "pedal"),
    "expander": ("BREAKLINE", "DOWNWARD EXPANDER", (0.18, 0.25, 0.48), "pedal"),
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
    "transparent_overdrive": [("transparent_gain", "DRIVE"), ("transparent_tone", "TREBLE"),
                               ("transparent_blend", "BLEND"), ("transparent_level", "LEVEL")],
    "blues_overdrive": [("blues_gain", "DRIVE"), ("blues_body", "BODY"),
                        ("blues_tone", "TONE"), ("blues_level", "LEVEL")],
    "mid_boost_overdrive": [("mid_boost_drive", "DRIVE"), ("mid_boost_focus", "FOCUS"),
                            ("mid_boost_mids", "MIDS"), ("mid_boost_level", "LEVEL")],
    "british_distortion": [("british_drive", "DRIVE"), ("british_tight", "TIGHT"),
                           ("british_tone", "TONE"), ("british_level", "LEVEL")],
    "hard_clip_distortion": [("hard_clip_drive", "DRIVE"), ("hard_clip_filter", "FILTER"),
                             ("hard_clip_asymmetry", "ASYM"), ("hard_clip_level", "LEVEL")],
    "modern_distortion": [("modern_drive", "DRIVE"), ("modern_tight", "TIGHT"),
                          ("modern_contour", "CONTOUR"), ("modern_presence", "PRESENCE"), ("modern_level", "LEVEL")],
    "metal_distortion": [("metal_drive", "DRIVE"), ("metal_tight", "TIGHT"), ("metal_scoop_frequency", "MID FREQ"),
                         ("metal_scoop", "SCOOP"), ("metal_edge", "EDGE"), ("metal_level", "LEVEL")],
    "silicon_fuzz": [("silicon_fuzz_drive", "FUZZ"), ("silicon_fuzz_bias", "BIAS"),
                     ("silicon_fuzz_tone", "TONE"), ("silicon_fuzz_level", "LEVEL")],
    "germanium_fuzz": [("germanium_fuzz_drive", "FUZZ"), ("germanium_fuzz_temperature", "TEMP"),
                       ("germanium_fuzz_tone", "TONE"), ("germanium_fuzz_level", "LEVEL")],
    "octave_fuzz": [("octave_fuzz_drive", "FUZZ"), ("octave_fuzz_mix", "OCTAVE"),
                    ("octave_fuzz_tone", "TONE"), ("octave_fuzz_level", "LEVEL")],
    "tube_saturation": [("tube_saturation_drive", "DRIVE"), ("tube_saturation_bias", "BIAS"), ("tube_saturation_sag", "SAG"),
                         ("tube_saturation_tone", "TONE"), ("tube_saturation_level", "LEVEL")],
    "tape_saturation": [("tape_saturation_drive", "DRIVE"), ("tape_saturation_bump", "BUMP"),
                         ("tape_saturation_wear", "WEAR"), ("tape_saturation_level", "LEVEL")],
    "clean_crunch": [("clean_crunch_drive", "DRIVE"), ("clean_crunch_headroom", "HEADROOM"),
                     ("clean_crunch_tone", "TONE"), ("clean_crunch_level", "LEVEL")],
    "optical_compressor": [("opto_threshold", "THRESHOLD"), ("opto_attack", "ATTACK"),
                           ("opto_mix", "MIX"), ("opto_makeup", "MAKEUP")],
    "fet_compressor": [("fet_threshold", "THRESHOLD"), ("fet_ratio", "RATIO"), ("fet_attack", "ATTACK"),
                       ("fet_release", "RELEASE"), ("fet_mix", "MIX"), ("fet_makeup", "MAKEUP")],
    "guitar_sustainer": [("sustainer_sustain", "SUSTAIN"), ("sustainer_bloom", "BLOOM"),
                         ("sustainer_floor", "FLOOR"), ("sustainer_level", "LEVEL")],
    "noise_suppressor": [("suppress_hiss", "HISS"), ("suppress_hum", "HUM"),
                          ("suppress_floor", "FLOOR"), ("suppress_cutoff", "CUTOFF")],
    "expander": [("expander_threshold", "THRESHOLD"), ("expander_ratio", "RATIO"), ("expander_range", "RANGE"),
                 ("expander_attack", "ATTACK"), ("expander_release", "RELEASE")],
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
              "transparent_overdrive": "transparent_on",
              "blues_overdrive": "blues_on",
              "mid_boost_overdrive": "mid_boost_on",
              "british_distortion": "british_on",
              "hard_clip_distortion": "hard_clip_on",
              "modern_distortion": "modern_on",
              "metal_distortion": "metal_on",
              "silicon_fuzz": "silicon_fuzz_on",
              "germanium_fuzz": "germanium_fuzz_on",
              "octave_fuzz": "octave_fuzz_on",
              "tube_saturation": "tube_saturation_on",
              "tape_saturation": "tape_saturation_on",
              "clean_crunch": "clean_crunch_on",
              "optical_compressor": "opto_on",
              "fet_compressor": "fet_on",
              "guitar_sustainer": "sustainer_on",
              "noise_suppressor": "suppress_on", "volume_pedal": "volume_pedal_on", "expander": "expander_on",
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
                  "suppress_hum": ("OFF", "50", "60"),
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


def boutique_blues_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    vinyl = material("Forest green grained vinyl", (0.036, 0.092, 0.069), 0, 0.53, 76, 0.25)
    grille = material("Olive and flax grille cloth", (0.090, 0.098, 0.062), 0, 0.73, 39, 0.68, True, 0.035)
    walnut = material("Satin walnut fascia", (0.119, 0.048, 0.021), 0, 0.43, 44, 0.19)
    ink = material("Dark brown panel lettering", (0.015, 0.010, 0.007), 0, 0.65)
    lens = material("Amber power jewel", (0.25, 0.051, 0.014), 0.12, 0.24)
    box("Green vinyl enclosure", (0, 0.045, 1.48), (8.36, 1.58, 2.49), vinyl, 0.19)
    box("Recessed baffle frame", (0, -0.768, 1.51), (7.99, 0.15, 2.23), black, 0.13)
    box("Walnut grille surround", (0, -0.859, 1.96), (7.66, 0.12, 1.31), walnut, 0.12)
    box("Woven grille", (0, -0.925, 1.96), (7.36, 0.065, 1.01), grille, 0.081)
    for x, width in ((-2.70, 1.78), (2.70, 1.78)):
        for z in (1.85, 2.10):
            box("Thin brass grille piping", (x, -0.963, z), (width, 0.033, 0.028), gold, 0.008)
    box("Walnut nameplate", (0, -0.977, 1.97), (3.02, 0.15, 0.75), walnut, 0.090)
    for x in (-1.29, 1.29):
        screw((x, -1.057, 1.97), steel, rubber, x)
    lettering("CYFRIN", (0, -1.059, 2.200), 0.080, cream)
    lettering(title, (0, -1.059, 1.949), 0.223, cream)
    lettering(subtitle, (0, -1.059, 1.751), 0.078, cream)

    box("Recessed control fascia", (0, -0.873, 0.874), (7.68, 0.18, 0.80), walnut, 0.080)
    box("Champagne control plate", (0, -0.967, 0.874), (7.45, 0.035, 0.70), surface, 0.048)
    face, z = -0.986, 0.797
    knobs = [*AMP_CONTROLS[:5], ("amp_bloom", "BLOOM"), *AMP_CONTROLS[5:]]
    controls = [control_mount(label, parameter, -2.72 + i * 0.718, z, face, 0.174,
                              (black, steel, ink, rubber, steel), exposed_shaft=True)
                for i, (parameter, label) in enumerate(knobs)]
    controls.append(amp_toggle("amp_fat", "FAT", 2.97, face, z, steel, rubber, ink, label_rise=0.28, on=False))
    controls.append(amp_toggle("amp_on", "POWER", 3.44, face, z, steel, rubber, ink, label_rise=0.28))
    ring("Power jewel bezel", (3.44, face - 0.024, 0.585), 0.064, 0.014, gold)
    cylinder("Power jewel", (3.44, face - 0.039, 0.585), 0.049, 0.038, lens)
    for side in (-1, 1):
        x = side * 3.94
        for corner_z in (0.40, 2.58):
            box("Brass corner protector", (x, -0.658, corner_z), (0.37, 0.43, 0.20), gold, 0.066)
            screw((x, -0.887, corner_z), steel, rubber, side * corner_z)
        box("Rubber isolation foot", (side * 3.33, 0.02, 0.181), (0.48, 0.82, 0.16), rubber, 0.049)
    handle(2.81, 2.18, gold, black)

    instrument = port("Instrument input", -3.45, face, z, steel, rubber)
    lettering("INPUT", (-3.45, face - 0.014, 1.077), 0.070, ink)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.86, 0, -0.51),
                [(-3.95, -1.34, 0.51), (-4.22, -1.27, 0.04), (-4.32, -1.20, -0.55)],
                1.18, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.75, 0.87, 0.72, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.72, 0, -0.69),
                [(4.17, 1.16, 0.27), (4.28, 0.99, -0.10), (4.33, 0.95, -0.55)],
                1.20, steel, rubber, jacket)
    return controls, None, (3.44, face - 0.068, 0.585, 0.092)


def boutique_melodic_lead_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    covering = material("Black cherry grained vinyl", (0.068, 0.023, 0.038), 0, 0.53, 74, 0.29)
    bronze = material("Aged bronze vent louvers", (0.21, 0.094, 0.053), 0.75, 0.40, 124, 0.15)
    mesh = material("Black expanded metal screen", (0.029, 0.024, 0.022), 0.56, 0.46, 42, 0.73, True, 0.036)
    ink = material("Dark grey silkscreen", (0.012, 0.012, 0.013), 0, 0.65)
    lens = material("Amber power jewel", (0.25, 0.051, 0.014), 0.12, 0.24)
    box("Cherry vinyl enclosure", (0, 0.055, 1.50), (8.36, 1.65, 2.54), covering, 0.175)
    box("Recessed black inner frame", (0, -0.787, 1.52), (7.94, 0.16, 2.24), black, 0.134)
    box("Central faceplate surround", (0, -0.906, 1.52), (4.91, 0.14, 2.16), bronze, 0.088)
    box("Brushed titanium control plate", (0, -0.986, 1.52), (4.76, 0.060, 2.00), surface, 0.065)
    box("Inset black nameplate", (0, -1.029, 2.264), (4.50, 0.024, 0.37), black, 0.045)
    lettering("CYFRIN", (-1.73, -1.046, 2.247), 0.088, cream)
    lettering(title, (-0.25, -1.046, 2.221), 0.159, cream)
    lettering(subtitle, (1.36, -1.046, 2.250), 0.061, cream)
    box("Panel separator", (0, -1.022, 1.260), (4.43, 0.012, 0.012), ink, 0.003)

    for side in (-1, 1):
        x = side * 3.17
        box("Bronze side vent surround", (x, -0.897, 1.607), (1.38, 0.15, 1.89), bronze, 0.12)
        box("Inset side mesh", (x, -0.977, 1.607), (1.22, 0.039, 1.70), mesh, 0.065)
        for row in range(6):
            z = 1.01 + row * 0.23
            louver = box("Angled bronze louver", (x, -1.014, z), (1.03, 0.075, 0.048), bronze, 0.015)
            louver.rotation_euler.y = side * math.radians(12)
        for z in (0.39, 2.61):
            box("Brushed corner shoe", (side * 3.94, -0.653, z), (0.38, 0.45, 0.20), steel, 0.067)
            screw((side * 3.94, -0.886, z), steel, black, side * z)
        box("Rubber isolation foot", (side * 3.44, 0.05, 0.174), (0.49, 0.91, 0.17), rubber, 0.048)
    handle(2.86, 2.14, bronze, black)

    face = -1.017
    top_row = [AMP_CONTROLS[0], ("amp_sustain", "SUSTAIN"), *AMP_CONTROLS[1:4]]
    controls = []
    for z, knobs in ((1.700, top_row), (0.800, AMP_CONTROLS[4:])):
        for i, (parameter, label) in enumerate(knobs):
            controls.append(control_mount(label, parameter, -1.80 + i * 0.90, z, face, 0.205,
                                          (black, steel, ink, rubber, steel), exposed_shaft=True))
    controls.append(amp_toggle("amp_silk", "SILK", 0.90, face, 0.800, steel, rubber, ink, on=False))
    controls.append(amp_toggle("amp_on", "POWER", 1.80, face, 0.800, steel, rubber, ink))
    ring("Power jewel bezel", (2.15, face - 0.024, 0.731), 0.069, 0.014, bronze)
    cylinder("Power jewel", (2.15, face - 0.039, 0.731), 0.055, 0.035, lens)

    instrument = port("Instrument input", -3.51, -0.972, 0.666, steel, rubber)
    lettering("INPUT", (-2.93, -0.997, 0.606), 0.086, cream)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.84, 0, -0.54),
                [(-3.98, -1.35, 0.36), (-4.21, -1.28, 0.01), (-4.37, -1.20, -0.55)],
                1.20, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.74, 0.89, 0.73, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.73, 0, -0.68),
                [(4.18, 1.17, 0.30), (4.30, 0.98, -0.09), (4.35, 0.91, -0.55)],
                1.20, steel, rubber, jacket)
    return controls, None, (2.15, face - 0.068, 0.731, 0.099)


def progressive_metal_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    graphite = material("Powder-coated graphite alloy", (0.030, 0.033, 0.039), 0.41, 0.52, 106, 0.20)
    cobalt = material("Anodized cobalt rail", (0.023, 0.10, 0.22), 0.69, 0.34, 112, 0.12)
    vent = material("Black woven vent screen", (0.016, 0.020, 0.025), 0.54, 0.44, 52, 0.71, True, 0.032)
    lens = material("Amber power jewel", (0.25, 0.051, 0.014), 0.12, 0.24)
    box("Low-profile rack enclosure", (0, 0.087, 1.35), (7.86, 1.82, 2.25), graphite, 0.10)
    box("Machined front housing", (0, -0.818, 1.34), (7.95, 0.26, 2.23), black, 0.093)
    box("Upper ventilation panel frame", (0, -0.964, 1.819), (7.58, 0.11, 0.98), graphite, 0.059)
    box("Chassis nameplate", (-2.57, -1.025, 1.819), (2.30, 0.045, 0.84), surface, 0.044)
    lettering("CYFRIN", (-2.57, -1.052, 2.049), 0.082, cream)
    lettering(title, (-2.57, -1.052, 1.807), 0.190, cream)
    lettering(subtitle, (-2.57, -1.052, 1.619), 0.067, cream)
    for bank in range(3):
        center = -0.55 + 1.71 * bank
        box("Air intake recess", (center, -1.025, 1.818), (1.60, 0.038, 0.77), vent, 0.061)
        for slot in range(8):
            x = center + (slot - 3.5) * 0.18
            bar = box("Chamfered vent bar", (x, -1.044, 1.818), (0.060, 0.064, 0.656), graphite, 0.025)
            bar.rotation_euler.y = math.radians(13)
    box("Full-width anodized rail", (0, -1.010, 1.288), (7.60, 0.053, 0.055), cobalt, 0.014)
    box("Recessed lower control panel", (0, -0.974, 0.832), (7.60, 0.085, 0.82), surface, 0.049)
    for side in (-1, 1):
        x = side * 4.055
        box("Rack mounting ear", (x, -0.953, 1.34), (0.55, 0.155, 2.21), graphite, 0.066)
        for z in (0.53, 2.15):
            box("Mounting slot bevel", (x + side * 0.084, -1.034, z), (0.27, 0.019, 0.115), black, 0.047)
            screw((x + side * 0.084, -1.050, z), steel, rubber, side * z)
        for z in (0.93, 1.75):
            box("Rack handle shoulder", (x - side * 0.04, -1.125, z), (0.142, 0.30, 0.155), steel, 0.047)
        box("Front rack pull", (x - side * 0.04, -1.268, 1.34), (0.16, 0.155, 0.94), graphite, 0.065)
        box("Bench isolation foot", (side * 3.25, 0.035, 0.153), (0.49, 0.91, 0.16), rubber, 0.047)

    face, z = -1.020, 0.791
    knobs = [AMP_CONTROLS[0], ("amp_low_drive", "LOW DRIVE"), *AMP_CONTROLS[1:]]
    controls = [control_mount(label, parameter, -2.64 + i * 0.670, z, face, 0.185,
                              (black, steel, cream, rubber, graphite), exposed_shaft=True)
                for i, (parameter, label) in enumerate(knobs)]
    controls.append(amp_toggle("amp_contour", "CONTOUR", 2.73, face, z, steel, rubber, cream, on=False))
    controls.append(amp_toggle("amp_on", "POWER", 3.35, face, z, steel, rubber, cream))
    ring("Power jewel bezel", (3.64, face - 0.024, z), 0.062, 0.013, steel)
    cylinder("Power jewel", (3.64, face - 0.039, z), 0.048, 0.036, lens)

    instrument = port("Instrument input", -3.40, face, z, steel, rubber)
    lettering("INPUT", (-3.40, face - 0.014, 1.080), 0.072, cream)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.84, 0, -0.54),
                [(-3.88, -1.35, 0.53), (-4.20, -1.30, 0.025), (-4.35, -1.18, -0.55)],
                1.20, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.73, 0.99, 0.68, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.73, 0, -0.68),
                [(4.17, 1.22, 0.26), (4.31, 1.01, -0.08), (4.36, 0.97, -0.55)],
                1.20, steel, rubber, jacket)
    return controls, None, (3.64, face - 0.067, z, 0.091)


def jazz_clean_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    ivory = material("Ivory pebble-grain vinyl", (0.59, 0.49, 0.33), 0, 0.49, 82, 0.28)
    wine = material("Wine-colored woven grille cloth", (0.075, 0.022, 0.038), 0, 0.74, 43, 0.70, True, 0.035)
    cap = material("Brushed brass knob cap", (0.46, 0.27, 0.091), 0.73, 0.37, 96, 0.13)
    lens = material("Amber power jewel", (0.25, 0.051, 0.014), 0.12, 0.24)
    box("Ivory rounded enclosure", (0, 0.045, 1.47), (8.36, 1.57, 2.56), ivory, 0.20)
    box("Recessed front baffle", (0, -0.764, 1.48), (7.96, 0.14, 2.25), black, 0.13)
    box("Control panel brass rim", (-1.46, -0.851, 1.49), (4.82, 0.12, 2.13), gold, 0.105)
    box("Wine enamel faceplate", (-1.46, -0.926, 1.49), (4.58, 0.10, 1.94), surface, 0.092)
    box("Lower control separator", (-1.43, -0.980, 1.36), (4.26, 0.022, 0.020), gold, 0.006)
    lettering("CYFRIN", (-0.16, -0.986, 2.18), 0.107, cream)
    lettering("CLEAN SERIES", (-0.16, -0.986, 2.013), 0.068, cream)
    for x in (-3.48, 0.54):
        screw((x, -0.980, 2.28), steel, black, x)

    box("Rounded vent surround", (2.39, -0.866, 1.49), (2.84, 0.13, 2.11), gold, 0.153)
    box("Inset textile grille", (2.39, -0.942, 1.49), (2.62, 0.07, 1.87), wine, 0.132)
    for z, width in ((2.11, 2.10), (1.96, 1.80), (0.99, 1.80), (0.84, 2.10)):
        box("Tapered brass grille trim", (2.39, -0.984, z), (width, 0.040, 0.028), gold, 0.010)
    box("Recessed badge backing", (2.39, -0.985, 1.49), (2.26, 0.085, 0.62), surface, 0.079)
    lettering(title, (2.39, -1.032, 1.504), 0.183, cream)
    lettering(subtitle, (2.39, -1.032, 1.344), 0.069, cream)

    for side in (-1, 1):
        x = side * 3.91
        for z in (0.39, 2.58):
            box("Polished corner shoe", (x, -0.649, z), (0.40, 0.47, 0.21), steel, 0.076)
            screw((x, -0.888, z), steel, black, side * z)
        box("Isolating rubber foot", (side * 3.35, 0.02, 0.157), (0.49, 0.82, 0.17), rubber, 0.047)
    handle(2.82, 2.14, gold, black)

    face = -0.979
    lower = [AMP_CONTROLS[4], ("amp_warmth", "WARMTH"), *AMP_CONTROLS[5:]]
    controls = []
    for z, knobs in ((1.85, AMP_CONTROLS[:4]), (0.89, lower)):
        for i, (parameter, label) in enumerate(knobs):
            controls.append(control_mount(label, parameter, -3.23 + i * 0.713, z, face, 0.185,
                                          (black, steel, cream, rubber, cap), exposed_shaft=True))
    controls.append(amp_toggle("amp_pad", "PAD", -0.34, face, 0.89, steel, rubber, cream, on=False))
    controls.append(amp_toggle("amp_on", "POWER", 0.32, face, 0.89, steel, rubber, cream))
    ring("Power jewel bezel", (0.32, face - 0.024, 0.604), 0.064, 0.014, gold)
    cylinder("Power jewel", (0.32, face - 0.039, 0.604), 0.048, 0.036, lens)

    instrument = port("Instrument input", -3.58, face, 0.57, steel, rubber)
    lettering("INPUT", (-3.07, face - 0.014, 0.546), 0.071, cream)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.84, 0, -0.54),
                [(-3.98, -1.35, 0.26), (-4.24, -1.28, 0.015), (-4.38, -1.20, -0.55)],
                1.20, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.74, 0.89, 0.69, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.73, 0, -0.68),
                [(4.18, 1.17, 0.26), (4.30, 0.98, -0.10), (4.35, 0.91, -0.55)],
                1.20, steel, rubber, jacket)
    return controls, None, (0.32, face - 0.067, 0.604, 0.092)


def acoustic_preamplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    aluminum = material("Brushed aluminum extrusion", (0.42, 0.43, 0.40), 0.77, 0.36, 112, 0.12)
    walnut = material("Satin walnut end cheeks", (0.158, 0.064, 0.026), 0, 0.42, 41, 0.19)
    lens = material("Amber power jewel", (0.25, 0.051, 0.014), 0.12, 0.24)
    box("Desktop preamp chassis", (0, 0.025, 1.31), (7.54, 1.45, 2.14), aluminum, 0.125)
    box("Recessed dark front frame", (0, -0.720, 1.31), (7.38, 0.12, 2.01), black, 0.10)
    box("Anodized green control face", (0, -0.797, 1.31), (7.16, 0.085, 1.83), surface, 0.085)
    box("Upper identification strip", (0, -0.849, 1.864), (6.93, 0.036, 0.53), black, 0.053)
    lettering("CYFRIN", (-2.79, -0.872, 1.833), 0.109, cream)
    lettering(title, (-0.46, -0.872, 1.788), 0.227, cream)
    lettering(subtitle, (1.80, -0.872, 1.839), 0.088, cream)
    box("Lower identification rule", (0, -0.848, 1.533), (6.78, 0.019, 0.020), aluminum, 0.006)
    for side in (-1, 1):
        x = side * 3.73
        box("Rounded walnut end cheek", (x, -0.035, 1.31), (0.44, 1.59, 2.14), walnut, 0.107)
        for z in (0.54, 2.09):
            screw((x, -0.833, z), steel, black, side * z)
        box("Desktop isolation foot", (side * 2.88, 0.05, 0.169), (0.54, 0.89, 0.16), rubber, 0.049)
    for x in (-3.27, 3.27):
        screw((x, -0.879, 2.015), steel, black, x)

    face, z = -0.843, 0.985
    knobs = [*AMP_CONTROLS[:4], ("amp_notch_frequency", "NOTCH FREQ"), *AMP_CONTROLS[4:]]
    controls = [control_mount(label, parameter, -2.61 + i * 0.587, z, face, 0.172,
                              (black, steel, cream, rubber, aluminum), exposed_shaft=True)
                for i, (parameter, label) in enumerate(knobs)]
    controls.append(amp_toggle("amp_notch", "NOTCH", 2.12, face, z, steel, rubber, cream, on=False))
    controls.append(amp_toggle("amp_on", "POWER", 2.64, face, z, steel, rubber, cream))
    ring("Power jewel bezel", (2.64, face - 0.024, 0.704), 0.062, 0.013, steel)
    cylinder("Power jewel", (2.64, face - 0.039, 0.704), 0.048, 0.035, lens)

    instrument = port("Instrument input", -3.18, face, z, steel, rubber)
    line_out = port("Line output", 3.18, face, z, steel, rubber)
    lettering("INPUT", (-3.18, face - 0.014, 1.263), 0.071, cream)
    lettering("LINE OUT", (3.18, face - 0.014, 1.263), 0.071, cream)
    jacket = cable_jacket()
    for name, socket, side in (("Instrument input cable", instrument, -1), ("Line output cable", line_out, 1)):
        audio_cable(name, socket, (0, -1, 0), (side * 0.83, 0, -0.56),
                    [(side * 3.75, -1.24, 0.64), (side * 4.16, -1.23, 0.19), (side * 4.34, -1.18, -0.55)],
                    1.15, steel, rubber, jacket)
    return controls, None, (2.64, face - 0.067, 0.704, 0.092)


def bass_amplifier(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    vinyl = material("Tobacco pebble-grain vinyl", (0.076, 0.050, 0.036), 0, 0.52, 79, 0.28)
    guard = material("Blackened die-cast grille", (0.029, 0.033, 0.036), 0.56, 0.52, 105, 0.15)
    grille = material("Dark woven vent screen", (0.028, 0.030, 0.032), 0.54, 0.49, 45, 0.68, True, 0.032)
    ink = material("Charcoal silkscreen", (0.012, 0.009, 0.007), 0, 0.65)
    lens = material("Amber power jewel", (0.25, 0.051, 0.014), 0.12, 0.24)
    box("Reinforced vinyl enclosure", (0, 0.064, 1.50), (8.38, 1.76, 2.56), vinyl, 0.166)
    box("Inset front chassis", (0, -0.833, 1.50), (7.98, 0.15, 2.27), black, 0.116)
    box("Control fascia frame", (0, -0.924, 1.990), (7.72, 0.127, 1.10), guard, 0.081)
    box("Brushed bronze control plate", (0, -0.996, 1.990), (7.49, 0.041, 0.94), surface, 0.060)
    box("Anodized lower vent frame", (0, -0.926, 0.863), (7.73, 0.134, 0.98), guard, 0.094)
    box("Inset vent backing", (0, -0.996, 0.863), (7.42, 0.041, 0.79), grille, 0.063)
    for side in (-1, 1):
        for z in (0.63, 0.816, 1.002, 1.188):
            box("Cast cooling louver", (side * 2.49, -1.026, z), (2.33, 0.088, 0.052), guard, 0.020)
        x = side * 3.93
        for z in (0.38, 2.60):
            box("Wraparound reinforced corner", (x, -0.693, z), (0.46, 0.47, 0.24), guard, 0.070)
            screw((x, -0.937, z), steel, black, side * z)
        box("Wide isolation foot", (side * 3.32, 0.055, 0.154), (0.58, 0.93, 0.167), rubber, 0.047)
    box("Center badge frame", (0, -1.006, 0.89), (2.48, 0.13, 0.80), guard, 0.084)
    box("Inset bronze nameplate", (0, -1.077, 0.89), (2.21, 0.044, 0.60), surface, 0.052)
    lettering("CYFRIN", (0, -1.101, 1.062), 0.075, ink)
    lettering(title, (0, -1.101, 0.881), 0.161, ink)
    lettering(subtitle, (0, -1.101, 0.738), 0.072, ink)
    handle(2.86, 2.42, steel, black)

    face, z = -1.020, 1.973
    knobs = [AMP_CONTROLS[0], ("amp_drive_blend", "DRIVE BLEND"), *AMP_CONTROLS[1:]]
    controls = [control_mount(label, parameter, -2.68 + i * 0.670, z, face, 0.189,
                              (black, steel, ink, rubber, steel), exposed_shaft=True)
                for i, (parameter, label) in enumerate(knobs)]
    controls.append(amp_toggle("amp_deep", "DEEP", 2.77, face, z, steel, rubber, ink, on=False))
    controls.append(amp_toggle("amp_on", "POWER", 3.34, face, z, steel, rubber, ink))
    ring("Power jewel bezel", (3.34, face - 0.024, 1.663), 0.066, 0.013, gold)
    cylinder("Power jewel", (3.34, face - 0.039, 1.663), 0.052, 0.038, lens)

    instrument = port("Instrument input", -3.42, face, z, steel, rubber)
    lettering("INPUT", (-3.42, face - 0.014, 2.265), 0.074, ink)
    jacket = cable_jacket()
    audio_cable("Instrument input cable", instrument, (0, -1, 0), (-0.83, 0, -0.56),
                [(-3.88, -1.37, 1.63), (-4.20, -1.29, 1.14), (-4.36, -1.21, -0.55)],
                1.20, steel, rubber, jacket)
    speaker = port("Rear speaker output", 3.74, 0.98, 0.68, steel, rubber, axis=(0, 1, 0))
    audio_cable("Speaker lead", speaker, (0, 1, 0), (0.73, 0, -0.68),
                [(4.18, 1.23, 0.25), (4.31, 1.00, -0.10), (4.36, 0.97, -0.55)],
                1.24, steel, rubber, jacket)
    return controls, None, (3.34, face - 0.068, 1.663, 0.095)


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


def speaker_surfaces():
    paper = material("Textured speaker paper", (0.047, 0.047, 0.043), 0, 0.74, 100, 0.25)
    dust = material("Woven dust cap", (0.026, 0.027, 0.026), 0, 0.77, 53, 0.40, True, 0.018)
    rim = material("Blackened speaker surrounds", (0.065, 0.070, 0.076), 0.48, 0.42, 105, 0.14)
    return paper, dust, rim


def speaker_driver(x, z, seat, scale, paper, dust, rim, rubber):
    cylinder("Driver mounting gasket", (x, seat, z), 0.525 * scale, 0.065, rubber)
    ring("Rolled outer driver frame", (x, seat - 0.038, z), 0.492 * scale, 0.022, rim)
    ring("Cone suspension", (x, seat - 0.054, z), 0.451 * scale, 0.024, rubber)
    segments = 64
    profile = ((0.160, 0.041), (0.239, 0.050), (0.344, 0.063), (0.437, 0.069))
    vertices = [(x + scale * radius * math.cos(step * math.tau / segments), seat - depth,
                 z + scale * radius * math.sin(step * math.tau / segments))
                for radius, depth in profile for step in range(segments)]
    faces = [(row * segments + step, (row + 1) * segments + step,
              (row + 1) * segments + (step + 1) % segments, row * segments + (step + 1) % segments)
             for row in range(len(profile) - 1) for step in range(segments)]
    mesh = bpy.data.meshes.new("Pressed paper cone")
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(paper)
    cone = bpy.data.objects.new("Speaker cone", mesh)
    bpy.context.collection.objects.link(cone)
    for face in mesh.polygons:
        face.use_smooth = True
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=1, location=(x, seat - 0.050, z))
    dome = bpy.context.object
    dome.name = "Low-profile dust cap"
    dome.scale = (0.166 * scale, 0.053, 0.166 * scale)
    dome.data.materials.append(dust)
    for face in dome.data.polygons:
        face.use_smooth = True


def bass_cabinet(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    paper, dust, rim = speaker_surfaces()
    box("Sealed plywood cabinet", (0, 0.09, 2.72), (3.32, 1.62, 5.20), black, 0.155)
    box("Recessed front baffle frame", (0, -0.73, 2.74), (3.02, 0.11, 4.89), rim, 0.093)
    box("Textile-covered baffle", (0, -0.794, 2.72), (2.86, 0.056, 4.66), cloth, 0.072)
    for x in (-0.633, 0.633):
        for z in (0.86, 1.93, 3.00, 4.07):
            speaker_driver(x, z, -0.837, 1.0, paper, dust, rim, rubber)
    box("Anodized model badge", (0, -0.862, 4.770), (2.22, 0.082, 0.35), surface, 0.045)
    lettering(title, (0, -0.906, 4.766), 0.158, cream)
    lettering(subtitle, (0, -0.906, 4.641), 0.066, cream)
    for side in (-1, 1):
        for z in (0.21, 5.20):
            box("Stacking corner cap", (side * 1.52, -0.579, z), (0.31, 0.40, 0.22), rim, 0.070)
            screw((side * 1.52, -0.790, z), steel, black, side * z)
        box("Cabinet isolation foot", (side * 1.20, 0.00, 0.10), (0.45, 0.82, 0.18), rubber, 0.065)


def open_back_cabinet(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    fabric = material("Tobacco cotton twill", (0.28, 0.128, 0.040), 0, 0.74, 42, 0.64, True, 0.036)
    piping = material("Antique ivory piping", (0.55, 0.42, 0.25), 0, 0.47)
    paper, dust, rim = speaker_surfaces()

    for side in (-1, 1):
        box("Wrapped side wall", (side * 1.941, -0.01, 1.59), (0.25, 1.52, 2.81), fabric, 0.098)
        box("Wrapped top or bottom", (0, -0.01, 1.59 + side * 1.411), (4.13, 1.52, 0.27), fabric, 0.099)
        box("Rear panel beside the open section", (0, 0.74, 1.58 + side * 1.035), (3.77, 0.14, 0.58), black, 0.028)
        box("Rubber isolation foot", (side * 1.60, 0, 0.091), (0.48, 0.75, 0.15), rubber, 0.05)
        for z in (0.25, 2.93):
            box("Rounded corner guard", (side * 1.945, -0.681, z), (0.29, 0.26, 0.235), rim, 0.07)
            screw((side * 1.96, -0.820, z), steel, black, side * z)

    box("Ivory welt around the baffle", (0, -0.730, 1.59), (3.86, 0.13, 2.65), piping, 0.081)
    box("Dark basket weave baffle", (0, -0.789, 1.59), (3.77, 0.09, 2.56), cloth, 0.066)
    speaker_driver(0, 1.39, -0.860, 1.83, paper, dust, rim, rubber)
    for x in (-0.638, 0.638):
        for z in (0.752, 2.028):
            screw((x, -0.903, z), rim, rubber, x * z)

    for side in (-1, 1):
        for z in (0.91, 1.02, 1.13):
            box("Satin trim", (side * 1.46, -0.843, z), (0.39, 0.032, 0.028), gold, 0.010)
    box("Burgundy enamel badge", (0, -0.856, 2.594), (2.43, 0.077, 0.41), surface, 0.056)
    lettering(title, (0, -0.898, 2.642), 0.188, cream)
    lettering(subtitle, (0, -0.898, 2.505), 0.065, cream)
    handle(3.125, 1.59, steel, black)


def speaker_grille(width, height, y, z, surface):
    grille = bpy.data.curves.new("Crossed steel grille wires", "CURVE")
    grille.dimensions = "3D"
    grille.bevel_depth = 0.0019
    grille.bevel_resolution = 2
    grille.materials.append(surface)

    def wire(start, end):
        spline = grille.splines.new("POLY")
        spline.points.add(1)
        spline.points[0].co = (*start, 1)
        spline.points[1].co = (*end, 1)

    spacing = 0.016
    columns = int(width / (2 * spacing))
    rows = int(height / (2 * spacing))
    for i in range(-columns, columns + 1):
        x = i * spacing
        wire((x, y, z - height / 2), (x, y, z + height / 2))
    for i in range(-rows, rows + 1):
        row = z + i * spacing
        wire((-width / 2, y - 0.004, row), (width / 2, y - 0.004, row))
    bpy.context.collection.objects.link(bpy.data.objects.new("Protective wire grille", grille))


def twin_cabinet(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    vinyl = material("Oxblood pebble-grain vinyl", (0.103, 0.019, 0.024), 0, 0.55, 78, 0.32)
    guard = material("Blackened corner hardware", (0.040, 0.043, 0.047), 0.62, 0.44, 110, 0.13)
    mesh = material("Dark bronze grille wire", (0.051, 0.042, 0.033), 0.38, 0.68)
    paper, dust, rim = speaker_surfaces()
    box("Closed plywood enclosure", (0, 0.055, 1.48), (5.34, 1.64, 2.65), vinyl, 0.145)
    box("Inset black baffle", (0, -0.772, 1.48), (4.96, 0.139, 2.32), black, 0.08)
    box("Damped baffle face", (0, -0.858, 1.48), (4.81, 0.052, 2.15), cloth, 0.06)
    for side in (-1, 1):
        speaker_driver(side * 1.115, 1.33, -0.895, 1.67, paper, dust, rim, rubber)
        box("Vertical grille rail", (side * 2.429, -1.019, 1.48), (0.105, 0.29, 2.24), guard, 0.032)
        box("Horizontal grille rail", (0, -1.019, 1.48 + side * 1.094), (4.89, 0.29, 0.105), guard, 0.032)
        box("Brass grille seam", (0, -1.172, 1.48 + side * 1.095), (4.79, 0.04, 0.027), gold, 0.012)
        box("Cabinet foot", (side * 2.008, 0.07, 0.088), (0.55, 0.83, 0.15), rubber, 0.047)
        for z in (0.255, 2.707):
            box("Wraparound metal corner", (side * 2.531, -0.656, z), (0.28, 0.28, 0.25), guard, 0.075)
            screw((side * 2.539, -0.806, z), steel, black, side * z)
    speaker_grille(4.78, 2.12, -1.066, 1.48, mesh)
    box("Brushed badge", (0, -1.111, 2.28), (2.28, 0.096, 0.39), surface, 0.051)
    lettering(title, (0, -1.163, 2.33), 0.179, cream)
    lettering(subtitle, (0, -1.163, 2.196), 0.059, cream)
    handle(2.814, 1.85, steel, black)
    box("Rear recessed jack plate", (0, 0.878, 1.43), (0.71, 0.046, 0.45), guard, 0.057)
    port("Speaker input", 0, 0.917, 1.43, steel, rubber, axis=(0, 1, 0))


def stacked_open_back_cabinet(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    vinyl = material("Sage pebble-grain vinyl", (0.116, 0.177, 0.142), 0, 0.54, 86, 0.29)
    trim = material("Bone piping", (0.57, 0.49, 0.33), 0, 0.50)
    paper, dust, rim = speaker_surfaces()

    for side in (-1, 1):
        box("Wrapped side wall", (side * 1.445, 0.005, 2.045), (0.24, 1.47, 3.58), vinyl, 0.093)
        box("Wrapped end rail", (0, 0.005, 2.045 + side * 1.88), (3.13, 1.47, 0.23), vinyl, 0.092)
        box("Rear panel beside the open section", (0, 0.738, 2.045 + side * 1.41), (2.70, 0.14, 0.83), black, 0.031)
        box("Rubber isolation foot", (side * 1.05, 0.026, 0.086), (0.43, 0.77, 0.16), rubber, 0.041)
        for z in (0.237, 3.853):
            box("Rounded corner guard", (side * 1.487, -0.649, z), (0.24, 0.27, 0.23), rim, 0.066)
            screw((side * 1.489, -0.795, z), steel, black, side * z)

    box("Ivory welt around the baffle", (0, -0.712, 2.045), (2.92, 0.13, 3.65), trim, 0.086)
    box("Inset woven baffle", (0, -0.772, 2.045), (2.83, 0.098, 3.54), cloth, 0.084)
    for z in (1.09, 3.00):
        speaker_driver(0, z, -0.854, 1.46, paper, dust, rim, rubber)
        for side in (-1, 1):
            screw((side * 0.727, -0.896, z), steel, black, side * z)

    box("Satin badge rail", (0, -0.842, 2.045), (2.79, 0.09, 0.375), steel, 0.04)
    box("Inset enamel badge", (0, -0.895, 2.045), (2.54, 0.049, 0.303), surface, 0.041)
    lettering(title, (0, -0.922, 2.062), 0.165, cream)
    lettering(subtitle, (0, -0.922, 1.978), 0.061, cream)
    handle(4.042, 1.57, steel, black)
    box("Rear speaker jack plate", (0, 0.816, 0.72), (0.65, 0.04, 0.32), rim, 0.042)
    port("Speaker input", 0, 0.859, 0.72, steel, rubber, axis=(0, 1, 0))


def practice_cabinet(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    vinyl = material("Navy leatherette", (0.025, 0.052, 0.089), 0, 0.56, 93, 0.25)
    mesh = material("Dark woven grille wire", (0.054, 0.052, 0.046), 0.38, 0.62)
    paper, dust, rim = speaker_surfaces()
    box("Compact closed plywood shell", (0, 0.06, 1.48), (3.30, 1.40, 2.65), vinyl, 0.16)
    box("Recessed front assembly", (0, -0.643, 1.48), (3.01, 0.13, 2.34), black, 0.101)
    box("Woven baffle", (0, -0.708, 1.20), (2.86, 0.074, 1.86), cloth, 0.081)
    speaker_driver(0, 1.19, -0.768, 1.50, paper, dust, rim, rubber)
    for side in (-1, 1):
        box("Grille side rail", (side * 1.407, -0.801, 1.20), (0.104, 0.25, 1.93), rim, 0.035)
        box("Grille end rail", (0, -0.801, 1.20 + side * 0.918), (2.85, 0.25, 0.10), rim, 0.035)
        box("Isolation foot", (side * 1.14, 0.095, 0.092), (0.43, 0.68, 0.17), rubber, 0.046)
        for z in (0.253, 2.708):
            box("Corner protector", (side * 1.52, -0.549, z), (0.29, 0.269, 0.234), rim, 0.063)
            screw((side * 1.53, -0.699, z), steel, black, side * z)
    speaker_grille(2.73, 1.79, -0.894, 1.20, mesh)
    box("Brass badge rail", (0, -0.751, 2.401), (2.81, 0.083, 0.449), gold, 0.054)
    box("Recessed nameplate", (0, -0.798, 2.401), (2.58, 0.042, 0.340), surface, 0.041)
    lettering(title, (0, -0.823, 2.434), 0.171, cream)
    lettering(subtitle, (0, -0.823, 2.315), 0.067, cream)
    handle(2.818, 1.43, steel, black)
    box("Rear jack plate", (0, 0.766, 1.33), (0.64, 0.04, 0.40), rim, 0.041)
    port("Speaker input", 0, 0.811, 1.33, steel, rubber, axis=(0, 1, 0))


def compact_open_back_cabinet(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    vinyl = material("Ivory pebble-grain vinyl", (0.45, 0.41, 0.34), 0, 0.55, 88, 0.22)
    rail = material("Charcoal grille frame", (0.035, 0.033, 0.029), 0.42, 0.46, 107, 0.12)
    wire = material("Warm grey grille wire", (0.064, 0.052, 0.040), 0.37, 0.67)
    paper, dust, rim = speaker_surfaces()

    for side in (-1, 1):
        box("Wrapped side wall", (side * 1.81, 0.022, 1.503), (0.26, 1.45, 2.41), vinyl, 0.094)
        box("Wrapped end rail", (0, 0.022, 1.503 + side * 1.205), (3.88, 1.45, 0.23), vinyl, 0.094)
        box("Grille side rail", (side * 1.738, -0.808, 1.50), (0.104, 0.25, 2.23), rail, 0.035)
        box("Grille end rail", (0, -0.808, 1.50 + side * 1.075), (3.56, 0.25, 0.099), rail, 0.035)
        box("Isolation foot", (side * 1.35, 0.06, 0.092), (0.46, 0.77, 0.17), rubber, 0.049)
        for z in (0.275, 2.73):
            box("Nickel corner cap", (side * 1.823, -0.579, z), (0.28, 0.29, 0.26), steel, 0.071)
            screw((side * 1.832, -0.735, z), steel, black, side * z)

    box("Upper rear panel", (0, 0.742, 2.298), (3.52, 0.126, 0.83), black, 0.029)
    box("Lower rear panel", (0, 0.742, 0.722), (3.52, 0.126, 0.92), black, 0.029)
    box("Recessed woven baffle", (0, -0.711, 1.50), (3.48, 0.101, 2.19), cloth, 0.061)
    speaker_driver(0.24, 1.375, -0.791, 1.58, paper, dust, rim, rubber)
    speaker_grille(3.40, 2.10, -0.903, 1.50, wire)
    box("Vertical grille trim", (-1.48, -0.933, 1.50), (0.095, 0.058, 2.082), gold, 0.023)
    box("Inset oxblood badge", (-0.687, -0.958, 2.298), (1.44, 0.085, 0.369), surface, 0.048)
    lettering(title, (-0.687, -1.005, 2.337), 0.159, cream)
    lettering(subtitle, (-0.687, -1.005, 2.209), 0.047, cream)
    handle(2.819, 1.58, steel, black)
    box("Rear speaker jack plate", (0.78, 0.815, 0.73), (0.59, 0.041, 0.39), rim, 0.041)
    port("Speaker input", 0.78, 0.864, 0.73, steel, rubber, axis=(0, 1, 0))


def four_speaker_cabinet(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    vinyl = material("Tobacco pebble-grain vinyl", (0.167, 0.082, 0.035), 0, 0.55, 76, 0.29)
    frame = material("Dark bronze grille frame", (0.056, 0.040, 0.027), 0.52, 0.47, 93, 0.15)
    wire = material("Dark grille wire", (0.049, 0.047, 0.042), 0.41, 0.69)
    paper, dust, rim = speaker_surfaces()

    for side in (-1, 1):
        box("Wrapped plywood side", (side * 2.052, 0.024, 2.044), (0.27, 1.65, 3.51), vinyl, 0.096)
        box("Wrapped plywood end", (0, 0.024, 2.044 + side * 1.775), (4.37, 1.65, 0.25), vinyl, 0.093)
        box("Rear panel beside the open section", (0, 0.855, 2.044 + side * 1.365), (3.97, 0.152, 0.93), black, 0.034)
        box("Isolation foot", (side * 1.572, 0.075, 0.09), (0.53, 0.81, 0.17), rubber, 0.057)
        for z in (0.273, 3.813):
            box("Stacking corner guard", (side * 2.045, -0.71, z), (0.31, 0.29, 0.25), rim, 0.074)
            screw((side * 2.049, -0.865, z), steel, black, side * z)

    box("Brass welt", (0, -0.792, 2.04), (4.14, 0.19, 3.54), gold, 0.094)
    box("Recessed woven baffle", (0, -0.862, 2.04), (4.00, 0.10, 3.44), cloth, 0.062)
    for x in (-0.845, 0.845):
        for z in (1.19, 2.88):
            speaker_driver(x, z, -0.926, 1.46, paper, dust, rim, rubber)

    for side in (-1, 1):
        box("Vertical grille rail", (side * 1.98, -0.94, 2.04), (0.08, 0.25, 3.44), frame, 0.027)
        box("Horizontal grille rail", (0, -0.94, 2.04 + side * 1.70), (4.00, 0.25, 0.08), frame, 0.027)
    speaker_grille(3.92, 3.33, -1.044, 2.04, wire)
    box("Center brace", (0, -1.075, 2.04), (3.91, 0.044, 0.055), frame, 0.016)
    box("Enamel maker plate", (0, -1.108, 2.04), (2.31, 0.088, 0.342), surface, 0.048)
    lettering(title, (0, -1.156, 2.073), 0.146, cream)
    lettering(subtitle, (0, -1.156, 1.971), 0.060, cream)
    handle(3.942, 1.72, steel, black)
    box("Rear speaker jack plate", (0.91, 0.941, 0.71), (0.64, 0.04, 0.38), rim, 0.046)
    port("Speaker input", 0.91, 0.985, 0.71, steel, rubber, axis=(0, 1, 0))


def pedal_connections(width, top, jack_z, black, steel, rubber, cream, label_inset=0.29):
    jacket = cable_jacket()
    for name, side in (("Output", -1), ("Input", 1)):
        axis = (side, 0, 0)
        socket = port(f"{name} jack", side * (width / 2 + 0.02), 0.035, jack_z, steel, rubber, axis=axis)
        audio_cable(f"{name} patch cable", socket, axis, (0, 0, -1), (),
                    1.38, steel, rubber, jacket, jacket_radius=0.048)
    lettering("OUT", (-width / 2 + label_inset, -0.499, jack_z + 0.12), 0.071, cream)
    lettering("IN", (width / 2 - label_inset + 0.02, -0.499, jack_z + 0.12), 0.071, cream)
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



def rocker_pedal(asset_id, title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    volume = asset_id == "volume_pedal"
    width, top = (3.04 if volume else 2.84), 4.68
    rail = width / 2 - 0.365
    box("Rubber isolation base", (0, 0.48, 2.40), (width - 0.045, 0.22, 4.51), rubber, 0.16)
    box("Cast treadle chassis", (0, 0.03, 2.415), (width, 0.96, 4.53), surface, 0.18)
    box("Lower switch deck", (0, -0.459, 0.75), (2.57, 0.065, 0.94), black, 0.10)
    box("Recessed rocker well", (0, -0.484, 2.78), (2.24, 0.063, 3.61), black, 0.17)
    for side in (-1, 1):
        box("Rocker support rail", (side * rail, -0.534, 2.77), (0.13, 0.19, 3.22), steel if volume else surface, 0.049)
        pivot = cylinder("Rocker pivot cap", (side * (rail + 0.029), -0.548, 2.79), 0.14, 0.073, steel, front=False)
        pivot.rotation_euler.y = math.pi / 2
        for z in (0.53, 4.39):
            screw((side * (rail + 0.095), -0.506, z), steel, black, z)

    pedal_connections(width, top, 3.52, black, steel, rubber, cream, label_inset=0.17 if volume else 0.29)
    switch, indicator = pedal_footswitch(asset_id, 0.84, 0.63, 0.84, steel, cream)

    treadle_z = 2.84
    badge_z = 3.28 if volume else 2.80
    treadle = [
        box("Cast rocker plate", (0, -0.658, treadle_z), (1.73, 0.24, 3.18), black, 0.13),
        box("Rubber tread pad", (0, -0.796, treadle_z), (1.59, 0.089, 3.02), rubber, 0.12),
        box("Model badge", (0, -0.845, badge_z), (1.38, 0.024, 0.55), surface if volume else gold, 0.055),
        lettering(title, (0, -0.865, badge_z + 0.08), 0.175, cream),
        lettering(subtitle, (0, -0.865, badge_z - 0.13), 0.089, cream),
    ]
    for index in range(14):
        z = 1.50 + index * 0.206
        if abs(z - badge_z) > 0.32:
            if volume:
                for side in (-1, 1):
                    treadle.append(box("Split grip rib", (side * 0.365, -0.852, z), (0.63, 0.038, 0.107), rubber, 0.034))
            else:
                treadle.append(box("Molded grip rib", (0, -0.852, z), (1.42, 0.038, 0.107), rubber, 0.034))

    parameter = "volume_pedal_position" if volume else "wah_position"
    return [(parameter, "Position", (0, -0.8, treadle_z), 1.84, treadle, ("treadle", 3.30))], switch, indicator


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
    face_tint = {
        "blues_overdrive": (0.074, 0.027, 0.020),
        "mid_boost_overdrive": (0.021, 0.054, 0.043),
        "british_distortion": (0.051, 0.023, 0.016),
        "hard_clip_distortion": (0.025, 0.030, 0.062),
        "modern_distortion": (0.026, 0.043, 0.052),
        "metal_distortion": (0.046, 0.024, 0.041),
        "silicon_fuzz": (0.041, 0.045, 0.027),
        "germanium_fuzz": (0.061, 0.042, 0.025),
        "octave_fuzz": (0.026, 0.039, 0.069),
        "tube_saturation": (0.074, 0.028, 0.017),
        "tape_saturation": (0.045, 0.049, 0.025),
        "clean_crunch": (0.034, 0.042, 0.088),
        "optical_compressor": (0.078, 0.029, 0.043),
        "fet_compressor": (0.018, 0.031, 0.053),
        "guitar_sustainer": (0.031, 0.059, 0.035),
        "noise_suppressor": (0.045, 0.042, 0.061),
        "expander": (0.033, 0.054, 0.11),
    }.get(asset_id, (0.039, 0.034, 0.033))
    face_color = material("Satin pedal face inset", face_tint, 0.26, 0.39, 75, 0.08)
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

def cabinet_mic_stand(clamp, pivot, steel, black, rubber):
    boom = clamp - pivot
    arm = cylinder("Microphone boom", (pivot + clamp) / 2, 0.032, boom.length, steel, front=False)
    arm.rotation_euler = boom.to_track_quat("Z", "Y").to_euler()
    cylinder("Stand pivot", pivot, 0.076, 0.086, rubber)
    cylinder("Stand upright", (pivot.x, pivot.y, 1.333), 0.030, 2.132, steel, front=False)
    cylinder("Stand base", (pivot.x, pivot.y, 0.239), 0.246, 0.077, black, front=False)


CROSSBEAM_DYNAMIC_PLACEMENTS = {
    "coil_d1_crossbeam": (0.085, 0.04, -0.04, 0.65),
    "coil_d1_on_axis_crossbeam": (0.085, 0.0, 0.0, 0.65),
    "coil_d1_25cm_crossbeam": (0.25, 0.0, 0.0, -1.80),
    "coil_d1_25cm_edge_crossbeam": (0.25, -0.10, 0.0, -1.80),
}


def crossbeam_dynamic_microphone(title, subtitle, surface, black, steel, gold, cream, cloth, rubber, *, placement):
    # Match the DSP setback, lateral offset from the upper-left speaker, and aim.
    depth, offset, aim, stand_x = placement
    scale = 1.69 / 0.29
    capsule = Vector((-0.845 + offset * scale, -1.044 - depth * scale, 2.88))
    direction = Vector((aim, depth, 0)).normalized()
    grille = material("Satin dynamic microphone mesh", (0.27, 0.29, 0.30), 0.60, 0.40, 95, 0.5, True, 0.018)
    band = material("Blue anodised capsule band", (0.028, 0.125, 0.18), 0.50, 0.32)

    def barrel(name, offset, radius, length, finish):
        part = cylinder(name, capsule + direction * offset, radius, length, finish, front=False)
        part.rotation_euler = direction.to_track_quat("Z", "Y").to_euler()

    barrel(title + " capsule grille", 0.028, 0.136, 0.237, grille)
    barrel("Rounded grille rim", 0.127, 0.142, 0.058, steel)
    barrel("Identification band", -0.107, 0.127, 0.064, band)
    barrel("Cast microphone barrel", -0.368, 0.109, 0.492, surface)
    barrel("Microphone clamp", -0.454, 0.126, 0.125, rubber)
    barrel("XLR socket shell", -0.625, 0.084, 0.092, black)

    clamp = capsule - direction * 0.454
    pivot = Vector((stand_x, clamp.y - 0.11, 2.40))
    cabinet_mic_stand(clamp, pivot, steel, black, rubber)
    socket = capsule - direction * 0.667
    side = 1 if stand_x > capsule.x else -1
    cable_setback = (depth - 0.085) * scale
    audio_cable("Mic XLR cable", socket, -direction, (0.46 * side, -0.37, -0.81),
                [(stand_x - 0.15 * side, -2.52 - cable_setback, 2.13),
                 (stand_x - 0.26 * side, -2.47 - cable_setback, 1.24),
                 (stand_x - 0.05 * side, -2.36 - cable_setback, 0.17)],
                0.54, steel, rubber, cable_jacket(), jacket_radius=0.048)
    return capsule, 0.284


def crossbeam_ribbon_microphone(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    # Match the side-address ribbon's 18 cm setback and 4.5 cm inward offset.
    scale = 1.69 / 0.29
    capsule = Vector((-0.845 + 0.045 * scale, -1.044 - 0.18 * scale, 2.88))
    direction = Vector((-0.045, 0.18, 0)).normalized()
    grille = material("Nickel ribbon grille weave", (0.29, 0.27, 0.23), 0.59, 0.42, 110, 0.64, True, 0.016)
    inset = material("Bronze ribbon trim", (0.30, 0.18, 0.088), 0.68, 0.39, 105, 0.13)
    angle = math.atan2(-direction.x, direction.y)

    def housing(name, depth, z, size, finish, radius):
        part = box(name, capsule + direction * depth + Vector((0, 0, z)), size, finish, radius)
        part.rotation_euler.z = angle

    housing(title + " cast body", 0, -0.334, (0.46, 0.253, 0.43), surface, 0.060)
    housing("Ribbon grille frame", 0, 0.089, (0.509, 0.276, 0.68), steel, 0.063)
    for side in (-1, 1):
        housing("Recessed grille", side * 0.144, 0.089, (0.431, 0.03, 0.575), grille, 0.018)
        housing("Grille crossbar", side * 0.167, -0.162, (0.392, 0.035, 0.048), inset, 0.015)
    housing("Stand cradle", 0, -0.507, (0.48, 0.267, 0.118), rubber, 0.042)

    clamp = capsule + Vector((0.17, 0.0, -0.508))
    pivot = Vector((0.51, clamp.y - 0.15, 2.40))
    cabinet_mic_stand(clamp, pivot, steel, black, rubber)
    socket = capsule + Vector((0, 0, -0.565))
    cylinder("Bottom XLR shell", socket, 0.091, 0.11, black, front=False)
    audio_cable("Ribbon XLR cable", socket, (0, 0, -1), (0.32, -0.27, -0.91),
                [(-0.40, -2.34, 1.65), (-0.12, -2.38, 0.84), (-0.14, -2.25, 0.20)],
                0.54, steel, rubber, cable_jacket(), jacket_radius=0.048)
    return capsule, 0.509


def crossbeam_condenser_microphone(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    # Match the 18 cm setback and 5.1 cm inward offset from the upper-right driver.
    scale = 1.69 / 0.29
    capsule = Vector((0.845 - 0.051 * scale, -1.044 - 0.18 * scale, 2.88))
    aim = Vector((0.051, 0.18, 0)).normalized()
    across = Vector((aim.y, -aim.x, 0))
    grille = material("Brushed condenser headbasket mesh", (0.27, 0.29, 0.28), 0.63, 0.51, 86, 0.61, True, 0.02)

    def ringed_section(name, z, radius, length, finish):
        cylinder(name, capsule + Vector((0, 0, z)), radius, length, finish, front=False)

    ringed_section(title + " capsule basket", 0.07, 0.215, 0.63, grille)
    ringed_section("Rounded nickel headbasket cap", 0.396, 0.215, 0.086, steel)
    ringed_section("Headbasket collar", -0.245, 0.215, 0.089, steel)
    for side in (-1, 1):
        rail = box("Headbasket spine", capsule + across * (side * 0.205) + Vector((0, 0, 0.064)),
                   (0.044, 0.102, 0.635), steel, 0.017)
        rail.rotation_euler.z = math.atan2(across.y, across.x)
    ringed_section("Anodised condenser body", -0.48, 0.184, 0.406, surface)
    ringed_section("Satin body band", -0.55, 0.186, 0.045, gold)
    ringed_section("Stand clamp", -0.652, 0.205, 0.121, rubber)
    ringed_section("XLR shell", -0.754, 0.098, 0.129, black)

    clamp = capsule + Vector((-0.17, 0, -0.652))
    pivot = Vector((-0.47, clamp.y - 0.17, 2.40))
    cabinet_mic_stand(clamp, pivot, steel, black, rubber)
    socket = capsule + Vector((0, 0, -0.818))
    audio_cable("Condenser XLR cable", socket, (0, 0, -1), (0.47, -0.24, -0.85),
                [(0.84, -2.35, 1.48), (0.76, -2.39, 0.79), (0.58, -2.28, 0.20)],
                0.54, steel, rubber, cable_jacket(), jacket_radius=0.048)
    return capsule, 0.43


def crossbeam_room_microphone(title, subtitle, surface, black, steel, gold, cream, cloth, rubber):
    # Camera X is opposite the acoustic model's X. The capsule is 1.10 m in front
    # of the baffle, 10 cm left of center, and 21 cm above the driver midpoint.
    scale = 1.69 / 0.29
    capsule = Vector((-0.10 * scale, -1.044 - 1.10 * scale, 2.035 + 0.21 * scale))
    area("Room mic softbox", (-2.9, -10.7, 5.6), capsule, 440, 3.2, (1, 0.89, 0.75))
    area("Room mic fill", (2.4, -10.1, 2.9), capsule, 185, 3.0, (0.76, 0.85, 1))
    grille = material("Woven nickel room microphone mesh", (0.31, 0.32, 0.30), 0.65, 0.44, 110, 0.63, True, 0.017)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=32, radius=0.223, location=capsule)
    head = bpy.context.object
    head.name = title + " spherical grille"
    head.data.materials.append(grille)
    for polygon in head.data.polygons:
        polygon.use_smooth = True

    for name, z, radius, length, finish in (
        ("Grille seam", 0, 0.225, 0.025, steel),
        ("Grille collar", -0.212, 0.132, 0.095, steel),
        ("Powder-coated body", -0.482, 0.118, 0.498, surface),
        ("Identification band", -0.333, 0.120, 0.042, gold),
        ("Stand clip", -0.656, 0.145, 0.120, rubber),
        ("XLR socket shell", -0.764, 0.087, 0.138, black),
    ):
        cylinder(name, capsule + Vector((0, 0, z)), radius, length, finish, front=False)

    clamp = capsule + Vector((0.102, 0, -0.656))
    pivot = Vector((0.31, clamp.y + 0.26, 2.40))
    cabinet_mic_stand(clamp, pivot, steel, black, rubber)
    socket = capsule + Vector((0, 0, -0.833))
    audio_cable("Room mic XLR cable", socket, (0, 0, -1), (-0.22, 0.18, -0.96),
                [capsule + Vector((-0.17, 0.20, -1.77)), capsule + Vector((0.19, 0.32, -2.40)),
                 (0.12, capsule.y + 0.37, 0.19)],
                0.54, steel, rubber, cable_jacket(), jacket_radius=0.048)
    return capsule, 0.446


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
    if asset_id in ("anvil_cabinet", "kindling_cabinet", "lark_cabinet", "crossbeam_cabinet"):
        # Smooth the fine grille wires before the editor scales the sprite down.
        scene.cycles.pixel_filter_type = "GAUSSIAN"
        scene.cycles.filter_width = 3.5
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
    front_cabinet_frames = {
        "bedrock_cabinet": (0.60, 1.50, 2.69, 5.78),
        "bramble_cabinet": (0.70, 0.82, 1.71, 4.65),
        "anvil_cabinet": (0.79, 0.58, 1.56, 5.94),
        "windrow_cabinet": (0.63, 1.29, 2.17, 4.71),
        "kindling_cabinet": (0.65, 0.90, 1.55, 3.73),
        "lark_cabinet": (0.74, 0.76, 1.55, 4.43),
        "crossbeam_cabinet": (0.72, 0.94, 2.13, 4.90),
    }
    dynamic_placement = CROSSBEAM_DYNAMIC_PLACEMENTS.get(asset_id)
    overlay_for = "crossbeam_cabinet" if asset_id in (
        *CROSSBEAM_DYNAMIC_PLACEMENTS, "weft_r1_crossbeam", "folio_c1_crossbeam",
        "room_41_crossbeam") else None
    cabinet_frame = front_cabinet_frames.get(overlay_for or asset_id)
    if kind in ("knob", "toggle"):
        width, height = 256, 256
        aim = (0, 0, 0)
        camera_spot = (0, -12, 0)
    elif kind == "pedal":
        height = int(resolution * 0.83)
        width = int(height * (1.61 if asset_id == "ten_band_eq" else 1.22))
        aim = (0, -0.06, 2.42)
        camera_spot = (0, -14, 2.42)
    elif cabinet_frame:
        width_fraction, aspect, center, _ = cabinet_frame
        width = int(resolution * width_fraction)
        height = int(width * aspect)
        aim = (0, 0, center)
        camera_spot = (0, -14, center)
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
    if cabinet_frame:
        camera.data.ortho_scale = cabinet_frame[3]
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
    if asset_id in ("wah", "volume_pedal"):
        model = rocker_pedal
    mic_capsule = None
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
    elif asset_id == "juniper_amp":
        layout = boutique_blues_amplifier(title, subtitle, *surfaces)
    elif asset_id == "orison_amp":
        layout = boutique_melodic_lead_amplifier(title, subtitle, *surfaces)
    elif asset_id == "strata_amp":
        layout = progressive_metal_amplifier(title, subtitle, *surfaces)
    elif asset_id == "marlow_amp":
        layout = jazz_clean_amplifier(title, subtitle, *surfaces)
    elif asset_id == "alder_preamp":
        layout = acoustic_preamplifier(title, subtitle, *surfaces)
    elif asset_id == "trestle_amp":
        layout = bass_amplifier(title, subtitle, *surfaces)
    elif asset_id == "bedrock_cabinet":
        layout = bass_cabinet(title, subtitle, *surfaces)
    elif asset_id == "bramble_cabinet":
        layout = open_back_cabinet(title, subtitle, *surfaces)
    elif asset_id == "anvil_cabinet":
        layout = twin_cabinet(title, subtitle, *surfaces)
    elif asset_id == "windrow_cabinet":
        layout = stacked_open_back_cabinet(title, subtitle, *surfaces)
    elif asset_id == "kindling_cabinet":
        layout = practice_cabinet(title, subtitle, *surfaces)
    elif asset_id == "lark_cabinet":
        layout = compact_open_back_cabinet(title, subtitle, *surfaces)
    elif asset_id == "crossbeam_cabinet":
        layout = four_speaker_cabinet(title, subtitle, *surfaces)
    elif asset_id == "weft_r1_crossbeam":
        mic_capsule = crossbeam_ribbon_microphone(title, subtitle, *surfaces)
        layout = None
    elif asset_id == "folio_c1_crossbeam":
        mic_capsule = crossbeam_condenser_microphone(title, subtitle, *surfaces)
        layout = None
    elif asset_id == "room_41_crossbeam":
        mic_capsule = crossbeam_room_microphone(title, subtitle, *surfaces)
        layout = None
    elif dynamic_placement is not None:
        mic_capsule = crossbeam_dynamic_microphone(title, subtitle, *surfaces, placement=dynamic_placement)
        layout = None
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
    if overlay_for:
        manifest["overlayFor"] = overlay_for
    if mic_capsule is not None:
        manifest["capsule"] = anchor(*mic_capsule)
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
                spec.update(type="rotary", sprite="knob_brass.png" if asset_id in ("northwick_amp", "loxley_amp", "marlow_amp") else "knob.png")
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
    if manifest_path.exists():
        existing = json.loads(manifest_path.read_text())["hardware"]
        registry = {entry["id"]: entry for entry in existing if options.only or entry.get("source") == "imagegen"}
    for asset_id in options.only or GEAR:
        if registry.get(asset_id, {}).get("source") == "imagegen":
            continue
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
