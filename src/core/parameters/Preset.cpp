#include "core/parameters/Preset.h"
#include "features/neural-modeling/NamFile.h"

#include "features/amplifiers/AmpModel.h"
#include "features/presets/ArtistLeadPresets.h"
#include "features/presets/MelodicLeadPreset.h"
#include "features/presets/NoiseControlPresets.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace cyfrin
{
const std::array<Parameter, parameterCount> parameters {{
    { "input", "Input", "dB", -24, 18, 0, 0.1f },
    { "output", "Output", "dB", -36, 12, -3, 0.1f },
    { "mix", "Mix", "%", 0, 100, 100, 1 },
    { "bypass", "Global bypass", "", 0, 1, 0, 1, true },
    { "protection", "Output protection", "", 0, 1, 1, 1, true },
    { "gate_on", "Gate", "", 0, 1, 0, 1, true },
    { "gate_threshold", "Threshold", "dB", -90, -20, -64, 0.1f },
    { "gate_release", "Release", "ms", 35, 600, 160, 1 },
    { "comp_on", "Compressor", "", 0, 1, 0, 1, true },
    { "comp_threshold", "Threshold", "dB", -50, 0, -22, 0.1f },
    { "comp_ratio", "Ratio", ":1", 1, 12, 3, 0.1f },
    { "comp_attack", "Attack", "ms", 1, 80, 14, 0.1f },
    { "comp_release", "Release", "ms", 30, 550, 145, 1 },
    { "comp_makeup", "Makeup", "dB", 0, 18, 4, 0.1f },
    { "drive_on", "Overdrive", "", 0, 1, 1, 1, true },
    { "drive_gain", "Gain", "%", 0, 100, 36, 1 },
    { "drive_tone", "Tone", "%", 0, 100, 48, 1 },
    { "drive_level", "Level", "dB", -18, 12, 0, 0.1f },
    { "amp_on", "Amplifier", "", 0, 1, 1, 1, true },
    { "amp_gain", "Gain", "%", 0, 100, 45, 1 },
    { "amp_bass", "Bass", "dB", -12, 12, 1, 0.1f },
    { "amp_middle", "Middle", "dB", -12, 12, 3, 0.1f },
    { "amp_treble", "Treble", "dB", -12, 12, -1, 0.1f },
    { "amp_presence", "Presence", "dB", -9, 9, 1, 0.1f },
    { "amp_sag", "Sag", "%", 0, 100, 28, 1 },
    { "amp_master", "Master", "dB", -24, 6, -7, 0.1f },
    { "cab_on", "Cabinet", "", 0, 1, 1, 1, true },
    { "cab_low_cut", "Low cut", "Hz", 25, 250, 68, 1 },
    { "cab_high_cut", "High cut", "Hz", 2500, 14000, 6750, 1 },
    { "eq_on", "Parametric EQ", "", 0, 1, 0, 1, true },
    { "eq_frequency", "Frequency", "Hz", 60, 10000, 1200, 1 },
    { "eq_gain", "Gain", "dB", -18, 18, 2, 0.1f },
    { "eq_q", "Q", "", 0.3f, 6, 0.8f, 0.01f },
    { "delay_on", "Stereo Delay", "", 0, 1, 0, 1, true },
    { "delay_time", "Time", "ms", 35, 1500, 348, 1 },
    { "delay_feedback", "Feedback", "%", 0, 82, 30, 1 },
    { "delay_mix", "Mix", "%", 0, 70, 19, 1 },
    { "delay_sync", "Sync to tempo", "", 0, 1, 0, 1, true },
    { "delay_division", "Beat length", "", 0, 3, 0, 1 },
    { "reverb_on", "Hall Reverb", "", 0, 1, 0, 1, true },
    { "reverb_decay", "Decay", "s", 0.3f, 8, 2.4f, 0.1f },
    { "reverb_damping", "Damping", "Hz", 1000, 11000, 4200, 1 },
    { "reverb_mix", "Mix", "%", 0, 65, 15, 1 },
    { "nam_input", "Capture input", "dB", -24, 18, 0, 0.1f },
    { "nam_output", "Capture output", "dB", -24, 18, 0, 0.1f },
    { "branch_blend", "Parallel branch B", "%", 0, 100, 50, 1 },
    { "chorus_on", "Stereo Chorus", "", 0, 1, 0, 1, true },
    { "chorus_rate", "Rate", "Hz", 0.1f, 6, 0.85f, 0.01f },
    { "chorus_depth", "Depth", "%", 0, 100, 45, 1 },
    { "chorus_width", "Width", "%", 0, 100, 75, 1 },
    { "chorus_mix", "Mix", "%", 0, 100, 38, 1 },
    { "flanger_on", "Stereo Flanger", "", 0, 1, 0, 1, true },
    { "flanger_rate", "Rate", "Hz", 0.05f, 4, 0.35f, 0.01f },
    { "flanger_depth", "Depth", "%", 0, 100, 65, 1 },
    { "flanger_feedback", "Feedback", "%", -70, 70, 35, 1 },
    { "flanger_width", "Width", "%", 0, 100, 85, 1 },
    { "flanger_mix", "Mix", "%", 0, 100, 50, 1 },
    { "phaser_on", "Four-Stage Phaser", "", 0, 1, 0, 1, true },
    { "phaser_rate", "Rate", "Hz", 0.05f, 5, 0.42f, 0.01f },
    { "phaser_depth", "Depth", "%", 0, 100, 75, 1 },
    { "phaser_feedback", "Feedback", "%", -65, 65, 20, 1 },
    { "phaser_width", "Width", "%", 0, 100, 75, 1 },
    { "phaser_mix", "Mix", "%", 0, 100, 50, 1 },
    { "tremolo_on", "Stereo Tremolo", "", 0, 1, 0, 1, true },
    { "tremolo_rate", "Rate", "Hz", 0.10f, 12, 4.20f, 0.01f },
    { "tremolo_depth", "Depth", "%", 0, 100, 65, 1 },
    { "tremolo_shape", "Shape", "%", 0, 100, 0, 1 },
    { "tremolo_width", "Width", "%", 0, 100, 75, 1 },
    { "harmonic_tremolo_on", "Harmonic Tremolo", "", 0, 1, 0, 1, true },
    { "harmonic_tremolo_rate", "Rate", "Hz", 0.10f, 12, 3.80f, 0.01f },
    { "harmonic_tremolo_depth", "Depth", "%", 0, 100, 65, 1 },
    { "harmonic_tremolo_crossover", "Crossover", "Hz", 180, 1800, 620, 1 },
    { "harmonic_tremolo_width", "Width", "%", 0, 100, 50, 1 },
    { "vibrato_on", "Stereo Vibrato", "", 0, 1, 0, 1, true },
    { "vibrato_rate", "Rate", "Hz", 0.10f, 10, 5.20f, 0.01f },
    { "vibrato_depth", "Depth", "%", 0, 100, 42, 1 },
    { "vibrato_width", "Width", "%", 0, 100, 30, 1 },
    { "rotary_on", "Rotary Speaker", "", 0, 1, 0, 1, true },
    { "rotary_rate", "Rate", "Hz", 0.30f, 7, 0.80f, 0.01f },
    { "rotary_depth", "Depth", "%", 0, 100, 80, 1 },
    { "rotary_width", "Width", "%", 0, 100, 70, 1 },
    { "rotary_mix", "Mix", "%", 0, 100, 100, 1 },
    { "vibe_on", "Optical Vibe", "", 0, 1, 0, 1, true },
    { "vibe_rate", "Rate", "Hz", 0.20f, 8, 1.60f, 0.01f },
    { "vibe_depth", "Depth", "%", 0, 100, 72, 1 },
    { "vibe_width", "Width", "%", 0, 100, 35, 1 },
    { "vibe_mode", "Mode", "", 0, 1, 0, 1 },
    { "auto_pan_on", "Stereo Auto-Pan", "", 0, 1, 0, 1, true },
    { "auto_pan_rate", "Rate", "Hz", 0.10f, 12, 0.80f, 0.01f },
    { "auto_pan_depth", "Depth", "%", 0, 100, 70, 1 },
    { "auto_pan_shape", "Shape", "%", 0, 100, 0, 1 },
    { "bbd_on", "Bucket-Brigade Delay", "", 0, 1, 0, 1, true },
    { "bbd_time", "Time", "ms", 35, 720, 310, 1 },
    { "bbd_feedback", "Feedback", "%", 0, 75, 33, 1 },
    { "bbd_modulation", "Mod", "%", 0, 100, 18, 1 },
    { "bbd_mix", "Mix", "%", 0, 100, 30, 1 },
    { "bbd_sync", "Sync to tempo", "", 0, 1, 0, 1, true },
    { "bbd_division", "Beat length", "", 0, 3, 0, 1 },
    { "tape_on", "Tape Echo", "", 0, 1, 0, 1, true },
    { "tape_time", "Time", "ms", 50, 900, 420, 1 },
    { "tape_feedback", "Feedback", "%", 0, 75, 35, 1 },
    { "tape_wow", "Wow", "%", 0, 100, 25, 1 },
    { "tape_flutter", "Flutter", "%", 0, 100, 20, 1 },
    { "tape_drive", "Drive", "%", 0, 100, 38, 1 },
    { "tape_mix", "Mix", "%", 0, 100, 28, 1 },
    { "tape_sync", "Sync to tempo", "", 0, 1, 0, 1, true },
    { "tape_division", "Beat length", "", 0, 3, 0, 1 },
    { "ping_pong_on", "Ping-Pong Delay", "", 0, 1, 0, 1, true },
    { "ping_pong_time", "Time", "ms", 35, 1000, 365, 1 },
    { "ping_pong_feedback", "Feedback", "%", 0, 78, 52, 1 },
    { "ping_pong_start", "Start side", "", 0, 1, 0, 1 },
    { "ping_pong_mix", "Mix", "%", 0, 100, 32, 1 },
    { "ping_pong_sync", "Sync to tempo", "", 0, 1, 0, 1, true },
    { "ping_pong_division", "Beat length", "", 0, 3, 0, 1 },
    { "reverse_on", "Reverse Delay", "", 0, 1, 0, 1, true },
    { "reverse_time", "Time", "ms", 60, 1200, 440, 1 },
    { "reverse_feedback", "Feedback", "%", 0, 74, 32, 1 },
    { "reverse_tone", "Tone", "Hz", 800, 12000, 6000, 1 },
    { "reverse_mix", "Mix", "%", 0, 100, 40, 1 },
    { "reverse_sync", "Sync to tempo", "", 0, 1, 0, 1, true },
    { "reverse_division", "Beat length", "", 0, 3, 0, 1 },
    { "multi_tap_on", "Multi-Tap Delay", "", 0, 1, 0, 1, true },
    { "multi_tap_time", "Time", "ms", 50, 1500, 480, 1 },
    { "multi_tap_feedback", "Feedback", "%", 0, 75, 30, 1 },
    { "multi_tap_spread", "Spread", "%", 0, 100, 70, 1 },
    { "multi_tap_mix", "Mix", "%", 0, 100, 35, 1 },
    { "multi_tap_sync", "Sync to tempo", "", 0, 1, 0, 1, true },
    { "multi_tap_division", "Beat length", "", 0, 3, 0, 1 },
    { "ducking_on", "Ducking Delay", "", 0, 1, 0, 1, true },
    { "ducking_time", "Time", "ms", 40, 1200, 410, 1 },
    { "ducking_feedback", "Feedback", "%", 0, 75, 42, 1 },
    { "ducking_amount", "Duck", "%", 0, 100, 60, 1 },
    { "ducking_release", "Release", "ms", 60, 800, 230, 1 },
    { "ducking_mix", "Mix", "%", 0, 100, 38, 1 },
    { "ducking_sync", "Sync to tempo", "", 0, 1, 0, 1, true },
    { "ducking_division", "Beat length", "", 0, 3, 0, 1 },
    { "mod_delay_on", "Modulated Delay", "", 0, 1, 0, 1, true },
    { "mod_delay_time", "Time", "ms", 35, 1400, 360, 1 },
    { "mod_delay_feedback", "Feedback", "%", 0, 75, 36, 1 },
    { "mod_delay_rate", "Rate", "Hz", 0.10f, 3.0f, 0.85f, 0.01f },
    { "mod_delay_depth", "Depth", "%", 0, 100, 45, 1 },
    { "mod_delay_mix", "Mix", "%", 0, 100, 36, 1 },
    { "mod_delay_sync", "Sync to tempo", "", 0, 1, 0, 1, true },
    { "mod_delay_division", "Beat length", "", 0, 3, 0, 1 },
    { "shimmer_on", "Shimmer Delay", "", 0, 1, 0, 1, true },
    { "shimmer_time", "Time", "ms", 60, 1500, 450, 1 },
    { "shimmer_feedback", "Feedback", "%", 0, 75, 40, 1 },
    { "shimmer_amount", "Shimmer", "%", 0, 100, 35, 1 },
    { "shimmer_mix", "Mix", "%", 0, 100, 38, 1 },
    { "shimmer_sync", "Sync to tempo", "", 0, 1, 0, 1, true },
    { "shimmer_division", "Beat length", "", 0, 3, 0, 1 },
    { "room_on", "Room Reverb", "", 0, 1, 0, 1, true },
    { "room_pre_delay", "Pre-delay", "ms", 0, 80, 8, 1 },
    { "room_decay", "Decay", "s", 0.16f, 1.50f, 0.55f, 0.01f },
    { "room_size", "Size", "%", 50, 150, 100, 1 },
    { "room_damping", "Damping", "Hz", 1200, 12000, 5500, 1 },
    { "room_diffusion", "Diffusion", "%", 0, 100, 68, 1 },
    { "room_modulation", "Mod", "%", 0, 100, 20, 1 },
    { "room_low_cut", "Low cut", "Hz", 30, 600, 100, 1 },
    { "room_high_cut", "High cut", "Hz", 1500, 14000, 9000, 1 },
    { "room_width", "Width", "%", 0, 100, 90, 1 },
    { "room_mix", "Mix", "%", 0, 100, 28, 1 },
    { "plate_on", "Plate Reverb", "", 0, 1, 0, 1, true },
    { "plate_pre_delay", "Pre-delay", "ms", 0, 100, 12, 1 },
    { "plate_decay", "Decay", "s", 0.40f, 5.0f, 2.10f, 0.01f },
    { "plate_size", "Size", "%", 50, 150, 100, 1 },
    { "plate_damping", "Damping", "Hz", 1600, 14500, 8000, 1 },
    { "plate_diffusion", "Diffusion", "%", 0, 100, 80, 1 },
    { "plate_modulation", "Mod", "%", 0, 100, 25, 1 },
    { "plate_low_cut", "Low cut", "Hz", 50, 800, 130, 1 },
    { "plate_high_cut", "High cut", "Hz", 1500, 16000, 11000, 1 },
    { "plate_width", "Width", "%", 0, 100, 90, 1 },
    { "plate_mix", "Mix", "%", 0, 100, 30, 1 },
    { "spring_on", "Spring Reverb", "", 0, 1, 0, 1, true },
    { "spring_pre_delay", "Pre-delay", "ms", 0, 80, 6, 1 },
    { "spring_decay", "Decay", "s", 0.30f, 3.50f, 1.65f, 0.01f },
    { "spring_size", "Size", "%", 50, 150, 100, 1 },
    { "spring_damping", "Damping", "Hz", 1200, 10500, 5300, 1 },
    { "spring_diffusion", "Diffusion", "%", 0, 100, 80, 1 },
    { "spring_modulation", "Mod", "%", 0, 100, 13, 1 },
    { "spring_low_cut", "Low cut", "Hz", 60, 750, 160, 1 },
    { "spring_high_cut", "High cut", "Hz", 1500, 12000, 7500, 1 },
    { "spring_width", "Width", "%", 0, 100, 85, 1 },
    { "spring_mix", "Mix", "%", 0, 100, 30, 1 },
    { "chamber_on", "Chamber Reverb", "", 0, 1, 0, 1, true },
    { "chamber_pre_delay", "Pre-delay", "ms", 0, 120, 15, 1 },
    { "chamber_decay", "Decay", "s", 0.35f, 4.50f, 2.40f, 0.01f },
    { "chamber_size", "Size", "%", 50, 150, 100, 1 },
    { "chamber_damping", "Damping", "Hz", 1300, 13000, 6300, 1 },
    { "chamber_diffusion", "Diffusion", "%", 0, 100, 75, 1 },
    { "chamber_modulation", "Mod", "%", 0, 100, 22, 1 },
    { "chamber_low_cut", "Low cut", "Hz", 30, 700, 110, 1 },
    { "chamber_high_cut", "High cut", "Hz", 1500, 15000, 9800, 1 },
    { "chamber_width", "Width", "%", 0, 100, 90, 1 },
    { "chamber_mix", "Mix", "%", 0, 100, 31, 1 },
    { "cathedral_on", "Cathedral Reverb", "", 0, 1, 0, 1, true },
    { "cathedral_pre_delay", "Pre-delay", "ms", 0, 180, 36, 1 },
    { "cathedral_decay", "Decay", "s", 0.60f, 9.00f, 4.80f, 0.01f },
    { "cathedral_size", "Size", "%", 50, 150, 100, 1 },
    { "cathedral_damping", "Damping", "Hz", 600, 10000, 4600, 1 },
    { "cathedral_diffusion", "Diffusion", "%", 0, 100, 84, 1 },
    { "cathedral_modulation", "Mod", "%", 0, 100, 25, 1 },
    { "cathedral_low_cut", "Low cut", "Hz", 30, 750, 80, 1 },
    { "cathedral_high_cut", "High cut", "Hz", 1500, 15000, 7800, 1 },
    { "cathedral_width", "Width", "%", 0, 100, 98, 1 },
    { "cathedral_mix", "Mix", "%", 0, 100, 32, 1 },
    { "ambient_on", "Ambient Reverb", "", 0, 1, 0, 1, true },
    { "ambient_pre_delay", "Pre-delay", "ms", 0, 200, 20, 1 },
    { "ambient_decay", "Decay", "s", 0.90f, 14.0f, 6.80f, 0.01f },
    { "ambient_size", "Size", "%", 50, 150, 100, 1 },
    { "ambient_damping", "Damping", "Hz", 600, 10500, 4200, 1 },
    { "ambient_diffusion", "Diffusion", "%", 0, 100, 90, 1 },
    { "ambient_modulation", "Mod", "%", 0, 100, 27, 1 },
    { "ambient_low_cut", "Low cut", "Hz", 30, 750, 100, 1 },
    { "ambient_high_cut", "High cut", "Hz", 1500, 15000, 7000, 1 },
    { "ambient_width", "Width", "%", 0, 100, 100, 1 },
    { "ambient_mix", "Mix", "%", 0, 100, 36, 1 },
    { "shimmer_reverb_on", "Shimmer Reverb", "", 0, 1, 0, 1, true },
    { "shimmer_reverb_pre_delay", "Pre-delay", "ms", 0, 160, 24, 1 },
    { "shimmer_reverb_decay", "Decay", "s", 0.80f, 12.00f, 5.40f, 0.01f },
    { "shimmer_reverb_size", "Size", "%", 50, 150, 100, 1 },
    { "shimmer_reverb_damping", "Damping", "Hz", 1000, 13000, 7100, 1 },
    { "shimmer_reverb_diffusion", "Diffusion", "%", 0, 100, 86, 1 },
    { "shimmer_reverb_amount", "Shimmer", "%", 0, 100, 45, 1 },
    { "shimmer_reverb_modulation", "Mod", "%", 0, 100, 20, 1 },
    { "shimmer_reverb_low_cut", "Low cut", "Hz", 30, 750, 130, 1 },
    { "shimmer_reverb_high_cut", "High cut", "Hz", 1500, 15000, 9800, 1 },
    { "shimmer_reverb_width", "Width", "%", 0, 100, 100, 1 },
    { "shimmer_reverb_mix", "Mix", "%", 0, 100, 34, 1 },
    { "reverse_reverb_on", "Reverse Reverb", "", 0, 1, 0, 1, true },
    { "reverse_reverb_pre_delay", "Pre-delay", "ms", 0, 120, 12, 1 },
    { "reverse_reverb_decay", "Decay", "s", 0.35f, 4.00f, 1.40f, 0.01f },
    { "reverse_reverb_size", "Size", "%", 50, 150, 100, 1 },
    { "reverse_reverb_damping", "Damping", "Hz", 1000, 12000, 5700, 1 },
    { "reverse_reverb_diffusion", "Diffusion", "%", 0, 100, 82, 1 },
    { "reverse_reverb_length", "Length", "ms", 120, 1600, 720, 1 },
    { "reverse_reverb_modulation", "Mod", "%", 0, 100, 18, 1 },
    { "reverse_reverb_low_cut", "Low cut", "Hz", 30, 750, 110, 1 },
    { "reverse_reverb_high_cut", "High cut", "Hz", 1500, 15000, 8300, 1 },
    { "reverse_reverb_width", "Width", "%", 0, 100, 100, 1 },
    { "reverse_reverb_mix", "Mix", "%", 0, 100, 38, 1 },
    { "convolution_reverb_on", "Convolution Reverb", "", 0, 1, 0, 1, true },
    { "convolution_reverb_pre_delay", "Pre-delay", "ms", 0, 120, 12, 1 },
    { "convolution_reverb_decay", "Decay", "%", 0, 100, 100, 1 },
    { "convolution_reverb_size", "Size", "%", 50, 180, 100, 1 },
    { "convolution_reverb_damping", "Damping", "Hz", 1000, 15000, 7500, 1 },
    { "convolution_reverb_diffusion", "Diffusion", "%", 0, 100, 18, 1 },
    { "convolution_reverb_modulation", "Mod", "%", 0, 100, 0, 1 },
    { "convolution_reverb_low_cut", "Low cut", "Hz", 30, 750, 100, 1 },
    { "convolution_reverb_high_cut", "High cut", "Hz", 1500, 15000, 9500, 1 },
    { "convolution_reverb_width", "Width", "%", 0, 100, 100, 1 },
    { "convolution_reverb_mix", "Mix", "%", 0, 100, 32, 1 },
    { "graphic_eq_on", "Five-Band EQ", "", 0, 1, 0, 1, true },
    { "graphic_eq_low", "100 Hz", "dB", -12, 12, 0, 0.1f },
    { "graphic_eq_low_mid", "250 Hz", "dB", -12, 12, 0, 0.1f },
    { "graphic_eq_mid", "630 Hz", "dB", -12, 12, 0, 0.1f },
    { "graphic_eq_high_mid", "1.6 kHz", "dB", -12, 12, 0, 0.1f },
    { "graphic_eq_high", "4 kHz", "dB", -12, 12, 0, 0.1f },
    { "ten_band_eq_on", "Ten-Band EQ", "", 0, 1, 0, 1, true },
    { "ten_band_eq_31", "31.25 Hz", "dB", -12, 12, 0, 0.1f },
    { "ten_band_eq_62", "62.5 Hz", "dB", -12, 12, 0, 0.1f },
    { "ten_band_eq_125", "125 Hz", "dB", -12, 12, 0, 0.1f },
    { "ten_band_eq_250", "250 Hz", "dB", -12, 12, 0, 0.1f },
    { "ten_band_eq_500", "500 Hz", "dB", -12, 12, 0, 0.1f },
    { "ten_band_eq_1k", "1 kHz", "dB", -12, 12, 0, 0.1f },
    { "ten_band_eq_2k", "2 kHz", "dB", -12, 12, 0, 0.1f },
    { "ten_band_eq_4k", "4 kHz", "dB", -12, 12, 0, 0.1f },
    { "ten_band_eq_8k", "8 kHz", "dB", -12, 12, 0, 0.1f },
    { "ten_band_eq_16k", "16 kHz", "dB", -12, 12, 0, 0.1f },
    { "high_pass_on", "High-Pass Filter", "", 0, 1, 0, 1, true },
    { "high_pass_cutoff", "Cutoff", "Hz", 20, 2000, 80, 1 },
    { "high_pass_slope", "Slope", "", 0, 1, 0, 1 },
    { "low_pass_on", "Low-Pass Filter", "", 0, 1, 0, 1, true },
    { "low_pass_cutoff", "Cutoff", "Hz", 120, 10000, 6500, 1 },
    { "low_pass_slope", "Slope", "", 0, 1, 0, 1 },
    { "wah_on", "Wah", "", 0, 1, 0, 1, true },
    { "wah_position", "Position", "%", 0, 100, 50, 0.1f },
    { "auto_wah_on", "Auto-Wah", "", 0, 1, 0, 1, true },
    { "auto_wah_sensitivity", "Sensitivity", "%", 0, 100, 50, 0.1f },
    { "auto_wah_range", "Range", "%", 0, 100, 100, 0.1f },
    { "auto_wah_attack", "Attack", "ms", 2, 45, 7, 0.1f },
    { "auto_wah_release", "Release", "ms", 45, 550, 150, 1 },
    { "envelope_filter_on", "Envelope Filter", "", 0, 1, 0, 1, true },
    { "envelope_filter_cutoff", "Cutoff", "Hz", 80, 4000, 420, 1 },
    { "envelope_filter_resonance", "Resonance", "", 0.7f, 4.0f, 1.4f, 0.01f },
    { "envelope_filter_depth", "Depth", "%", -100, 100, 65, 0.1f },
    { "envelope_filter_sensitivity", "Sensitivity", "%", 0, 100, 50, 0.1f },
    { "envelope_filter_attack", "Attack", "ms", 2, 60, 9, 0.1f },
    { "envelope_filter_release", "Release", "ms", 40, 600, 170, 1 },
    { "envelope_filter_mode", "Mode", "", 0, 2, 0, 1 },
    { "resonant_filter_on", "Resonant Filter", "", 0, 1, 0, 1, true },
    { "resonant_filter_frequency", "Frequency", "Hz", 50, 8000, 950, 1 },
    { "resonant_filter_resonance", "Resonance", "", 0.7f, 6.0f, 2.5f, 0.01f },
    { "resonant_filter_mix", "Mix", "%", 0, 100, 100, 0.1f },
    { "resonant_filter_mode", "Mode", "", 0, 3, 0, 1 },
    { "acoustic_simulator_on", "Acoustic Simulator", "", 0, 1, 0, 1, true },
    { "acoustic_simulator_body", "Body", "%", 0, 100, 65, 0.1f },
    { "acoustic_simulator_air", "Air", "%", 0, 100, 60, 0.1f },
    { "acoustic_simulator_mix", "Mix", "%", 0, 100, 100, 0.1f },
    { "acoustic_simulator_voice", "Voice", "", 0, 1, 0, 1 },
    { "amp_model", "Amp Model", "", 0, static_cast<float>(ampModelNames.size() - 1), 0, 1 },
    { "amp_depth", "Depth", "dB", 0, 9, 0, 0.1f },
    { "amp_headroom", "Headroom", "%", 0, 100, 50, 0.1f },
    { "amp_bright", "Bright", "", 0, 1, 1, 1 },
    { "amp_bias", "Bias", "%", 0, 100, 50, 0.1f },
    { "amp_resonance", "Resonance", "dB", 0, 9, 0, 0.1f },
    { "amp_tight", "Tight", "", 0, 1, 0, 1 },
    { "amp_cut", "Cut", "%", 0, 100, 0, 0.1f },
    { "amp_chime", "Chime", "", 0, 1, 0, 1 },
    { "amp_channel_mix", "Channel mix", "%", 0, 100, 0, 0.1f },
    { "amp_boost", "Boost", "", 0, 1, 0, 1 },
    { "amp_damping", "Damping", "%", 0, 100, 0, 0.1f },
    { "amp_lead", "Lead", "", 0, 1, 0, 1 },
    { "amp_focus", "Focus", "%", 0, 100, 0, 0.1f },
    { "amp_cascade", "Cascade", "", 0, 1, 0, 1 },
    { "amp_bloom", "Bloom", "%", 0, 100, 35, 0.1f },
    { "amp_fat", "Fat", "", 0, 1, 0, 1 },
    { "amp_sustain", "Sustain", "%", 0, 100, 0, 0.1f },
    { "amp_silk", "Silk", "", 0, 1, 0, 1 },
    { "amp_low_drive", "Low Drive", "%", 0, 100, 24, 0.1f },
    { "amp_contour", "Contour", "", 0, 1, 0, 1 },
    { "amp_warmth", "Warmth", "%", 0, 100, 30, 0.1f },
    { "amp_pad", "Pad", "", 0, 1, 0, 1 },
    { "amp_notch_frequency", "Notch Frequency", "Hz", 75, 800, 220, 1 },
    { "amp_notch", "Notch", "", 0, 1, 0, 1 },
    { "amp_drive_blend", "Drive Blend", "%", 0, 100, 0, 0.1f },
    { "amp_deep", "Deep", "", 0, 1, 0, 1 },
    { "cab_mic_blend", "Mic Blend", "%", 0, 100, 50, 0.1f },
    { "cab_mic_invert", "Invert Second Mic", "", 0, 1, 0, 1, true },
    { "cab_mic_delay", "Mic Delay", "ms", -5, 5, 0, 0.001f },
    { "cab_level", "Level", "dB", -24, 12, 0, 0.1f },
    { "cab_pan", "Pan", "", -100, 100, 0, 1 },
    { "nam_calibrate_input", "Calibrate input", "", 0, 1, 0, 1, true },
    { "nam_input_reference", "Input reference", "dBu", NamCalibration::minimumDbu, NamCalibration::maximumDbu, 0, 0.1f },
    { "nam_calibrate_output", "Calibrate output", "", 0, 1, 0, 1, true },
    { "nam_output_reference", "Output reference", "dBu", NamCalibration::minimumDbu, NamCalibration::maximumDbu, 0, 0.1f },
    { "transparent_on", "Enabled", "", 0, 1, 0, 1, true },
    { "transparent_gain", "Drive", "dB", 0, 18, 9, 0.1f },
    { "transparent_tone", "Treble", "dB", -6, 6, 0, 0.1f },
    { "transparent_blend", "Blend", "%", 0, 100, 80, 1 },
    { "transparent_level", "Level", "dB", -18, 12, 0, 0.1f },
    { "blues_on", "Enabled", "", 0, 1, 0, 1, true },
    { "blues_gain", "Drive", "%", 0, 100, 38, 1 },
    { "blues_body", "Body", "%", 0, 100, 56, 1 },
    { "blues_tone", "Tone", "%", 0, 100, 46, 1 },
    { "blues_level", "Level", "dB", -18, 12, -4, 0.1f },
    { "mid_boost_on", "Enabled", "", 0, 1, 0, 1, true },
    { "mid_boost_drive", "Drive", "%", 0, 100, 36, 1 },
    { "mid_boost_focus", "Focus", "Hz", 450, 1600, 800, 1 },
    { "mid_boost_mids", "Mids", "dB", 0, 16, 8, 0.1f },
    { "mid_boost_level", "Level", "dB", -18, 12, -3, 0.1f },
    { "british_on", "Enabled", "", 0, 1, 0, 1, true },
    { "british_drive", "Drive", "%", 0, 100, 55, 1 },
    { "british_tight", "Tight", "%", 0, 100, 46, 1 },
    { "british_tone", "Tone", "%", 0, 100, 49, 1 },
    { "british_level", "Level", "dB", -18, 12, -13, 0.1f },
    { "hard_clip_on", "Enabled", "", 0, 1, 0, 1, true },
    { "hard_clip_drive", "Drive", "%", 0, 100, 47, 1 },
    { "hard_clip_filter", "Filter", "%", 0, 100, 36, 1 },
    { "hard_clip_asymmetry", "Asymmetry", "%", 0, 100, 0, 1 },
    { "hard_clip_level", "Level", "dB", -18, 12, -12, 0.1f },
    { "modern_on", "Enabled", "", 0, 1, 0, 1, true },
    { "modern_drive", "Drive", "%", 0, 100, 62, 1 },
    { "modern_tight", "Tight", "%", 0, 100, 58, 1 },
    { "modern_contour", "Contour", "dB", -10, 6, -4, 0.1f },
    { "modern_presence", "Presence", "dB", -6, 6, 1, 0.1f },
    { "modern_level", "Level", "dB", -18, 12, -14, 0.1f },
    { "metal_on", "Enabled", "", 0, 1, 0, 1, true },
    { "metal_drive", "Drive", "%", 0, 100, 60, 1 },
    { "metal_tight", "Tight", "%", 0, 100, 52, 1 },
    { "metal_scoop_frequency", "Mid Frequency", "Hz", 300, 1800, 760, 1 },
    { "metal_scoop", "Scoop", "dB", 0, 18, 10, 0.1f },
    { "metal_edge", "Edge", "%", 0, 100, 55, 1 },
    { "metal_level", "Level", "dB", -18, 12, -12, 0.1f },
    { "silicon_fuzz_on", "Enabled", "", 0, 1, 0, 1, true },
    { "silicon_fuzz_drive", "Fuzz", "%", 0, 100, 57, 1 },
    { "silicon_fuzz_bias", "Bias", "%", 0, 100, 72, 1 },
    { "silicon_fuzz_tone", "Tone", "%", 0, 100, 46, 1 },
    { "silicon_fuzz_level", "Level", "dB", -18, 12, -13, 0.1f },
    { "germanium_fuzz_on", "Enabled", "", 0, 1, 0, 1, true },
    { "germanium_fuzz_drive", "Fuzz", "%", 0, 100, 58, 1 },
    { "germanium_fuzz_temperature", "Temperature", "°C", 10, 45, 24, 1 },
    { "germanium_fuzz_tone", "Tone", "%", 0, 100, 42, 1 },
    { "germanium_fuzz_level", "Level", "dB", -18, 12, -12, 0.1f },
    { "octave_fuzz_on", "Enabled", "", 0, 1, 0, 1, true },
    { "octave_fuzz_drive", "Fuzz", "%", 0, 100, 57, 1 },
    { "octave_fuzz_mix", "Octave", "%", 0, 100, 60, 1 },
    { "octave_fuzz_tone", "Tone", "%", 0, 100, 49, 1 },
    { "octave_fuzz_level", "Level", "dB", -18, 12, -12, 0.1f },
    { "tube_saturation_on", "Enabled", "", 0, 1, 0, 1, true },
    { "tube_saturation_drive", "Drive", "%", 0, 100, 40, 1 },
    { "tube_saturation_bias", "Bias", "%", 0, 100, 52, 1 },
    { "tube_saturation_sag", "Sag", "%", 0, 100, 36, 1 },
    { "tube_saturation_tone", "Tone", "%", 0, 100, 50, 1 },
    { "tube_saturation_level", "Level", "dB", -18, 12, -6, 0.1f },
    { "tape_saturation_on", "Enabled", "", 0, 1, 0, 1, true },
    { "tape_saturation_drive", "Drive", "%", 0, 100, 40, 1 },
    { "tape_saturation_bump", "Bump", "dB", 0, 8, 2.5f, 0.1f },
    { "tape_saturation_wear", "Wear", "%", 0, 100, 25, 1 },
    { "tape_saturation_level", "Level", "dB", -18, 12, -8, 0.1f },
    { "clean_crunch_on", "Enabled", "", 0, 1, 0, 1, true },
    { "clean_crunch_drive", "Drive", "%", 0, 100, 36, 1 },
    { "clean_crunch_headroom", "Headroom", "%", 0, 100, 38, 1 },
    { "clean_crunch_tone", "Tone", "%", 0, 100, 50, 1 },
    { "clean_crunch_level", "Level", "dB", -18, 12, -7, 0.1f },
    { "opto_on", "Enabled", "", 0, 1, 0, 1, true },
    { "opto_threshold", "Threshold", "dB", -48, 0, -22, 0.1f },
    { "opto_attack", "Attack", "ms", 3, 40, 10, 0.1f },
    { "opto_mix", "Mix", "%", 0, 100, 85, 1 },
    { "opto_makeup", "Makeup", "dB", 0, 18, 3.5f, 0.1f },
    { "fet_on", "Enabled", "", 0, 1, 0, 1, true },
    { "fet_threshold", "Threshold", "dB", -48, 0, -20, 0.1f },
    { "fet_ratio", "Ratio", ":1", 1, 20, 4, 0.1f },
    { "fet_attack", "Attack", "ms", 0.05f, 3, 0.35f, 0.01f },
    { "fet_release", "Release", "ms", 35, 750, 95, 1 },
    { "fet_mix", "Mix", "%", 0, 100, 80, 1 },
    { "fet_makeup", "Makeup", "dB", 0, 18, 3, 0.1f },
    { "sustainer_on", "Enabled", "", 0, 1, 0, 1, true },
    { "sustainer_sustain", "Sustain", "%", 0, 100, 55, 1 },
    { "sustainer_bloom", "Bloom", "ms", 20, 420, 95, 1 },
    { "sustainer_floor", "Floor", "dB", -84, -32, -66, 0.1f },
    { "sustainer_level", "Level", "dB", -12, 9, 0, 0.1f },
    { "suppress_on", "Enabled", "", 0, 1, 0, 1, true },
    { "suppress_hiss", "Hiss", "dB", 0, 24, 12, 0.1f },
    { "suppress_hum", "Hum", "", 0, 2, 0, 1 },
    { "suppress_floor", "Floor", "dB", -88, -28, -58, 0.1f },
    { "suppress_cutoff", "Cutoff", "Hz", 2500, 7000, 4200, 1 },
    { "volume_pedal_on", "Volume Pedal", "", 0, 1, 0, 1, true },
    { "volume_pedal_position", "Position", "%", 0, 100, 100, 0.1f },
    { "expander_on", "Expander", "", 0, 1, 0, 1, true },
    { "expander_threshold", "Threshold", "dB", -72, -18, -48, 0.1f },
    { "expander_ratio", "Ratio", ":1", 1, 4, 2, 0.1f },
    { "expander_attack", "Attack", "ms", 0.5f, 25, 1.5f, 0.1f },
    { "expander_release", "Release", "ms", 25, 600, 160, 1 },
    { "expander_range", "Range", "dB", 0, 24, 15, 0.1f },
    { "limiter_on", "Limiter", "", 0, 1, 0, 1, true },
    { "limiter_drive", "Drive", "dB", 0, 18, 0, 0.1f },
    { "limiter_ceiling", "Ceiling", "dBFS", -24, 0, -3, 0.1f },
    { "limiter_release", "Release", "ms", 10, 500, 80, 1 },
    { "clean_boost_on", "Clean Boost", "", 0, 1, 0, 1, true },
    { "clean_boost_gain", "Boost", "dB", 0, 24, 6, 0.1f },
    { "analog_chorus_on", "Analog Chorus", "", 0, 1, 0, 1, true },
    { "analog_chorus_rate", "Rate", "Hz", 0.10f, 5.00f, 0.80f, 0.01f },
    { "analog_chorus_depth", "Depth", "%", 0, 100, 55, 0.1f },
    { "analog_chorus_tone", "Tone", "%", 0, 100, 45, 0.1f },
    { "analog_chorus_mix", "Mix", "%", 0, 100, 42, 0.1f },
    { "dimension_chorus_on", "Dimension Chorus", "", 0, 1, 0, 1, true },
    { "dimension_chorus_depth", "Depth", "%", 0, 100, 60, 0.1f },
    { "dimension_chorus_width", "Width", "%", 0, 100, 85, 0.1f },
    { "dimension_chorus_mix", "Mix", "%", 0, 100, 80, 0.1f },
    { "through_zero_flanger_on", "Through-Zero Flanger", "", 0, 1, 0, 1, true },
    { "through_zero_flanger_rate", "Rate", "Hz", 0.05f, 3.0f, 0.28f, 0.01f },
    { "through_zero_flanger_depth", "Depth", "%", 0, 100, 85, 0.1f },
    { "through_zero_flanger_width", "Width", "%", 0, 100, 30, 0.1f },
    { "through_zero_flanger_mix", "Mix", "%", 0, 100, 50, 0.1f },
    { "multi_stage_phaser_on", "Multi-Stage Phaser", "", 0, 1, 0, 1, true },
    { "multi_stage_phaser_rate", "Rate", "Hz", 0.05f, 5.0f, 0.34f, 0.01f },
    { "multi_stage_phaser_depth", "Depth", "%", 0, 100, 75, 0.1f },
    { "multi_stage_phaser_feedback", "Regen", "%", -60, 60, 22, 0.1f },
    { "multi_stage_phaser_width", "Width", "%", 0, 100, 60, 0.1f },
    { "multi_stage_phaser_stages", "Stages", "", 0, 2, 1, 1 },
    { "multi_stage_phaser_mix", "Mix", "%", 0, 100, 50, 0.1f },
    { "digital_delay_on", "Digital Delay", "", 0, 1, 0, 1, true },
    { "digital_delay_time", "Time", "ms", 20, 2000, 350, 1 },
    { "digital_delay_feedback", "Repeats", "%", 0, 78, 35, 0.1f },
    { "digital_delay_damping", "High cut", "Hz", 1500, 18000, 12000, 1 },
    { "digital_delay_modulation", "Mod", "%", 0, 100, 0, 0.1f },
    { "digital_delay_mix", "Mix", "%", 0, 100, 28, 0.1f },
    { "digital_delay_sync", "Sync", "", 0, 1, 0, 1, true },
    { "digital_delay_division", "Beat length", "", 0, 3, 0, 1 },
    { "tone_stack_eq_on", "Amp-Style EQ", "", 0, 1, 0, 1, true },
    { "tone_stack_bass", "Bass", "dB", -12, 12, 0, 0.1f },
    { "tone_stack_middle", "Middle", "dB", -12, 12, 0, 0.1f },
    { "tone_stack_treble", "Treble", "dB", -12, 12, 0, 0.1f },
    { "octaver_on", "Octaver", "", 0, 1, 0, 1, true },
    { "octaver_dry", "Dry", "%", 0, 100, 100, 0.1f },
    { "octaver_octave", "Octave -1", "%", 0, 100, 45, 0.1f },
    { "octaver_sub", "Octave -2", "%", 0, 100, 0, 0.1f },
    { "octaver_tone", "Tone", "%", 0, 100, 35, 0.1f },
    { "pitch_shift_on", "Pitch Shifter", "", 0, 1, 0, 1, true },
    { "pitch_shift_semitones", "Shift", "st", -12, 12, 7, 1 },
    { "pitch_shift_fine", "Fine", "cents", -50, 50, 0, 1 },
    { "pitch_shift_mix", "Mix", "%", 0, 100, 50, 0.1f },
    { "detune_on", "Detune", "", 0, 1, 0, 1, true },
    { "detune_cents", "Detune", "cents", 0, 30, 9, 1 },
    { "detune_width", "Width", "%", 0, 100, 75, 0.1f },
    { "detune_mix", "Mix", "%", 0, 100, 38, 0.1f },
    { "harmony_on", "Harmonizer", "", 0, 1, 0, 1, true },
    { "harmony_key", "Key", "", 0, 11, 0, 1 },
    { "harmony_scale", "Scale", "", 0, 1, 0, 1 },
    { "harmony_interval", "Interval", "", 0, 3, 0, 1 },
    { "harmony_mix", "Mix", "%", 0, 100, 42, 0.1f },
    { "expression_pitch_on", "Expression Pitch", "", 0, 1, 0, 1, true },
    { "expression_pitch_heel", "Heel", "st", -24, 24, 0, 1 },
    { "expression_pitch_toe", "Toe", "st", -24, 24, 12, 1 },
    { "expression_pitch_mix", "Mix", "%", 0, 100, 100, 0.1f },
    { "expression_pitch_position", "Position", "%", 0, 100, 0, 0.1f },
    { "poly_pitch_on", "Polyphonic Pitch", "", 0, 1, 0, 1, true },
    { "poly_pitch_shift", "Shift", "st", -12, 12, -2, 1 },
    { "poly_pitch_mix", "Mix", "%", 0, 100, 100, 0.1f },
    { "freeze_on", "Freeze", "", 0, 1, 0, 1, true },
    { "freeze_mix", "Mix", "%", 0, 100, 50, 0.1f },
    { "freeze_release", "Release", "ms", 40, 2000, 250, 1 },
    { "freeze_hold", "Hold", "", 0, 1, 0, 1, true },
    { "swell_on", "Swell", "", 0, 1, 0, 1, true },
    { "swell_attack", "Attack", "ms", 30, 2000, 350, 1 },
    { "swell_threshold", "Threshold", "dBFS", -70, -25, -54, 0.1f },
    { "swell_mix", "Mix", "%", 0, 100, 100, 0.1f },
    { "feedback_sim_on", "Feedback Simulator", "", 0, 1, 0, 1, true },
    { "feedback_sim_rise", "Rise", "ms", 60, 2500, 500, 1 },
    { "feedback_sim_harmonic", "Harmonic", "", 0, 2, 1, 1 },
    { "feedback_sim_level", "Level", "%", 0, 100, 42, 0.1f },
    { "guitar_synth_on", "Guitar Synth", "", 0, 1, 0, 1, true },
    { "guitar_synth_wave", "Wave", "", 0, 2, 1, 1 },
    { "guitar_synth_cutoff", "Cutoff", "Hz", 250, 8000, 2400, 1 },
    { "guitar_synth_attack", "Attack", "ms", 2, 240, 8, 1 },
    { "guitar_synth_mix", "Mix", "%", 0, 100, 65, 0.1f },
    { "stereo_width_on", "Stereo Width", "", 0, 1, 0, 1, true },
    { "stereo_width_amount", "Amount", "%", 0, 200, 100, 0.1f },
    { "phase_inverter_on", "Phase Inverter", "", 0, 1, 0, 1, true },
    { "phase_invert_left", "Invert left", "", 0, 1, 0, 1, true },
    { "phase_invert_right", "Invert right", "", 0, 1, 0, 1, true },
    { "branch_a_level", "Branch A Level", "dB", -60, 12, 0, 0.1f },
    { "branch_a_pan", "Branch A Pan", "%", -100, 100, 0, 1 },
    { "branch_a_mute", "Branch A Mute", "", 0, 1, 0, 1, true },
    { "branch_b_level", "Branch B Level", "dB", -60, 12, 0, 0.1f },
    { "branch_b_pan", "Branch B Pan", "%", -100, 100, 0, 1 },
    { "branch_b_mute", "Branch B Mute", "", 0, 1, 0, 1, true },
    { "aby_mode", "ABY Routing", "", 0, 2, 2, 1 },
    { "stereo_balance_on", "Stereo Balance", "", 0, 1, 0, 1, true },
    { "stereo_balance_position", "Position", "", -100, 100, 0, 1 },
    { "standard_gate_on", "Enabled", "", 0, 1, 0, 1, true },
    { "standard_gate_threshold", "Threshold", "dBFS", -90, 0, -60, 0.1f },
    { "standard_gate_attack", "Attack", "ms", 0.1f, 100, 2, 0.1f },
    { "standard_gate_hold", "Hold", "ms", 0, 1000, 50, 1 },
    { "standard_gate_release", "Release", "ms", 5, 3000, 180, 1 },
    { "standard_gate_range", "Range", "dB", 0, 100, 40, 0.1f },
    { "standard_gate_hysteresis", "Hysteresis", "dB", 0, 20, 5, 0.1f },
    { "hard_gate_on", "Enabled", "", 0, 1, 0, 1, true },
    { "hard_gate_threshold", "Threshold", "dBFS", -90, 0, -45, 0.1f },
    { "hard_gate_attack", "Attack", "ms", 0.1f, 100, 0.5f, 0.1f },
    { "hard_gate_hold", "Hold", "ms", 0, 1000, 15, 1 },
    { "hard_gate_release", "Release", "ms", 5, 3000, 60, 1 },
    { "hard_gate_range", "Range", "dB", 0, 100, 80, 0.1f },
    { "hard_gate_hysteresis", "Hysteresis", "dB", 0, 20, 6, 0.1f },
    { "hard_gate_sensitivity", "Sensitivity", "%", 0, 100, 50, 1 },
    { "hard_gate_high_pass", "Detector HP", "Hz", 20, 2000, 85, 1 },
    { "hard_gate_low_pass", "Detector LP", "Hz", 1000, 20000, 8000, 1 },
    { "soft_gate_on", "Enabled", "", 0, 1, 0, 1, true },
    { "soft_gate_threshold", "Threshold", "dBFS", -90, 0, -65, 0.1f },
    { "soft_gate_softness", "Softness", "%", 0, 100, 65, 1 },
    { "soft_gate_release", "Release", "ms", 5, 3000, 400, 1 },
    { "soft_gate_range", "Range", "dB", 0, 100, 15, 0.1f },
    { "soft_gate_attack", "Attack", "ms", 0.1f, 100, 2, 0.1f },
    { "soft_gate_hold", "Hold", "ms", 0, 1000, 100, 1 },
    { "soft_gate_knee", "Knee", "dB", 0, 24, 12, 0.1f },
    { "soft_gate_hysteresis", "Hysteresis", "dB", 0, 20, 3, 0.1f },
    { "adaptive_gate_on", "Enabled", "", 0, 1, 0, 1, true },
    { "adaptive_gate_sensitivity", "Sensitivity", "%", 0, 100, 55, 1 },
    { "adaptive_gate_margin", "Noise Margin", "dB", 3, 24, 10, 0.1f },
    { "adaptive_gate_speed", "Adaptation", "%", 0, 100, 35, 1 },
    { "adaptive_gate_release", "Release", "ms", 5, 3000, 260, 1 },
    { "adaptive_gate_threshold", "Threshold", "dBFS", -90, 0, -63, 0.1f },
    { "adaptive_gate_minimum", "Min Threshold", "dBFS", -90, -30, -78, 0.1f },
    { "adaptive_gate_maximum", "Max Threshold", "dBFS", -75, 0, -48, 0.1f },
    { "adaptive_gate_mode", "Mode", "", 0, 2, 1, 1 },
    { "adaptive_gate_freeze", "Freeze", "", 0, 1, 0, 1, true },
    { "adaptive_gate_range", "Range", "dB", 0, 100, 28, 0.1f },
    { "adaptive_gate_hysteresis", "Hysteresis", "dB", 0, 20, 5, 0.1f },
    { "studio_gate_on", "Enabled", "", 0, 1, 0, 1, true },
    { "studio_gate_threshold", "Threshold", "dBFS", -90, 0, -56, 0.1f },
    { "studio_gate_attack", "Attack", "ms", 0.1f, 100, 2, 0.1f },
    { "studio_gate_hold", "Hold", "ms", 0, 1000, 65, 1 },
    { "studio_gate_release", "Release", "ms", 5, 3000, 210, 1 },
    { "studio_gate_range", "Range", "dB", 0, 100, 45, 0.1f },
    { "studio_gate_hysteresis", "Hysteresis", "dB", 0, 20, 5, 0.1f },
    { "studio_gate_detector", "Detector", "", 0, 1, 0, 1 },
    { "studio_gate_average", "Averaging", "ms", 0.5f, 100, 8, 0.1f },
    { "studio_gate_high_pass", "Detector HP", "Hz", 20, 2000, 20, 1 },
    { "studio_gate_low_pass", "Detector LP", "Hz", 1000, 20000, 16000, 1 },
    { "studio_gate_link", "Stereo Link", "", 0, 1, 1, 1 },
    { "studio_gate_source", "Key Source", "", 0, 3, 0, 1 },
    { "studio_gate_lookahead", "3 ms Lookahead", "", 0, 1, 0, 1, true },
    { "keyed_gate_on", "Enabled", "", 0, 1, 0, 1, true },
    { "keyed_gate_threshold", "Threshold", "dBFS", -90, 0, -55, 0.1f },
    { "keyed_gate_attack", "Attack", "ms", 0.1f, 100, 1, 0.1f },
    { "keyed_gate_hold", "Hold", "ms", 0, 1000, 55, 1 },
    { "keyed_gate_release", "Release", "ms", 5, 3000, 160, 1 },
    { "keyed_gate_range", "Range", "dB", 0, 100, 48, 0.1f },
    { "keyed_gate_hysteresis", "Hysteresis", "dB", 0, 20, 5, 0.1f },
    { "keyed_gate_source", "Key Source", "", 0, 3, 1, 1 },
    { "keyed_gate_trim", "Key Trim", "dB", -24, 24, 0, 0.1f },
    { "keyed_gate_detector", "Detector", "", 0, 1, 0, 1 },
    { "keyed_gate_high_pass", "Detector HP", "Hz", 20, 2000, 60, 1 },
    { "keyed_gate_low_pass", "Detector LP", "Hz", 1000, 20000, 10000, 1 },
    { "spectral_suppressor_on", "Enabled", "", 0, 1, 0, 1, true },
    { "spectral_suppressor_reduction", "Reduction", "dB", 0, 40, 12, 0.1f },
    { "spectral_suppressor_sensitivity", "Sensitivity", "%", 0, 100, 50, 1 },
    { "spectral_suppressor_smoothing", "Smoothing", "ms", 5, 500, 90, 1 },
    { "spectral_suppressor_mix", "Mix", "%", 0, 100, 100, 1 },
    { "spectral_suppressor_learn", "Learn Noise", "", 0, 1, 0, 1, true },
    { "spectral_suppressor_tilt", "Frequency Tilt", "%", -100, 100, 15, 1 },
    { "spectral_suppressor_transient", "Transients", "%", 0, 100, 70, 1 },
    { "spectral_suppressor_freeze", "Freeze", "", 0, 1, 0, 1, true },
    { "spectral_suppressor_minimum", "Minimum Gain", "dB", -40, 0, -24, 0.1f },
    { "spectral_suppressor_artifact", "Artifact Control", "%", 0, 100, 55, 1 },
    { "expander_knee", "Knee", "dB", 0, 24, 6, 0.1f },
    { "drive_oversampling", "Oversampling", "", 0, 2, 1, 1 },
    { "amp_oversampling", "Oversampling", "", 0, 2, 1, 1 },
    { "british_oversampling", "Oversampling", "", 0, 1, 1, 1 },
    { "modern_oversampling", "Oversampling", "", 0, 1, 1, 1 },
    { "metal_oversampling", "Oversampling", "", 0, 1, 1, 1 },
    { "silicon_fuzz_oversampling", "Oversampling", "", 0, 1, 1, 1 },
    { "germanium_fuzz_oversampling", "Oversampling", "", 0, 1, 0, 1 },
    { "octave_fuzz_oversampling", "Oversampling", "", 0, 1, 0, 1 },
    { "cab_room", "Room", "%", 0, 100, 0, 1 },
    { "redvale_normal_gain", "Normal gain", "%", 0, 100, 50, 1 },
    { "redvale_normal_master", "Normal master", "dB", -24, 6, -4, 0.1f },
    { "redvale_overdrive", "Overdrive channel", "", 0, 1, 1, 1, true },
    { "redvale_bright", "Normal bright", "", 0, 1, 0, 1, true },
    { "redvale_crunch", "Normal crunch", "", 0, 1, 0, 1, true },
    { "redvale_standby", "Standby", "", 0, 1, 0, 1, true },
    { "ping_pong_pairs", "Paired repeats", "", 0, 1, 0, 1, true },
    { "redvale_drive_one_on", "Redvale Drive I", "", 0, 1, 0, 1, true },
    { "redvale_drive_one_gain", "Drive", "%", 0, 100, 25, 0.1f },
    { "redvale_drive_one_tone", "Tone", "%", 0, 100, 50, 0.1f },
    { "redvale_drive_one_level", "Level", "%", 0, 100, 65, 0.1f },
    { "redvale_drive_two_on", "Redvale Drive II", "", 0, 1, 0, 1, true },
    { "redvale_drive_two_gain", "Drive", "%", 0, 100, 25, 0.1f },
    { "redvale_drive_two_tone", "Tone", "%", 0, 100, 50, 0.1f },
    { "redvale_drive_two_level", "Level", "%", 0, 100, 65, 0.1f },
    { "redvale_drive_two_peak", "Hi Peak", "", 0, 1, 0, 1, true },
    { "redvale_chorus_on", "Redvale Chorus", "", 0, 1, 0, 1, true },
    { "redvale_chorus_rate", "Rate", "Hz", 0.1f, 6, 1.442f, 0.001f },
    { "redvale_chorus_depth", "Depth", "ms", 0, 3, 0.7f, 0.01f },
    { "redvale_chorus_delay", "Delay", "ms", 4, 25, 10.4f, 0.01f },
    { "redvale_chorus_mix", "Mix", "%", 0, 100, 100, 0.1f },
    { "ping_pong_dotted_quarter", "Dotted quarter", "", 0, 1, 0, 1, true },
    { "redvale_chorus_wide", "Wide", "", 0, 1, 0, 1, true },
    { "route_macro_a", "Routing A", "%", 0, 100, 50, 0.1f },
    { "route_macro_b", "Routing B", "%", 0, 100, 50, 0.1f },
    { "route_macro_c", "Routing C", "%", 0, 100, 50, 0.1f },
    { "route_macro_d", "Routing D", "%", 0, 100, 50, 0.1f }
}};

const std::array<Param, effectCount> effectSwitches { Param::gateOn, Param::compOn, Param::driveOn, Param::ampOn,
    Param::cabOn, Param::eqOn, Param::delayOn, Param::reverbOn, Param::chorusOn, Param::flangerOn, Param::phaserOn,
    Param::tremoloOn, Param::harmonicTremoloOn, Param::vibratoOn, Param::rotaryOn, Param::vibeOn, Param::autoPanOn,
    Param::bbdOn, Param::tapeOn, Param::pingPongOn, Param::reverseOn, Param::multiTapOn, Param::duckingOn, Param::modDelayOn,
    Param::shimmerOn, Param::roomOn, Param::plateOn, Param::springOn, Param::chamberOn, Param::cathedralOn, Param::ambientOn,
    Param::shimmerReverbOn, Param::reverseReverbOn, Param::convolutionReverbOn, Param::graphicEqOn, Param::tenBandEqOn,
    Param::highPassOn, Param::lowPassOn, Param::wahOn, Param::autoWahOn, Param::envelopeFilterOn, Param::resonantFilterOn,
    Param::acousticSimulatorOn, Param::transparentOn, Param::bluesOn, Param::midBoostOn, Param::britishOn,
    Param::hardClipOn, Param::modernOn, Param::metalOn, Param::siliconFuzzOn, Param::germaniumFuzzOn,
    Param::octaveFuzzOn, Param::tubeSaturationOn, Param::tapeSaturationOn, Param::cleanCrunchOn, Param::optoOn,
    Param::fetOn, Param::sustainOn, Param::suppressOn, Param::volumePedalOn, Param::expanderOn, Param::limiterOn,
    Param::cleanBoostOn, Param::analogChorusOn, Param::dimensionChorusOn, Param::throughZeroFlangerOn,
    Param::multiStagePhaserOn, Param::digitalDelayOn, Param::toneStackEqOn, Param::octaverOn, Param::pitchShiftOn,
    Param::detuneOn, Param::harmonyOn, Param::expressionPitchOn, Param::polyPitchOn, Param::freezeOn, Param::swellOn,
    Param::feedbackOn, Param::guitarSynthOn, Param::stereoWidthOn, Param::phaseInverterOn, Param::stereoBalanceOn,
    Param::standardGateOn, Param::hardGateOn, Param::softGateOn, Param::adaptiveGateOn,
    Param::studioGateOn, Param::keyedGateOn, Param::spectralSuppressorOn,
    Param::redvaleDriveOneOn, Param::redvaleDriveTwoOn, Param::redvaleChorusOn };

Values defaults() noexcept
{
    Values values {};
    for (std::size_t i = 0; i < values.size(); ++i)
        values[i] = parameters[i].initial;
    return values;
}

Values bounded(Values values) noexcept
{
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const auto& p = parameters[i];
        const auto safe = std::isfinite(values[i]) ? std::clamp(values[i], p.minimum, p.maximum) : p.initial;
        const auto id = static_cast<Param>(i);
        values[i] = p.toggle ? (safe >= 0.5f ? 1.0f : 0.0f)
            : (isOversamplingParameter(id) || !noiseParameterChoices(id).empty()) ? std::round(safe) : safe;
    }
    return values;
}

