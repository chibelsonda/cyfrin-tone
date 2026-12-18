"""Studio production layouts, in the original parameter order.

Columns are asset ID, portrait size, photographic finish, accent ink,
dial family, row counts (T for treadles, X for ten faders), and the original side connection set.
"""

# Body width relative to a ten-unit canvas. The visible face is 8.8 units tall.
WIDTHS = {"mini": 5.2, "classic": 6.0, "bank": 6.95}
MODELS = """
gate                   mini      graphite   b7cbc8   knurled    2     narrow
compressor             classic   steel      f2a751   silver     32    standard
drive                  classic   orange     ffd8a2   skirt      21    drive
equalizer              classic   denim      9ee6cf   trim       3     narrow
delay                  classic   plum       ffc78f   cap        12    narrow
reverb                 classic   green      f1ce85   ivory      3     narrow
chorus                 classic   ocean      b7e4dd   silver     22    standard
flanger                classic   navy       94cbee   gunmetal   32    standard
phaser                 classic   orange     f9c660   skirt      23    standard
tremolo                classic   claret     f1b68f   ivory      22    standard
harmonic_tremolo       classic   walnut     f6db99   pointer    4     standard
vibrato                classic   navy       f2ba95   fluted     21    narrow
rotary                 classic   moss       e2cb91   pointer    22    standard
vibe                   classic   plum       e2baff   chicken    22    standard
auto_pan               classic   denim      86ded7   trim       12    narrow
bucket_brigade         classic   green      f4c890   chicken    22    standard
tape_echo              classic   bronze     ffcd87   cap        33    standard
ping_pong              classic   denim      ff995d   silver     4     standard
reverse_delay          classic   ocean      72dacd   ivory      22    standard
multi_tap              classic   titanium   ffbd67   gunmetal   4     standard
ducking_delay          classic   navy       ff9260   fluted     23    standard
modulated_delay        classic   plum       b9a9fc   acrylic    32    standard
shimmer_delay          bank      moss       f0c170   silver     121   standard
room_reverb            bank      moss       e7d79f   knurled    343   wide
plate_reverb           bank      silver     273749   silver     343   wide
spring_reverb          bank      ruby       f6d7a5   ivory      343   wide
chamber_reverb         bank      walnut     a3e9d7   acrylic    343   wide
cathedral_reverb       bank      denim      f4cf79   pointer    334   wide
ambient_reverb         bank      navy       e3a5de   cap        343   wide
shimmer_reverb         bank      plum       98d5fa   acrylic    434   wide
reverse_reverb         bank      green      f0aa88   trim       434   wide
convolution_reverb     bank      smoke      e8bc83   gunmetal   343   wide
graphic_eq             bank      titanium   f4b679   trim       5     graphic_eq
ten_band_eq            bank      graphite   eeb263   trim       X     ten_band_eq
high_pass              mini      navy       b1e2ab   trim       11    narrow
low_pass               mini      graphite   ffa586   knurled    2     narrow
wah                    mini      walnut     efb265   pointer    T     wah
auto_wah               classic   moss       ebcd87   fluted     22    standard
envelope_filter        bank      denim      acd37f   cap        43    wide
resonant_filter        classic   walnut     79d3d7   silver     22    standard
acoustic_simulator     classic   ocean      f6db99   ivory      4     standard
transparent_overdrive  classic   navy       c7ece1   acrylic    22    standard
blues_overdrive        classic   moss       f4d5a1   chicken    22    standard
mid_boost_overdrive    classic   wine       fad675   ivory      31    standard
british_distortion     classic   graphite   f0c88a   pointer    22    standard
hard_clip_distortion   classic   smoke      ff8f46   gunmetal   22    standard
modern_distortion      classic   rust       ec7768   knurled    32    standard
metal_distortion       classic   copper     ed6642   gunmetal   33    standard
silicon_fuzz           classic   green      fbc77a   skirt      22    standard
germanium_fuzz         classic   ruby       ffca91   chicken    22    standard
octave_fuzz            bank      walnut     f7c575   ivory      121   standard
tube_saturation        classic   bronze     ffaf63   pointer    23    standard
tape_saturation        classic   bronze     f3d09b   cap        22    standard
clean_crunch           classic   ochre      56312a   skirt      22    standard
optical_compressor     classic   steel      e0dd8c   cap        22    standard
fet_compressor         classic   moss       f2bb80   silver     33    standard
guitar_sustainer       classic   graphite   e0c985   ivory      31    standard
noise_suppressor       classic   smoke      67cdc3   recess     22    standard
volume_pedal           mini      graphite   bdb6ac   fluted     T     volume_pedal
expander               classic   graphite   80d7ae   knurled    33    standard
limiter                classic   copper     eeae69   gunmetal   3     limiter
clean_boost            mini      copper     f9ce8e   pointer    1     narrow
analog_chorus          classic   ocean      c7efd1   ivory      22    standard
dimension_chorus       classic   steel      9ccfef   cap        3     narrow
through_zero_flanger   classic   orange     eb9fcc   gunmetal   4     standard
multi_stage_phaser     classic   navy       ffca77   knurled    33    wide
digital_delay          classic   navy       e3b166   trim       32    standard
tone_stack_eq          classic   navy       f5cf90   pointer    3     narrow
octaver                classic   plum       f0ad87   fluted     22    standard
pitch_shifter          classic   ocean      c5afed   knurled    12    narrow
detune                 classic   moss       b7ecf2   acrylic    3     standard
harmonizer             classic   ruby       f2c979   cap        21    narrow
expression_pitch       mini      ruby       f2a866   trim       T     expression_pitch
polyphonic_pitch       mini      denim      adcdf0   gunmetal   2     standard
freeze                 mini      ocean      b7ebfa   acrylic    2     wide
swell                  classic   orange     f7d79e   ivory      12    narrow
feedback_simulator     classic   rust       ffbb58   skirt      21    standard
guitar_synth           classic   plum       f8a167   fluted     4     wide
stereo_width           mini      navy       88d2d0   silver     1     narrow
phase_inverter         mini      graphite   eaa675   trim       2     standard
stereo_balance         mini      claret     fbbb97   cap        1     narrow
standard_gate          classic   graphite   9acbbc   fluted     33    standard_gate
hard_gate              bank      smoke      f07155   gunmetal   333   hard_gate
soft_gate              bank      plum       f0bfd2   cap        44    soft_gate
adaptive_gate          bank      navy       84c4f1   trim       443   adaptive_gate
studio_gate            bank      titanium   e3b166   silver     544   studio_gate
keyed_gate             bank      graphite   9edca6   knurled    443   keyed_gate
spectral_suppressor    bank      denim      bebcfc   trim       333   spectral_suppressor
redvale_drive_one      classic   ruby       f0be78   cap        21    narrow
redvale_drive_two      classic   ruby       f7bd69   cap        31    standard
redvale_chorus         classic   ruby       efcda3   cap        32    standard
"""
COLLECTION = {line.split()[0]: line.split()[1:] for line in MODELS.strip().splitlines()}
AMPLIFIERS = dict(
    amp="pointer",
    harbor_amp="ivory",
    sterling_amp="skirt",
    fieldnote_amp="chicken",
    ironwake_amp="gunmetal",
    crownline_amp="cap",
    rookwell_amp="knurled",
    northwick_amp="pointer",
    loxley_amp="pointer",
    juniper_amp="ivory",
    orison_amp="skirt",
    strata_amp="recess",
    marlow_amp="fluted",
    alder_preamp="silver",
    trestle_amp="cap",
    redvale_amp="knurled",
)