namespace
{
/// Initialize the common gate, amp, and cabinet settings for a Redvale factory rig.
Values redvaleRigValues(std::span<const Effect> chain)
{
    auto values = defaults();
    for (const auto control : effectSwitches)
        values[index(control)] = 0.0f;
    for (const auto effect : chain)
        values[index(effectSwitches[static_cast<std::size_t>(effect)])] = 1.0f;
    values[index(Param::gateThreshold)] = -80.0f;
    values[index(Param::ampModel)] = static_cast<float>(index(AmpModel::redvale));
    values[index(Param::cabLowCut)] = 25.0f;
    values[index(Param::cabHighCut)] = 14000.0f;
    return values;
}

/// Build the native Redvale lead rig from the measured overdrive, cabinet, and time-effect settings.
Preset redvaleLeadPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::amp, Effect::cabinet, Effect::pingPong,
                                        Effect::plateReverb };
    auto values = redvaleRigValues(chain);
    // Crosswind and Silverline blend down the dry path. Set the factory output
    // trim from the two full-rig DI comparisons after matching their wet returns.
    values[index(Param::output)] = 2.1f;
    values[index(Param::ampGain)] = 82.0f;
    values[index(Param::ampBass)] = 0.0f;
    values[index(Param::ampMiddle)] = 0.0f;
    values[index(Param::ampTreble)] = 1.0f;
    values[index(Param::ampPresence)] = 1.0f;
    values[index(Param::ampDepth)] = 3.0f;
    values[index(Param::ampMaster)] = -4.0f;
    values[index(Param::pingPongTime)] = 500.0f;
    values[index(Param::pingPongSync)] = 1.0f;
    values[index(Param::pingPongDivision)] = 0.0f;
    values[index(Param::pingPongPairs)] = 1.0f;
    values[index(Param::pingPongFeedback)] = 12.0f;
    values[index(Param::pingPongMix)] = 17.0f;
    values[index(Param::platePreDelay)] = 42.0f;
    values[index(Param::plateSize)] = 121.0f;
    values[index(Param::plateDecay)] = 2.31f;
    values[index(Param::plateDamping)] = 14000.0f;
    values[index(Param::plateDiffusion)] = 87.0f;
    values[index(Param::plateLowCut)] = 170.0f;
    values[index(Param::plateHighCut)] = 2120.0f;
    values[index(Param::plateWidth)] = 87.0f;
    values[index(Param::plateMix)] = 14.0f;
    return { "redvale-lead", "Redvale SLO Lead", "Lead", values, CabinetModel::redvale, chain };
}

/// Pair Drive I with the Normal channel's Bright and Crunch settings, voicing EQ, and a short plate.
Preset redvaleNeckCrunchPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::redvaleDriveOne, Effect::amp, Effect::cabinet,
                                        Effect::plateReverb, Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = 0.8f;
    values[index(Param::redvaleDriveOneGain)] = 17.2f;
    values[index(Param::redvaleDriveOneTone)] = 100.0f;
    values[index(Param::redvaleDriveOneLevel)] = 89.2f;
    values[index(Param::redvaleOverdrive)] = 0.0f;
    values[index(Param::redvaleCrunch)] = 1.0f;
    values[index(Param::redvaleBright)] = 1.0f;
    values[index(Param::ampBass)] = 0.0f;
    values[index(Param::ampMiddle)] = -3.0f;
    values[index(Param::ampTreble)] = 4.0f;
    values[index(Param::ampPresence)] = 2.0f;
    values[index(Param::ampDepth)] = -1.5f;
    values[index(Param::platePreDelay)] = 42.0f;
    values[index(Param::plateDecay)] = 0.55f;
    values[index(Param::plateDamping)] = 14000.0f;
    values[index(Param::plateMix)] = 9.0f;
    values[index(Param::tenBandEq125)] = -1.7f;
    values[index(Param::tenBandEq250)] = -0.3f;
    values[index(Param::tenBandEq500)] = 0.9f;
    values[index(Param::tenBandEq1k)] = -4.9f;
    values[index(Param::tenBandEq2k)] = -0.4f;
    values[index(Param::tenBandEq4k)] = 1.3f;
    values[index(Param::tenBandEq8k)] = 0.7f;
    values[index(Param::tenBandEq16k)] = 0.4f;
    return { "redvale-neck-crunch", "Redvale Neck Crunch", "Crunch", values, CabinetModel::redvale, chain };
}