# The four original portraits and the compact sheet contain only production finishes.
ATLASES = {
    "portrait": (2, "silver graphite navy titanium"),
    "enclosures": (
        4,
        "copper claret plum ochre orange ruby ocean denim walnut wine bronze green steel smoke moss rust",
    ),
}

DIALS = "knurled silver chicken skirt fluted cap ivory gunmetal acrylic trim pointer recess".split()
# Cells in reading order. The second row of the first sheet holds the footswitch and pilot light.
OVERHEAD_PARTS = (
    "dial_top_ivory",
    "dial_top_skirt",
    "dial_top_silver",
    "mount_top_seat",
    "mount_top_button",
    "mount_top_lens",
)
OVERHEAD_DIALS = "knurled chicken gunmetal acrylic pointer recess".split()
GRIP_DIALS = "cap trim fluted".split()
FIXTURES = {
    "tread": (344, 400),
    "fader": (144, 64),
    "lever_up": (160, 180),
    "lever_down": (160, 180),
    "track": (36, 256),
}

# Split column of each lossless left/right cable pair and jack axis as a fraction
# of the original panel height. The two strips can have different widths.
CONNECTIONS = {
    "narrow": (323, 0.304),
    "standard": (280, 0.302),
    "wide": (244, 0.304),
    "drive": (329, 0.305),
    "graphic_eq": (240, 0.304),
    "ten_band_eq": (220, 0.305),
    "wah": (352, 0.284),
    "volume_pedal": (345, 0.282),
    "limiter": (87, 0.383),
    "standard_gate": (272, 0.305),
    "hard_gate": (278, 0.305),
    "soft_gate": (241, 0.305),
    "adaptive_gate": (241, 0.304),
    "studio_gate": (239, 0.304),
    "keyed_gate": (237, 0.305),
    "spectral_suppressor": (240, 0.304),
}