/// Pair the low-drive Hi Peak setting with a saturated Redvale channel and the measured rhythm voicing.
Preset redvaleLowRhythmPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::redvaleDriveTwo, Effect::amp, Effect::cabinet,
                                        Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = -1.6f;
    values[index(Param::redvaleDriveTwoGain)] = 0.0f;
    values[index(Param::redvaleDriveTwoTone)] = 76.5f;
    values[index(Param::redvaleDriveTwoLevel)] = 84.0f;
    values[index(Param::redvaleDriveTwoPeak)] = 1.0f;
    values[index(Param::ampGain)] = 77.0f;
    values[index(Param::ampMaster)] = -10.0f;
    values[index(Param::ampBass)] = -3.0f;
    values[index(Param::ampMiddle)] = 1.5f;
    values[index(Param::ampTreble)] = 2.0f;
    values[index(Param::ampPresence)] = 3.0f;
    values[index(Param::ampDepth)] = -2.0f;
    values[index(Param::tenBandEq31)] = 0.4f;
    values[index(Param::tenBandEq62)] = -11.3f;
    values[index(Param::tenBandEq125)] = -1.7f;
    values[index(Param::tenBandEq250)] = -3.7f;
    values[index(Param::tenBandEq500)] = -4.0f;
    values[index(Param::tenBandEq1k)] = -3.4f;
    values[index(Param::tenBandEq4k)] = 1.9f;
    values[index(Param::tenBandEq8k)] = 2.7f;
    values[index(Param::tenBandEq16k)] = 1.5f;
    return { "redvale-low-rhythm", "Redvale Low Rhythm", "Rhythm", values, CabinetModel::redvale, chain };
}

/// Stack both overdrives into Normal Clean, then add eighth-note triplet echoes and a short plate.
Preset redvaleStackedDrivePreset()
{
    static constexpr std::array chain { Effect::gate, Effect::redvaleDriveOne, Effect::redvaleDriveTwo,
                                        Effect::amp, Effect::cabinet, Effect::bucketBrigade, Effect::plateReverb,
                                        Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = 10.0f;
    values[index(Param::redvaleDriveOneGain)] = 5.2f;
    values[index(Param::redvaleDriveOneTone)] = 71.8f;
    values[index(Param::redvaleDriveOneLevel)] = 79.0f;
    values[index(Param::redvaleDriveTwoGain)] = 89.1f;
    values[index(Param::redvaleDriveTwoTone)] = 62.5f;
    values[index(Param::redvaleDriveTwoLevel)] = 61.7f;
    values[index(Param::redvaleDriveTwoPeak)] = 1.0f;
    values[index(Param::redvaleOverdrive)] = 0.0f;
    values[index(Param::redvaleNormalGain)] = 29.0f;
    values[index(Param::redvaleNormalMaster)] = -1.0f;
    values[index(Param::ampBass)] = 7.0f;
    values[index(Param::ampMiddle)] = -2.0f;
    values[index(Param::ampTreble)] = 0.0f;
    values[index(Param::ampPresence)] = 2.0f;
    values[index(Param::ampDepth)] = -2.0f;
    values[index(Param::bbdTime)] = 167.0f;
    values[index(Param::bbdSync)] = 1.0f;
    values[index(Param::bbdDivision)] = 3.0f;
    values[index(Param::bbdFeedback)] = 12.0f;
    values[index(Param::bbdModulation)] = 0.0f;
    values[index(Param::bbdMix)] = 12.0f;
    values[index(Param::platePreDelay)] = 42.0f;
    values[index(Param::plateDecay)] = 1.05f;
    values[index(Param::plateDamping)] = 14000.0f;
    values[index(Param::plateMix)] = 20.0f;
    values[index(Param::tenBandEq31)] = 0.7f;
    values[index(Param::tenBandEq62)] = 1.2f;
    values[index(Param::tenBandEq125)] = 0.1f;
    values[index(Param::tenBandEq250)] = 0.8f;
    values[index(Param::tenBandEq500)] = 1.1f;
    values[index(Param::tenBandEq1k)] = -6.8f;
    values[index(Param::tenBandEq2k)] = -0.7f;
    values[index(Param::tenBandEq4k)] = 2.3f;
    values[index(Param::tenBandEq8k)] = 1.6f;
    values[index(Param::tenBandEq16k)] = 0.8f;
    return { "redvale-stacked-drive", "Redvale Stacked Drive", "Lead", values, CabinetModel::redvale, chain };
}

/// Set the measured Relay gain envelope and Redvale Chorus center and excursion for a clean rig.
void setRedvaleCleanPedals(Values& values, bool singleCoil)
{
    values[index(Param::compThreshold)] = singleCoil ? -37.7f : -28.5f;
    values[index(Param::compRatio)] = singleCoil ? 3.1f : 2.8f;
    values[index(Param::compAttack)] = 1.0f;
    values[index(Param::compRelease)] = singleCoil ? 49.0f : 78.0f;
    values[index(Param::compMakeup)] = singleCoil ? 10.5f : 2.3f;
    values[index(Param::redvaleChorusRate)] = 1.442f;
    values[index(Param::redvaleChorusDepth)] = singleCoil ? 0.28f : 0.71f;
    values[index(Param::redvaleChorusDelay)] = singleCoil ? 7.62f : 10.42f;
    values[index(Param::redvaleChorusMix)] = singleCoil ? 13.0f : 100.0f;
    values[index(Param::redvaleOverdrive)] = 0.0f;
}

/// Recall the higher-mix clean chorus with paired quarter-note echoes.
Preset redvaleCleanChorusPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::compressor, Effect::redvaleChorus, Effect::amp,
                                        Effect::cabinet, Effect::pingPong, Effect::plateReverb, Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    setRedvaleCleanPedals(values, false);
    values[index(Param::output)] = 6.4f;
    values[index(Param::redvaleNormalGain)] = 27.0f;
    values[index(Param::redvaleNormalMaster)] = -1.0f;
    values[index(Param::ampBass)] = 0.0f;
    values[index(Param::ampMiddle)] = -2.0f;
    values[index(Param::ampTreble)] = 3.7f;
    values[index(Param::ampPresence)] = 2.0f;
    values[index(Param::ampDepth)] = 0.0f;
    values[index(Param::pingPongSync)] = 1.0f;
    values[index(Param::pingPongPairs)] = 1.0f;
    values[index(Param::pingPongFeedback)] = 32.0f;
    values[index(Param::pingPongMix)] = 17.0f;
    values[index(Param::platePreDelay)] = 42.0f;
    values[index(Param::plateSize)] = 121.0f;
    values[index(Param::plateDecay)] = 2.62f;
    values[index(Param::plateDamping)] = 14000.0f;
    values[index(Param::plateDiffusion)] = 87.0f;
    values[index(Param::plateLowCut)] = 170.0f;
    values[index(Param::plateHighCut)] = 4300.0f;
    values[index(Param::plateWidth)] = 87.0f;
    values[index(Param::plateMix)] = 30.5f;
    values[index(Param::tenBandEq31)] = 0.6f;
    values[index(Param::tenBandEq62)] = 1.1f;
    values[index(Param::tenBandEq250)] = 1.5f;
    values[index(Param::tenBandEq500)] = 0.7f;
    values[index(Param::tenBandEq1k)] = -5.7f;
    values[index(Param::tenBandEq2k)] = -0.2f;
    values[index(Param::tenBandEq4k)] = 2.7f;
    values[index(Param::tenBandEq8k)] = 1.3f;
    values[index(Param::tenBandEq16k)] = 0.5f;
    return { "redvale-clean-chorus", "Redvale Clean Chorus", "Clean", values, CabinetModel::redvale, chain };
}

/// Recall the lower-mix chorus with stronger clean compression and a sustained plate.
Preset redvaleSingleCoilCleanPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::compressor, Effect::redvaleChorus, Effect::amp,
                                        Effect::cabinet, Effect::plateReverb, Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    setRedvaleCleanPedals(values, true);
    values[index(Param::output)] = 3.0f;
    values[index(Param::redvaleNormalGain)] = 88.9f;
    values[index(Param::redvaleNormalMaster)] = 3.7f;
    values[index(Param::ampBass)] = -4.0f;
    values[index(Param::ampMiddle)] = -5.5f;
    values[index(Param::ampTreble)] = 5.5f;
    values[index(Param::ampPresence)] = 1.0f;
    values[index(Param::ampDepth)] = 1.0f;
    values[index(Param::cabLowCut)] = 60.0f;
    values[index(Param::tenBandEq31)] = 0.4f;
    values[index(Param::tenBandEq62)] = -4.3f;
    values[index(Param::tenBandEq125)] = -2.4f;
    values[index(Param::tenBandEq250)] = -0.7f;
    values[index(Param::tenBandEq500)] = -2.3f;
    values[index(Param::tenBandEq1k)] = -6.5f;
    values[index(Param::tenBandEq4k)] = 3.1f;
    values[index(Param::tenBandEq8k)] = 1.1f;
    values[index(Param::tenBandEq16k)] = 0.5f;
    values[index(Param::platePreDelay)] = 60.0f;
    values[index(Param::plateSize)] = 121.0f;
    values[index(Param::plateDecay)] = 4.95f;
    values[index(Param::plateDamping)] = 14000.0f;
    values[index(Param::plateDiffusion)] = 87.0f;
    values[index(Param::plateLowCut)] = 200.0f;
    values[index(Param::plateHighCut)] = 8000.0f;
    values[index(Param::plateWidth)] = 87.0f;
    values[index(Param::plateMix)] = 20.5f;
    return { "redvale-single-coil-clean", "Redvale Single Coil Clean", "Clean", values, CabinetModel::redvale, chain };
}

/// Set the shared clean channel, slow chorus and fast compressor for the dotted-eighth rigs.
Values redvaleDottedCleanValues(std::span<const Effect> chain)
{
    auto values = redvaleRigValues(chain);
    values[index(Param::redvaleOverdrive)] = 0.0f;
    values[index(Param::redvaleNormalMaster)] = -1.0f;
    values[index(Param::ampPresence)] = 2.0f;
    values[index(Param::compThreshold)] = -34.9f;
    values[index(Param::compRatio)] = 3.1f;
    values[index(Param::compAttack)] = 1.0f;
    values[index(Param::compRelease)] = 58.0f;
    values[index(Param::redvaleChorusRate)] = 0.1f;
    values[index(Param::redvaleChorusDelay)] = 17.04f;
    values[index(Param::redvaleChorusDepth)] = 3.0f;
    values[index(Param::redvaleChorusWide)] = 1.0f;
    values[index(Param::redvaleChorusMix)] = 100.0f;
    return values;
}

/// Recall the 173 BPM internal dotted-eighth echoes and a long, gradually building stereo tail.
Preset redvaleAmbientCleanPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::compressor, Effect::redvaleChorus, Effect::amp,
                                        Effect::cabinet, Effect::pingPong, Effect::cathedralReverb, Effect::tenBandEq };
    auto values = redvaleDottedCleanValues(chain);
    values[index(Param::output)] = 8.3f;
    values[index(Param::compMakeup)] = 5.5f;
    values[index(Param::redvaleNormalGain)] = 40.0f;
    values[index(Param::pingPongTime)] = 260.0f;
    values[index(Param::pingPongPairs)] = 1.0f;
    values[index(Param::pingPongFeedback)] = 46.0f;
    values[index(Param::pingPongMix)] = 35.0f;
    // Highvault reaches the measured long decay within its supported range.
    values[index(Param::cathedralPreDelay)] = 20.0f;
    values[index(Param::cathedralSize)] = 92.0f;
    values[index(Param::cathedralDecay)] = 6.97f;
    values[index(Param::cathedralDamping)] = 9701.0f;
    values[index(Param::cathedralHighCut)] = 8205.0f;
    values[index(Param::cathedralLowCut)] = 108.0f;
    values[index(Param::cathedralDiffusion)] = 94.0f;
    values[index(Param::cathedralWidth)] = 97.0f;
    values[index(Param::cathedralModulation)] = 44.0f;
    values[index(Param::cathedralMix)] = 72.0f;
    values[index(Param::tenBandEq31)] = -0.4f;
    values[index(Param::tenBandEq62)] = -0.9f;
    values[index(Param::tenBandEq125)] = -2.8f;
    values[index(Param::tenBandEq250)] = -2.7f;
    values[index(Param::tenBandEq500)] = 3.6f;
    values[index(Param::tenBandEq1k)] = -7.6f;
    values[index(Param::tenBandEq2k)] = 1.8f;
    values[index(Param::tenBandEq4k)] = 3.1f;
    values[index(Param::tenBandEq8k)] = 1.3f;
    values[index(Param::tenBandEq16k)] = 0.6f;
    return { "redvale-ambient-clean", "Redvale Ambient Clean", "Ambient", values, CabinetModel::redvale, chain };
}

/// Recall a straight stereo repeat synced to the host's dotted eighth, followed by a short plate.
Preset redvaleCleanDot8Preset()
{
    static constexpr std::array chain { Effect::gate, Effect::compressor, Effect::redvaleChorus, Effect::amp,
                                        Effect::cabinet, Effect::digitalDelay, Effect::plateReverb, Effect::tenBandEq };
    auto values = redvaleDottedCleanValues(chain);
    values[index(Param::output)] = 9.0f;
    values[index(Param::compMakeup)] = 7.8f;
    values[index(Param::redvaleNormalGain)] = 27.0f;
    values[index(Param::ampMiddle)] = -2.0f;
    values[index(Param::ampDepth)] = -0.5f;
    values[index(Param::digitalDelayTime)] = 375.0f;
    values[index(Param::digitalDelaySync)] = 1.0f;
    values[index(Param::digitalDelayDivision)] = 2.0f;
    values[index(Param::digitalDelayFeedback)] = 32.0f;
    values[index(Param::digitalDelayDamping)] = 5100.0f;
    values[index(Param::digitalDelayMix)] = 53.0f;
    values[index(Param::platePreDelay)] = 41.0f;
    values[index(Param::plateSize)] = 97.0f;
    values[index(Param::plateDecay)] = 1.53f;
    values[index(Param::plateDamping)] = 13392.0f;
    values[index(Param::plateHighCut)] = 4709.0f;
    values[index(Param::plateLowCut)] = 100.0f;
    values[index(Param::plateDiffusion)] = 58.0f;
    values[index(Param::plateWidth)] = 93.0f;
    values[index(Param::plateModulation)] = 33.0f;
    values[index(Param::plateMix)] = 9.0f;
    values[index(Param::tenBandEq31)] = -0.9f;
    values[index(Param::tenBandEq62)] = -1.9f;
    values[index(Param::tenBandEq125)] = -3.7f;
    values[index(Param::tenBandEq250)] = 0.5f;
    values[index(Param::tenBandEq500)] = 1.0f;
    values[index(Param::tenBandEq1k)] = -3.9f;
    values[index(Param::tenBandEq2k)] = -0.2f;
    values[index(Param::tenBandEq4k)] = 3.2f;
    values[index(Param::tenBandEq8k)] = 1.4f;
    values[index(Param::tenBandEq16k)] = 0.6f;
    return { "redvale-clean-dot8", "Redvale Clean Dot8", "Clean", values, CabinetModel::redvale, chain };
}

/// Set the shared Bright Normal channel voicing for Soft Repeats and Warm & Clean.
Values redvaleBrightCleanValues(std::span<const Effect> chain)
{
    auto values = redvaleRigValues(chain);
    values[index(Param::redvaleOverdrive)] = 0.0f;
    values[index(Param::redvaleBright)] = 1.0f;
    values[index(Param::redvaleNormalGain)] = 50.0f;
    values[index(Param::ampBass)] = 3.0f;
    values[index(Param::ampMiddle)] = 1.0f;
    values[index(Param::ampTreble)] = 1.4f;
    values[index(Param::ampDepth)] = 1.5f;
    return values;
}

/// Recall the modulated clean rig with fixed 347 ms stereo echoes and a low-level long tail.
Preset redvaleSoftRepeatsPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::compressor, Effect::redvaleChorus, Effect::amp,
                                        Effect::cabinet, Effect::bucketBrigade, Effect::cathedralReverb, Effect::tenBandEq };
    auto values = redvaleBrightCleanValues(chain);
    values[index(Param::output)] = 0.7f;
    values[index(Param::gateThreshold)] = -85.0f;
    values[index(Param::compThreshold)] = -17.2f;
    values[index(Param::compRatio)] = 2.5f;
    values[index(Param::compAttack)] = 1.1f;
    values[index(Param::compRelease)] = 173.0f;
    values[index(Param::compMakeup)] = 6.7f;
    values[index(Param::redvaleChorusRate)] = 3.074f;
    values[index(Param::redvaleChorusDelay)] = 17.38f;
    values[index(Param::redvaleChorusDepth)] = 0.54f;
    values[index(Param::redvaleChorusMix)] = 73.0f;
    values[index(Param::redvaleNormalMaster)] = 0.0f;
    values[index(Param::ampPresence)] = 1.0f;
    values[index(Param::bbdTime)] = 347.0f;
    values[index(Param::bbdFeedback)] = 60.0f;
    values[index(Param::bbdModulation)] = 0.0f;
    values[index(Param::bbdMix)] = 24.0f;
    values[index(Param::cathedralPreDelay)] = 26.0f;
    values[index(Param::cathedralSize)] = 91.0f;
    values[index(Param::cathedralDecay)] = 6.82f;
    values[index(Param::cathedralDamping)] = 8437.0f;
    values[index(Param::cathedralHighCut)] = 9066.0f;
    values[index(Param::cathedralLowCut)] = 93.0f;
    values[index(Param::cathedralDiffusion)] = 97.0f;
    values[index(Param::cathedralWidth)] = 88.0f;
    values[index(Param::cathedralModulation)] = 20.0f;
    values[index(Param::cathedralMix)] = 14.0f;
    values[index(Param::tenBandEq31)] = 0.2f;
    values[index(Param::tenBandEq62)] = 0.4f;
    values[index(Param::tenBandEq125)] = -0.1f;
    values[index(Param::tenBandEq250)] = -0.9f;
    values[index(Param::tenBandEq500)] = 4.8f;
    values[index(Param::tenBandEq1k)] = -6.7f;
    values[index(Param::tenBandEq2k)] = -1.2f;
    values[index(Param::tenBandEq4k)] = 3.1f;
    values[index(Param::tenBandEq8k)] = 0.7f;
    values[index(Param::tenBandEq16k)] = 0.3f;
    return { "redvale-soft-repeats", "Redvale Soft Repeats", "Clean", values, CabinetModel::redvale, chain };
}

/// Recall slower compression and a darker, more prominent long tail on the Bright Normal channel.
Preset redvaleWarmCleanPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::compressor, Effect::amp, Effect::cabinet,
                                        Effect::cathedralReverb, Effect::tenBandEq };
    auto values = redvaleBrightCleanValues(chain);
    values[index(Param::output)] = 1.5f;
    values[index(Param::gateThreshold)] = -90.0f;
    values[index(Param::compThreshold)] = -21.8f;
    values[index(Param::compRatio)] = 1.9f;
    values[index(Param::compAttack)] = 9.4f;
    values[index(Param::compRelease)] = 124.0f;
    values[index(Param::compMakeup)] = 5.5f;
    values[index(Param::redvaleNormalMaster)] = -1.0f;
    values[index(Param::ampPresence)] = 1.3f;
    values[index(Param::cathedralPreDelay)] = 32.0f;
    values[index(Param::cathedralSize)] = 98.0f;
    values[index(Param::cathedralDecay)] = 6.12f;
    values[index(Param::cathedralDamping)] = 6555.0f;
    values[index(Param::cathedralHighCut)] = 4691.0f;
    values[index(Param::cathedralLowCut)] = 113.0f;
    values[index(Param::cathedralDiffusion)] = 76.0f;
    values[index(Param::cathedralWidth)] = 90.0f;
    values[index(Param::cathedralModulation)] = 43.0f;
    values[index(Param::cathedralMix)] = 38.0f;
    values[index(Param::tenBandEq31)] = -0.3f;
    values[index(Param::tenBandEq62)] = -0.7f;
    values[index(Param::tenBandEq125)] = -2.5f;
    values[index(Param::tenBandEq250)] = -0.4f;
    values[index(Param::tenBandEq500)] = 3.4f;
    values[index(Param::tenBandEq1k)] = -6.3f;
    values[index(Param::tenBandEq2k)] = -0.6f;
    values[index(Param::tenBandEq4k)] = 3.8f;
    values[index(Param::tenBandEq8k)] = 1.5f;
    values[index(Param::tenBandEq16k)] = 0.6f;
    return { "redvale-warm-clean", "Redvale Warm & Clean", "Clean", values, CabinetModel::redvale, chain };
}

/// Recall Normal Clean with a light plate and the calibrated Redvale cabinet voicing.
Preset redvalePlainCleanPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::amp, Effect::cabinet, Effect::plateReverb,
                                        Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = 0.4f;
    values[index(Param::redvaleOverdrive)] = 0.0f;
    values[index(Param::redvaleNormalGain)] = 45.0f;
    values[index(Param::redvaleNormalMaster)] = -1.0f;
    values[index(Param::ampPresence)] = 2.0f;
    values[index(Param::platePreDelay)] = 32.0f;
    values[index(Param::plateSize)] = 141.0f;
    values[index(Param::plateDecay)] = 1.16f;
    values[index(Param::plateDamping)] = 11984.0f;
    values[index(Param::plateHighCut)] = 13129.0f;
    values[index(Param::plateLowCut)] = 97.0f;
    values[index(Param::plateDiffusion)] = 58.0f;
    values[index(Param::plateWidth)] = 86.0f;
    values[index(Param::plateModulation)] = 30.0f;
    values[index(Param::plateMix)] = 21.0f;
    values[index(Param::tenBandEq31)] = 0.1f;
    values[index(Param::tenBandEq125)] = -1.2f;
    values[index(Param::tenBandEq250)] = -0.6f;
    values[index(Param::tenBandEq500)] = -1.0f;
    values[index(Param::tenBandEq1k)] = -5.2f;
    values[index(Param::tenBandEq2k)] = 1.3f;
    values[index(Param::tenBandEq4k)] = 3.6f;
    values[index(Param::tenBandEq8k)] = 1.5f;
    values[index(Param::tenBandEq16k)] = 0.7f;
    return { "redvale-plain-clean", "Redvale Plain Clean", "Clean", values, CabinetModel::redvale, chain };
}

/// Run Relay into Drive II with Hi Peak, followed by Normal Bright and a short plate.
Preset redvalePedalCrunchPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::compressor, Effect::redvaleDriveTwo, Effect::amp,
                                        Effect::cabinet, Effect::plateReverb, Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = 7.3f;
    values[index(Param::compThreshold)] = -28.6f;
    values[index(Param::compRatio)] = 2.7f;
    values[index(Param::compAttack)] = 1.0f;
    values[index(Param::compRelease)] = 78.0f;
    values[index(Param::compMakeup)] = 2.3f;
    values[index(Param::redvaleDriveTwoGain)] = 71.7f;
    values[index(Param::redvaleDriveTwoTone)] = 21.3f;
    values[index(Param::redvaleDriveTwoLevel)] = 70.0f;
    values[index(Param::redvaleDriveTwoPeak)] = 1.0f;
    values[index(Param::redvaleOverdrive)] = 0.0f;
    values[index(Param::redvaleBright)] = 1.0f;
    values[index(Param::redvaleNormalGain)] = 27.0f;
    values[index(Param::redvaleNormalMaster)] = -1.0f;
    values[index(Param::ampMiddle)] = -3.0f;
    values[index(Param::ampPresence)] = 2.0f;
    values[index(Param::ampDepth)] = 2.0f;
    values[index(Param::platePreDelay)] = 35.0f;
    values[index(Param::plateSize)] = 141.0f;
    values[index(Param::plateDecay)] = 1.34f;
    values[index(Param::plateDamping)] = 12490.0f;
    values[index(Param::plateHighCut)] = 3528.0f;
    values[index(Param::plateLowCut)] = 134.0f;
    values[index(Param::plateDiffusion)] = 96.0f;
    values[index(Param::plateWidth)] = 82.0f;
    values[index(Param::plateModulation)] = 29.0f;
    values[index(Param::plateMix)] = 33.0f;
    values[index(Param::tenBandEq31)] = 0.9f;
    values[index(Param::tenBandEq62)] = 1.6f;
    values[index(Param::tenBandEq125)] = 0.9f;
    values[index(Param::tenBandEq250)] = -0.7f;
    values[index(Param::tenBandEq500)] = -1.2f;
    values[index(Param::tenBandEq1k)] = -7.9f;
    values[index(Param::tenBandEq2k)] = -1.5f;
    values[index(Param::tenBandEq4k)] = 5.1f;
    values[index(Param::tenBandEq8k)] = 2.1f;
    values[index(Param::tenBandEq16k)] = 0.9f;
    return { "redvale-pedal-crunch", "Redvale Pedal Crunch", "Crunch", values, CabinetModel::redvale, chain };
}

/// Recall the Normal channel in Bright Crunch with a short, low-level plate tail.
Preset redvaleCrunchPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::amp, Effect::cabinet, Effect::plateReverb,
                                        Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = 1.8f;
    values[index(Param::redvaleOverdrive)] = 0.0f;
    values[index(Param::redvaleCrunch)] = 1.0f;
    values[index(Param::redvaleBright)] = 1.0f;
    values[index(Param::redvaleNormalGain)] = 81.0f;
    values[index(Param::redvaleNormalMaster)] = -5.5f;
    values[index(Param::ampBass)] = 0.0f;
    values[index(Param::ampMiddle)] = 0.0f;
    values[index(Param::ampTreble)] = 1.0f;
    values[index(Param::ampPresence)] = 0.7f;
    values[index(Param::platePreDelay)] = 31.0f;
    values[index(Param::plateSize)] = 144.0f;
    values[index(Param::plateDecay)] = 1.77f;
    values[index(Param::plateDamping)] = 13954.0f;
    values[index(Param::plateHighCut)] = 15415.0f;
    values[index(Param::plateLowCut)] = 99.0f;
    values[index(Param::plateDiffusion)] = 64.0f;
    values[index(Param::plateWidth)] = 96.0f;
    values[index(Param::plateModulation)] = 11.0f;
    values[index(Param::plateMix)] = 12.5f;
    values[index(Param::tenBandEq31)] = 0.3f;
    values[index(Param::tenBandEq62)] = 0.6f;
    values[index(Param::tenBandEq125)] = -0.4f;
    values[index(Param::tenBandEq250)] = -0.8f;
    values[index(Param::tenBandEq500)] = 0.8f;
    values[index(Param::tenBandEq1k)] = -3.8f;
    values[index(Param::tenBandEq2k)] = -0.4f;
    values[index(Param::tenBandEq4k)] = 0.7f;
    values[index(Param::tenBandEq8k)] = 0.3f;
    values[index(Param::tenBandEq16k)] = 0.2f;
    return { "redvale-crunch", "Redvale Crunch", "Crunch", values, CabinetModel::redvale, chain };
}

/// Feed Redvale Chorus into Bright Crunch and recall paired quarter-note echoes at the current tempo.
Preset redvaleDirtyArpeggiosPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::redvaleChorus, Effect::amp, Effect::cabinet,
                                        Effect::pingPong, Effect::plateReverb, Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = 9.0f;
    values[index(Param::gateThreshold)] = -75.0f;
    values[index(Param::redvaleChorusRate)] = 2.06f;
    values[index(Param::redvaleChorusDelay)] = 11.18f;
    values[index(Param::redvaleChorusDepth)] = 0.67f;
    values[index(Param::redvaleChorusMix)] = 29.0f;
    values[index(Param::redvaleOverdrive)] = 0.0f;
    values[index(Param::redvaleCrunch)] = 1.0f;
    values[index(Param::redvaleBright)] = 1.0f;
    values[index(Param::redvaleNormalGain)] = 44.0f;
    values[index(Param::redvaleNormalMaster)] = -7.8f;
    values[index(Param::ampBass)] = 0.0f;
    values[index(Param::ampMiddle)] = -0.2f;
    values[index(Param::ampTreble)] = 4.9f;
    values[index(Param::ampPresence)] = 0.0f;
    values[index(Param::pingPongSync)] = 1.0f;
    values[index(Param::pingPongDivision)] = 0.0f;
    values[index(Param::pingPongPairs)] = 1.0f;
    values[index(Param::pingPongFeedback)] = 18.0f;
    values[index(Param::pingPongMix)] = 29.0f;
    values[index(Param::platePreDelay)] = 31.0f;
    values[index(Param::plateSize)] = 146.0f;
    values[index(Param::plateDecay)] = 3.06f;
    values[index(Param::plateDamping)] = 13380.0f;
    values[index(Param::plateHighCut)] = 6407.0f;
    values[index(Param::plateLowCut)] = 121.0f;
    values[index(Param::plateDiffusion)] = 63.0f;
    values[index(Param::plateWidth)] = 92.0f;
    values[index(Param::plateModulation)] = 40.0f;
    values[index(Param::plateMix)] = 29.0f;
    values[index(Param::tenBandEq31)] = 0.4f;
    values[index(Param::tenBandEq62)] = 0.7f;
    values[index(Param::tenBandEq125)] = -1.2f;
    values[index(Param::tenBandEq250)] = -1.2f;
    values[index(Param::tenBandEq500)] = 0.8f;
    values[index(Param::tenBandEq1k)] = -5.0f;
    values[index(Param::tenBandEq2k)] = -0.3f;
    values[index(Param::tenBandEq4k)] = 3.2f;
    values[index(Param::tenBandEq8k)] = 1.6f;
    values[index(Param::tenBandEq16k)] = 0.7f;
    return { "redvale-dirty-arpeggios", "Redvale Dirty Arpeggios", "Crunch", values, CabinetModel::redvale, chain };
}

/// Feed fixed eighth-note echo pairs into a fully wet, long Highvault tail.
Preset redvaleFarFarAwayPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::compressor, Effect::amp, Effect::cabinet,
                                        Effect::pingPong, Effect::cathedralReverb, Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = 4.9f;
    values[index(Param::gateThreshold)] = -90.0f;
    values[index(Param::compThreshold)] = -21.8f;
    values[index(Param::compRatio)] = 1.9f;
    values[index(Param::compAttack)] = 9.3f;
    values[index(Param::compRelease)] = 124.0f;
    values[index(Param::compMakeup)] = 8.2f;
    values[index(Param::redvaleOverdrive)] = 0.0f;
    values[index(Param::redvaleBright)] = 1.0f;
    values[index(Param::redvaleNormalGain)] = 26.0f;
    values[index(Param::redvaleNormalMaster)] = 1.0f;
    values[index(Param::ampBass)] = 3.6f;
    values[index(Param::ampMiddle)] = 1.4f;
    values[index(Param::ampTreble)] = 2.6f;
    values[index(Param::ampPresence)] = 2.3f;
    values[index(Param::ampDepth)] = 2.8f;
    values[index(Param::pingPongTime)] = 174.0f;
    values[index(Param::pingPongPairs)] = 1.0f;
    values[index(Param::pingPongFeedback)] = 70.0f;
    values[index(Param::pingPongMix)] = 49.0f;
    values[index(Param::cathedralPreDelay)] = 30.0f;
    values[index(Param::cathedralSize)] = 97.0f;
    values[index(Param::cathedralDecay)] = 8.94f;
    values[index(Param::cathedralDamping)] = 9519.0f;
    values[index(Param::cathedralHighCut)] = 13486.0f;
    values[index(Param::cathedralLowCut)] = 77.0f;
    values[index(Param::cathedralDiffusion)] = 96.0f;
    values[index(Param::cathedralWidth)] = 94.0f;
    values[index(Param::cathedralModulation)] = 39.0f;
    values[index(Param::cathedralMix)] = 100.0f;
    values[index(Param::tenBandEq31)] = -0.9f;
    values[index(Param::tenBandEq62)] = -1.9f;
    values[index(Param::tenBandEq125)] = -4.5f;
    values[index(Param::tenBandEq250)] = 0.7f;
    values[index(Param::tenBandEq500)] = 3.1f;
    values[index(Param::tenBandEq1k)] = -6.6f;
    values[index(Param::tenBandEq2k)] = -0.6f;
    values[index(Param::tenBandEq4k)] = 5.4f;
    values[index(Param::tenBandEq8k)] = 2.3f;
    values[index(Param::tenBandEq16k)] = 1.0f;
    return { "redvale-far-far-away", "Redvale Far Far Away", "Ambient", values, CabinetModel::redvale, chain };
}

/// Recall the compressed chorus rig with tempo-synced dotted-quarter echoes and a dark reverb tail.
Preset redvaleKornyShoegazePreset()
{
    static constexpr std::array chain { Effect::gate, Effect::compressor, Effect::redvaleChorus, Effect::amp,
                                        Effect::cabinet, Effect::pingPong, Effect::cathedralReverb, Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::input)] = 3.0f;
    values[index(Param::output)] = 7.8f;
    values[index(Param::gateThreshold)] = -67.4f;
    values[index(Param::compThreshold)] = -34.0f;
    values[index(Param::compRatio)] = 3.4f;
    values[index(Param::compAttack)] = 1.0f;
    values[index(Param::compRelease)] = 31.0f;
    values[index(Param::compMakeup)] = 18.0f;
    values[index(Param::redvaleChorusRate)] = 3.123f;
    values[index(Param::redvaleChorusDelay)] = 19.15f;
    values[index(Param::redvaleChorusDepth)] = 0.85f;
    values[index(Param::redvaleChorusMix)] = 73.0f;
    values[index(Param::redvaleOverdrive)] = 0.0f;
    values[index(Param::redvaleBright)] = 1.0f;
    values[index(Param::redvaleNormalGain)] = 100.0f;
    values[index(Param::redvaleNormalMaster)] = -5.0f;
    values[index(Param::ampBass)] = 2.9f;
    values[index(Param::ampMiddle)] = 1.3f;
    values[index(Param::ampTreble)] = 6.0f;
    values[index(Param::ampPresence)] = 3.2f;
    values[index(Param::ampDepth)] = 2.0f;
    values[index(Param::pingPongSync)] = 1.0f;
    values[index(Param::pingPongDottedQuarter)] = 1.0f;
    values[index(Param::pingPongPairs)] = 1.0f;
    values[index(Param::pingPongFeedback)] = 33.0f;
    values[index(Param::pingPongMix)] = 20.0f;
    values[index(Param::cathedralPreDelay)] = 22.0f;
    values[index(Param::cathedralSize)] = 99.0f;
    values[index(Param::cathedralDecay)] = 7.39f;
    values[index(Param::cathedralDamping)] = 5693.0f;
    values[index(Param::cathedralHighCut)] = 2728.0f;
    values[index(Param::cathedralLowCut)] = 110.0f;
    values[index(Param::cathedralDiffusion)] = 73.0f;
    values[index(Param::cathedralWidth)] = 85.0f;
    values[index(Param::cathedralModulation)] = 23.0f;
    values[index(Param::cathedralMix)] = 30.0f;
    values[index(Param::tenBandEq31)] = 0.9f;
    values[index(Param::tenBandEq62)] = 1.7f;
    values[index(Param::tenBandEq125)] = 1.0f;
    values[index(Param::tenBandEq250)] = -0.7f;
    values[index(Param::tenBandEq500)] = 1.1f;
    values[index(Param::tenBandEq1k)] = -5.4f;
    values[index(Param::tenBandEq2k)] = -2.4f;
    values[index(Param::tenBandEq4k)] = 3.6f;
    values[index(Param::tenBandEq8k)] = 0.3f;
    values[index(Param::tenBandEq16k)] = 0.1f;
    return { "redvale-korny-shoegaze", "Redvale Korny Shoegaze", "Ambient", values, CabinetModel::redvale, chain };
}

/// Push the Overdrive channel with Drive II at minimum Drive and retain the dry rhythm response.
Preset redvaleAllRoundPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::redvaleDriveTwo, Effect::amp, Effect::cabinet,
                                        Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = 0.0f;
    values[index(Param::gateThreshold)] = -77.0f;
    values[index(Param::redvaleDriveTwoGain)] = 0.0f;
    values[index(Param::redvaleDriveTwoTone)] = 68.4f;
    values[index(Param::redvaleDriveTwoLevel)] = 89.1f;
    values[index(Param::redvaleDriveTwoPeak)] = 1.0f;
    values[index(Param::ampGain)] = 26.0f;
    values[index(Param::ampMaster)] = -8.0f;
    values[index(Param::ampBass)] = 2.0f;
    values[index(Param::ampMiddle)] = 3.8f;
    values[index(Param::ampTreble)] = 1.6f;
    values[index(Param::ampPresence)] = 2.3f;
    return { "redvale-all-round", "Redvale All-round", "Rhythm", values, CabinetModel::redvale, chain };
}

/// Recall a lightly driven Overdrive channel with Drive I and a low-level short plate.
Preset redvaleBoxyRockPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::redvaleDriveOne, Effect::amp, Effect::cabinet,
                                        Effect::plateReverb, Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = 0.0f;
    values[index(Param::gateThreshold)] = -85.0f;
    values[index(Param::redvaleDriveOneGain)] = 0.0f;
    values[index(Param::redvaleDriveOneTone)] = 67.5f;
    values[index(Param::redvaleDriveOneLevel)] = 64.5f;
    values[index(Param::ampGain)] = 25.0f;
    values[index(Param::ampMaster)] = 1.0f;
    values[index(Param::ampBass)] = 0.0f;
    values[index(Param::ampMiddle)] = 0.0f;
    values[index(Param::ampTreble)] = 1.8f;
    values[index(Param::ampPresence)] = 1.7f;
    values[index(Param::platePreDelay)] = 34.0f;
    values[index(Param::plateSize)] = 141.0f;
    values[index(Param::plateDecay)] = 0.74f;
    values[index(Param::plateDamping)] = 9712.0f;
    values[index(Param::plateHighCut)] = 7524.0f;
    values[index(Param::plateLowCut)] = 105.0f;
    values[index(Param::plateDiffusion)] = 58.0f;
    values[index(Param::plateWidth)] = 77.0f;
    values[index(Param::plateModulation)] = 22.0f;
    values[index(Param::plateMix)] = 14.0f;
    return { "redvale-boxy-rock", "Redvale Boxy Rock", "Crunch", values, CabinetModel::redvale, chain };
}

/// Recall the non-artist Default voicing with the Overdrive channel and no preamp pedals or ambience.
Preset redvaleDefaultPreset()
{
    static constexpr std::array chain { Effect::gate, Effect::amp, Effect::cabinet, Effect::tenBandEq };
    auto values = redvaleRigValues(chain);
    values[index(Param::output)] = 0.6f;
    values[index(Param::ampGain)] = 90.0f;
    values[index(Param::ampMaster)] = -7.0f;
    values[index(Param::ampBass)] = 4.2f;
    values[index(Param::ampMiddle)] = 3.8f;
    values[index(Param::ampTreble)] = 4.0f;
    values[index(Param::ampPresence)] = 2.4f;
    values[index(Param::redvaleNormalGain)] = 69.0f;
    values[index(Param::redvaleNormalMaster)] = -0.5f;
    values[index(Param::redvaleBright)] = 1.0f;
    values[index(Param::redvaleCrunch)] = 1.0f;
    values[index(Param::tenBandEq31)] = 0.1f;
    values[index(Param::tenBandEq125)] = -1.6f;
    values[index(Param::tenBandEq250)] = -3.2f;
    values[index(Param::tenBandEq500)] = -3.1f;
    values[index(Param::tenBandEq1k)] = -1.3f;
    values[index(Param::tenBandEq2k)] = -0.1f;
    values[index(Param::tenBandEq4k)] = 4.3f;
    values[index(Param::tenBandEq8k)] = 2.2f;
    values[index(Param::tenBandEq16k)] = 1.0f;
    return { "redvale-default", "Redvale Default", "Rhythm", values, CabinetModel::redvale, chain };
}
} // namespace

std::span<const Preset> factoryPresets()
{
    static const auto presets = []
    {
        auto lead = defaults();
        lead[index(Param::driveGain)] = 22;
        for (const auto effect : { Param::gateOn, Param::compOn, Param::eqOn, Param::delayOn, Param::reverbOn })
            lead[index(effect)] = 1;
        auto clean = lead;
        clean[index(Param::driveOn)] = 0;
        clean[index(Param::ampGain)] = 5;
        clean[index(Param::ampMaster)] = 0;
        clean[index(Param::compRatio)] = 2;
        clean[index(Param::delayOn)] = 0;
        clean[index(Param::reverbMix)] = 11;
        clean[index(Param::eqGain)] = -1;
        auto breakup = clean;
        breakup[index(Param::driveOn)] = 1;
        breakup[index(Param::driveGain)] = 9;
        breakup[index(Param::ampGain)] = 22;
        breakup[index(Param::ampMaster)] = -5;
        breakup[index(Param::ampTreble)] = 0.5f;
        auto ambient = lead;
        ambient[index(Param::ampGain)] = 28;
        ambient[index(Param::driveOn)] = 0;
        ambient[index(Param::delayTime)] = 450;
        ambient[index(Param::delayFeedback)] = 48;
        ambient[index(Param::delayMix)] = 29;
        ambient[index(Param::reverbDecay)] = 5.0f;
        ambient[index(Param::reverbMix)] = 31;
        return std::array {
            Preset { "singing-lead", "Singing Lead", "Melodic lead", lead },
            Preset { "crystal-clean", "Crystal Clean", "Clean", clean },
            Preset { "warm-breakup", "Warm Breakup", "Blues", breakup },
            Preset { "distant-lights", "Distant Lights", "Ambient", ambient }
        };
    }();
    return presets;
}

std::span<const Preset> studioPresets()
{
    static const auto presets = []
    {
        auto lead = defaults();
        auto clean = lead;
        clean[index(Param::driveOn)] = 0;
        clean[index(Param::ampGain)] = 8;
        clean[index(Param::ampMaster)] = -1;
        auto crunch = lead;
        crunch[index(Param::driveGain)] = 68;
        crunch[index(Param::driveTone)] = 57;
        crunch[index(Param::ampGain)] = 58;
        crunch[index(Param::ampMaster)] = -8;
        auto harbor = clean;
        harbor[index(Param::ampModel)] = static_cast<float>(index(AmpModel::harbor));
        harbor[index(Param::ampGain)] = 25;
        harbor[index(Param::ampBass)] = 2;
        harbor[index(Param::ampMiddle)] = -1;
        harbor[index(Param::ampTreble)] = 2;
        harbor[index(Param::ampPresence)] = 1;
        harbor[index(Param::ampSag)] = 12;
        harbor[index(Param::ampMaster)] = 0;
        auto sterling = clean;
        sterling[index(Param::ampModel)] = static_cast<float>(index(AmpModel::sterling));
        sterling[index(Param::ampGain)] = 19;
        sterling[index(Param::ampBass)] = 2;
        sterling[index(Param::ampMiddle)] = 0;
        sterling[index(Param::ampTreble)] = 2;
        sterling[index(Param::ampPresence)] = 0;
        sterling[index(Param::ampSag)] = 7;
        sterling[index(Param::ampMaster)] = -1;
        auto fieldnote = clean;
        fieldnote[index(Param::ampModel)] = static_cast<float>(index(AmpModel::fieldnote));
        fieldnote[index(Param::ampGain)] = 66;
        fieldnote[index(Param::ampBass)] = 1;
        fieldnote[index(Param::ampMiddle)] = 1;
        fieldnote[index(Param::ampTreble)] = 1;
        fieldnote[index(Param::ampPresence)] = 2;
        fieldnote[index(Param::ampSag)] = 41;
        fieldnote[index(Param::ampBias)] = 68;
        fieldnote[index(Param::ampMaster)] = -2;
        auto ironwake = clean;
        ironwake[index(Param::ampModel)] = static_cast<float>(index(AmpModel::ironwake));
        ironwake[index(Param::ampGain)] = 67;
        ironwake[index(Param::ampBass)] = 1;
        ironwake[index(Param::ampMiddle)] = -2;
        ironwake[index(Param::ampTreble)] = 1;
        ironwake[index(Param::ampPresence)] = 1;
        ironwake[index(Param::ampSag)] = 10;
        ironwake[index(Param::ampResonance)] = 3;
        ironwake[index(Param::ampTight)] = 1;
        ironwake[index(Param::ampMaster)] = -8;
        auto crownline = clean;
        crownline[index(Param::ampModel)] = static_cast<float>(index(AmpModel::crownline));
        crownline[index(Param::ampGain)] = 53;
        crownline[index(Param::ampBass)] = -1;
        crownline[index(Param::ampMiddle)] = 1;
        crownline[index(Param::ampTreble)] = 2;
        crownline[index(Param::ampPresence)] = 1;
        crownline[index(Param::ampSag)] = 32;
        crownline[index(Param::ampCut)] = 24;
        crownline[index(Param::ampChime)] = 1;
        crownline[index(Param::ampMaster)] = -4;
        auto rookwell = clean;
        rookwell[index(Param::ampModel)] = static_cast<float>(index(AmpModel::rookwell));
        rookwell[index(Param::ampGain)] = 61;
        rookwell[index(Param::ampBass)] = 1;
        rookwell[index(Param::ampMiddle)] = 2;
        rookwell[index(Param::ampTreble)] = 0;
        rookwell[index(Param::ampPresence)] = 1;
        rookwell[index(Param::ampSag)] = 36;
        rookwell[index(Param::ampChannelMix)] = 42;
        rookwell[index(Param::ampMaster)] = -6;
        auto northwick = clean;
        northwick[index(Param::ampModel)] = static_cast<float>(index(AmpModel::northwick));
        northwick[index(Param::ampGain)] = 56;
        northwick[index(Param::ampBass)] = 1;
        northwick[index(Param::ampMiddle)] = 3;
        northwick[index(Param::ampTreble)] = 0;
        northwick[index(Param::ampPresence)] = 1;
        northwick[index(Param::ampSag)] = 26;
        northwick[index(Param::ampDamping)] = 48;
        northwick[index(Param::ampMaster)] = -6;
        auto loxley = clean;
        loxley[index(Param::ampModel)] = static_cast<float>(index(AmpModel::loxley));
        loxley[index(Param::ampGain)] = 62;
        loxley[index(Param::ampBass)] = 0;
        loxley[index(Param::ampMiddle)] = 2;
        loxley[index(Param::ampTreble)] = 0;
        loxley[index(Param::ampPresence)] = 1;
        loxley[index(Param::ampSag)] = 27;
        loxley[index(Param::ampFocus)] = 48;
        loxley[index(Param::ampCascade)] = 1;
        loxley[index(Param::ampMaster)] = -7;
        auto juniper = clean;
        juniper[index(Param::ampModel)] = static_cast<float>(index(AmpModel::juniper));
        juniper[index(Param::ampGain)] = 47;
        juniper[index(Param::ampBass)] = 0;
        juniper[index(Param::ampMiddle)] = 1;
        juniper[index(Param::ampTreble)] = 0;
        juniper[index(Param::ampPresence)] = 1;
        juniper[index(Param::ampSag)] = 24;
        juniper[index(Param::ampBloom)] = 58;
        juniper[index(Param::ampFat)] = 1;
        juniper[index(Param::ampMaster)] = -4;
        auto orison = clean;
        orison[index(Param::ampModel)] = static_cast<float>(index(AmpModel::orison));
        orison[index(Param::ampGain)] = 58;
        orison[index(Param::ampBass)] = 0;
        orison[index(Param::ampMiddle)] = 2;
        orison[index(Param::ampTreble)] = 1;
        orison[index(Param::ampPresence)] = 1;
        orison[index(Param::ampSag)] = 26;
        orison[index(Param::ampSustain)] = 56;
        orison[index(Param::ampSilk)] = 1;
        orison[index(Param::ampMaster)] = -7;
        auto strata = clean;
        strata[index(Param::ampModel)] = static_cast<float>(index(AmpModel::strata));
        strata[index(Param::ampGain)] = 67;
        strata[index(Param::ampBass)] = 2;
        strata[index(Param::ampMiddle)] = 0.5f;
        strata[index(Param::ampTreble)] = 1.5f;
        strata[index(Param::ampPresence)] = 1;
        strata[index(Param::ampSag)] = 13;
        strata[index(Param::ampLowDrive)] = 28;
        strata[index(Param::ampContour)] = 1;
        strata[index(Param::ampMaster)] = -8;
        auto marlow = clean;
        marlow[index(Param::ampModel)] = static_cast<float>(index(AmpModel::marlow));
        marlow[index(Param::ampGain)] = 28;
        marlow[index(Param::ampBass)] = 0;
        marlow[index(Param::ampMiddle)] = 1;
        marlow[index(Param::ampTreble)] = 0;
        marlow[index(Param::ampPresence)] = 0;
        marlow[index(Param::ampSag)] = 12;
        marlow[index(Param::ampWarmth)] = 46;
        marlow[index(Param::ampMaster)] = 1;
        auto alder = clean;
        alder[index(Param::ampModel)] = static_cast<float>(index(AmpModel::alder));
        alder[index(Param::ampGain)] = 34;
        alder[index(Param::ampBass)] = 0;
        alder[index(Param::ampMiddle)] = 0;
        alder[index(Param::ampTreble)] = 0;
        alder[index(Param::ampPresence)] = 0;
        alder[index(Param::ampSag)] = 6;
        alder[index(Param::ampMaster)] = -1;
        alder[index(Param::cabOn)] = 0;
        auto trestle = clean;
        trestle[index(Param::ampModel)] = static_cast<float>(index(AmpModel::trestle));
        trestle[index(Param::ampGain)] = 44;
        trestle[index(Param::ampBass)] = 1.5f;
        trestle[index(Param::ampMiddle)] = 1;
        trestle[index(Param::ampTreble)] = 0;
        trestle[index(Param::ampPresence)] = 0;
        trestle[index(Param::ampSag)] = 24;
        trestle[index(Param::ampDriveBlend)] = 34;
        trestle[index(Param::ampDeep)] = 1;
        trestle[index(Param::ampMaster)] = -3;
        trestle[index(Param::cabOn)] = 0;
        auto trestleCab = trestle;
        trestleCab[index(Param::cabOn)] = 1;
        trestleCab[index(Param::cabLowCut)] = 25;
        trestleCab[index(Param::cabHighCut)] = 5500;
        auto fieldnoteOpen = fieldnote;
        fieldnoteOpen[index(Param::ampGain)] = 45;
        fieldnoteOpen[index(Param::ampBass)] = 0;
        fieldnoteOpen[index(Param::ampMaster)] = -4;
        fieldnoteOpen[index(Param::cabLowCut)] = 70;
        fieldnoteOpen[index(Param::cabHighCut)] = 7600;
        auto rookwellClosed = rookwell;
        rookwellClosed[index(Param::ampGain)] = 64;
        rookwellClosed[index(Param::ampMaster)] = -7;
        rookwellClosed[index(Param::cabLowCut)] = 74;
        rookwellClosed[index(Param::cabHighCut)] = 6800;
        auto sterlingTwin = sterling;
        sterlingTwin[index(Param::ampBass)] = 1;
        sterlingTwin[index(Param::ampTreble)] = 1;
        sterlingTwin[index(Param::cabLowCut)] = 75;
        sterlingTwin[index(Param::cabHighCut)] = 7700;
        auto fieldnotePractice = fieldnote;
        fieldnotePractice[index(Param::ampGain)] = 53;
        fieldnotePractice[index(Param::ampTreble)] = 0;
        fieldnotePractice[index(Param::ampPresence)] = 0;
        fieldnotePractice[index(Param::ampMaster)] = -7;
        fieldnotePractice[index(Param::cabLowCut)] = 90;
        fieldnotePractice[index(Param::cabHighCut)] = 5700;
        auto harborSingle = harbor;
        harborSingle[index(Param::ampGain)] = 31;
        harborSingle[index(Param::ampBass)] = 1;
        harborSingle[index(Param::ampTreble)] = 1;
        harborSingle[index(Param::cabLowCut)] = 76;
        harborSingle[index(Param::cabHighCut)] = 7000;
        auto juniperFourTen = juniper;
        juniperFourTen[index(Param::cabLowCut)] = 68;
        juniperFourTen[index(Param::cabHighCut)] = 6800;

        static constexpr std::array gatedAmpChain { Effect::softGate, Effect::drive, Effect::amp, Effect::cabinet };
        /// Extend the stock amp layout with input cleanup while retaining its custom cabinet recall policy.
        const auto gatedAmp = [](const char* id, const char* name, const char* category, Values values)
        {
            enablePresetInputGate(values);
            Preset preset { id, name, category, values, CabinetModel::foundry, gatedAmpChain };
            preset.preserveCustomCabinet = true;
            return preset;
        };
        const std::array current {
            Preset { "vesper-lead", "Vesper Lead", "Lead", lead },
            Preset { "vesper-clean", "Vesper Clean", "Clean", clean },
            gatedAmp("ember-crunch", "Ember Crunch", "Distortion", crunch),
            Preset { "harbor-clean", "Harbor Clean", "Vintage clean", harbor },
            Preset { "sterling-clean", "Sterling Clean", "Black panel clean", sterling },
            gatedAmp("fieldnote-breakup", "Fieldnote Breakup", "Tweed", fieldnote),
            gatedAmp("ironwake-rhythm", "Ironwake Rhythm", "High gain", ironwake),
            Preset { "crownline-chime", "Crownline Chime", "British class A", crownline },
            Preset { "rookwell-crunch", "Rookwell Crunch", "British vintage crunch", rookwell },
            Preset { "northwick-rock", "Northwick Rock", "British classic rock", northwick },
            gatedAmp("loxley-lead", "Loxley Lead", "British hot-rodded lead", loxley),
            Preset { "juniper-blues", "Juniper Blues", "Boutique blues", juniper },
            gatedAmp("orison-lead", "Orison Lead", "Boutique melodic lead", orison),
            Preset { "strata-rhythm", "Strata Rhythm", "Modern progressive metal", strata },
            Preset { "marlow-clean", "Marlow Clean", "Jazz clean", marlow },
            Preset { "alder-direct", "Alder Direct", "Acoustic preamplifier", alder },
            Preset { "trestle-direct", "Trestle Direct", "Bass amplifier", trestle },
            Preset { "trestle-8x10", "Trestle 8×10", "Bass cabinet", trestleCab, CabinetModel::bedrock },
            Preset { "fieldnote-open-back", "Fieldnote Open Back", "Open-back tweed", fieldnoteOpen, CabinetModel::bramble },
            Preset { "rookwell-closed-back", "Rookwell Closed Back", "Closed-back crunch", rookwellClosed, CabinetModel::anvil },
            Preset { "sterling-twin-ten", "Sterling Twin Ten", "Open-back clean", sterlingTwin, CabinetModel::windrow },
            Preset { "fieldnote-practice", "Fieldnote Practice", "Small-cab breakup", fieldnotePractice, CabinetModel::kindling },
            Preset { "harbor-single-ten", "Harbor Single Ten", "Compact clean", harborSingle, CabinetModel::lark },
            Preset { "juniper-four-ten", "Juniper Four Ten", "Open-back blues", juniperFourTen, CabinetModel::crossbeam },
            melodicLeadPreset(),
            melodicLeadSustainPreset(),
            surfingWithTheAlienPreset(),
            alwaysWithMePreset(),
            satchBoogiePreset(),
            forTheLoveOfGodPreset(),
            tenderSurrenderPreset(),
            theAudienceIsListeningPreset(),
            sweetChildPreset(),
            novemberRainPreset(),
            welcomeToTheJunglePreset(),
            loveThingPreset(),
            cryinPreset(),
            satchBoogieSoloPreset(),
            theAudienceIsListeningSoloPreset(),
            welcomeToTheJungleSoloPreset()
        };
        const auto noise = noiseControlPresets();
        std::vector<Preset> result;
        result.reserve(current.size() + noise.size() + 19);
        result.insert(result.end(), current.begin(), current.end());
        result.insert(result.end(), noise.begin(), noise.end());
        result.push_back(redvaleLeadPreset());
        result.push_back(redvaleNeckCrunchPreset());
        result.push_back(redvaleLowRhythmPreset());
        result.push_back(redvaleStackedDrivePreset());
        result.push_back(redvaleCleanChorusPreset());
        result.push_back(redvaleSingleCoilCleanPreset());
        result.push_back(redvaleAmbientCleanPreset());
        result.push_back(redvaleCleanDot8Preset());
        result.push_back(redvaleSoftRepeatsPreset());
        result.push_back(redvaleWarmCleanPreset());
        result.push_back(redvalePlainCleanPreset());
        result.push_back(redvalePedalCrunchPreset());
        result.push_back(redvaleCrunchPreset());
        result.push_back(redvaleDirtyArpeggiosPreset());
        result.push_back(redvaleFarFarAwayPreset());
        result.push_back(redvaleKornyShoegazePreset());
        result.push_back(redvaleAllRoundPreset());
        result.push_back(redvaleBoxyRockPreset());
        result.push_back(redvaleDefaultPreset());
        return result;
    }();
    return presets;
}

Values recommendTone(std::string_view description)
{
    std::string text(description.substr(0, 2048));
    for (auto& character : text)
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    const auto has = [&text](std::string_view phrase) { return text.find(phrase) != std::string::npos; };
    const auto presets = factoryPresets();
    auto result = presets[has("clean") ? 1u : has("blues") || has("breakup") ? 2u : has("ambient") ? 3u : 0u].values;
    if (has("warm"))
        result[index(Param::ampTreble)] -= 2;
    if (has("bright"))
        result[index(Param::ampPresence)] += 3;
    if (has("sustain"))
        result[index(Param::compMakeup)] += 2;
    if (has("spacious"))
        result[index(Param::reverbMix)] += 9;
    if (has("stereo delay"))
        result[index(Param::delayOn)] = 1;
    if (has("no delay") || has("dry"))
        result[index(Param::delayOn)] = 0;
    if (has("no reverb") || has("dry"))
        result[index(Param::reverbOn)] = 0;
    return bounded(result);
}

bool isValid(Order order) noexcept
{
    std::array<bool, effectCount> seen {};
    for (auto effect : order)
    {
        const auto position = static_cast<unsigned>(effect);
        if (position >= seen.size() || seen[position])
            return false;
        seen[position] = true;
    }
    return true;
}
} // namespace cyfrin
