#pragma once

#include "core/graph/Rack.h"
#include "features/amplifiers/AmpModel.h"

#include <juce_core/juce_core.h>

namespace cyfrin::ui
{
/// Grouping used by the gear catalog and search filters.
enum class DeviceCategory { amps, cabinets, dynamics, distortion, eq, delay, reverb, modulation, pitch, utility };
inline constexpr std::array deviceCategoryNames { "Amps", "Cabinets", "Dynamics", "Distortion",
                                                  "EQ", "Delay", "Reverb", "Modulation", "Pitch", "Utility" };

constexpr auto index(DeviceCategory category) noexcept { return static_cast<std::size_t>(category); }
constexpr bool isPedalCategory(DeviceCategory category) noexcept
{
    return category != DeviceCategory::amps && category != DeviceCategory::cabinets;
}

/// Presentation metadata for an amp, pedal, cabinet, or another supported rack device.
struct StudioDevice
{
    Effect effect;
    DeviceCategory category;
    const char* assetId;
    const char* title;
    const char* stageDescription;
    const char* gearDescription;
};

inline constexpr std::array<StudioDevice, effectCount> studioDevices {{
    { Effect::gate, DeviceCategory::dynamics, "gate", "Hush", "Noise gate", "Noise gate" },
    { Effect::compressor, DeviceCategory::dynamics, "compressor", "Relay", "Studio compressor", "Compressor" },
    { Effect::drive, DeviceCategory::distortion, "drive", "Ember", "Tube distortion", "Distortion pedal" },
    { Effect::amp, DeviceCategory::amps, "amp", "Vesper 50", "Boutique valve amplifier", "Valve amplifier" },
    { Effect::cabinet, DeviceCategory::cabinets, "cabinet", "Cabinet", "Cabinet", "Speaker cabinet" },
    { Effect::equalizer, DeviceCategory::eq, "equalizer", "Vector", "Parametric EQ", "Parametric EQ" },
    { Effect::delay, DeviceCategory::delay, "delay", "Afterimage", "Stereo delay", "Stereo delay" },
    { Effect::reverb, DeviceCategory::reverb, "reverb", "Atrium", "Hall reverb", "Hall reverb" },
    { Effect::chorus, DeviceCategory::modulation, "chorus", "Tidelight", "Stereo chorus", "Stereo chorus" },
    { Effect::flanger, DeviceCategory::modulation, "flanger", "Slipstream", "Stereo flanger", "Stereo flanger" },
    { Effect::phaser, DeviceCategory::modulation, "phaser", "Sundrift", "Four-stage phaser", "Four-stage phaser" },
    { Effect::tremolo, DeviceCategory::modulation, "tremolo", "Lumenfall", "Stereo tremolo", "Stereo tremolo" },
    { Effect::harmonicTremolo, DeviceCategory::modulation, "harmonic_tremolo", "Splitbeam",
      "Stereo harmonic tremolo", "Harmonic tremolo" },
    { Effect::vibrato, DeviceCategory::modulation, "vibrato", "Parallax", "Stereo pitch vibrato", "Stereo vibrato" },
    { Effect::rotary, DeviceCategory::modulation, "rotary", "Turntide", "Rotary speaker", "Rotary speaker" },
    { Effect::vibe, DeviceCategory::modulation, "vibe", "Aureole", "Optical phase modulation", "Optical vibe" },
    { Effect::autoPan, DeviceCategory::modulation, "auto_pan", "Meridian", "Stereo auto-pan", "Stereo auto-pan" },
    { Effect::bucketBrigade, DeviceCategory::delay, "bucket_brigade", "Driftwood", "Bucket-brigade delay", "Analog-style delay" },
    { Effect::tapeEcho, DeviceCategory::delay, "tape_echo", "Windlass", "Stereo tape echo", "Tape echo" },
    { Effect::pingPong, DeviceCategory::delay, "ping_pong", "Crosswind", "Ping-pong delay", "Ping-pong delay" },
    { Effect::reverseDelay, DeviceCategory::delay, "reverse_delay", "Undertow", "Reverse delay", "Reverse delay" },
    { Effect::multiTap, DeviceCategory::delay, "multi_tap", "Waypoint", "Multi-tap delay", "Multi-tap delay" },
    { Effect::duckingDelay, DeviceCategory::delay, "ducking_delay", "Breakwater", "Ducking delay", "Ducking delay" },
    { Effect::modulatedDelay, DeviceCategory::delay, "modulated_delay", "Moonwake", "Modulated delay", "Modulated delay" },
    { Effect::shimmerDelay, DeviceCategory::delay, "shimmer_delay", "Starfall", "Shimmer delay", "Shimmer delay" },
    { Effect::roomReverb, DeviceCategory::reverb, "room_reverb", "Stillroom", "Room reverb", "Room reverb" },
    { Effect::plateReverb, DeviceCategory::reverb, "plate_reverb", "Silverline", "Plate reverb", "Plate reverb" },
    { Effect::springReverb, DeviceCategory::reverb, "spring_reverb", "Twangline", "Spring reverb", "Spring reverb" },
    { Effect::chamberReverb, DeviceCategory::reverb, "chamber_reverb", "Glasshouse", "Chamber reverb", "Chamber reverb" },
    { Effect::cathedralReverb, DeviceCategory::reverb, "cathedral_reverb", "Highvault", "Cathedral reverb", "Cathedral reverb" },
    { Effect::ambientReverb, DeviceCategory::reverb, "ambient_reverb", "Nightbloom", "Ambient reverb", "Ambient reverb" },
    { Effect::shimmerReverb, DeviceCategory::reverb, "shimmer_reverb", "Prismveil", "Shimmer reverb", "Shimmer reverb" },
    { Effect::reverseReverb, DeviceCategory::reverb, "reverse_reverb", "Backwash", "Reverse reverb", "Reverse reverb" },
    { Effect::convolutionReverb, DeviceCategory::reverb, "convolution_reverb", "Stonefield", "Convolution reverb", "Convolution reverb" },
    { Effect::graphicEq, DeviceCategory::eq, "graphic_eq", "Terrace", "Five-band graphic EQ", "Five-band graphic EQ" },
    { Effect::tenBandEq, DeviceCategory::eq, "ten_band_eq", "Ridgeline", "Ten-band graphic EQ", "Ten-band graphic EQ" },
    { Effect::highPass, DeviceCategory::eq, "high_pass", "Airlock", "High-pass filter", "High-pass filter" },
    { Effect::lowPass, DeviceCategory::eq, "low_pass", "Dusk", "Low-pass filter", "Low-pass filter" },
    { Effect::wah, DeviceCategory::eq, "wah", "Cinder", "Wah pedal", "Wah pedal" },
    { Effect::autoWah, DeviceCategory::eq, "auto_wah", "Glint", "Touch-sensitive auto-wah", "Auto-wah" },
    { Effect::envelopeFilter, DeviceCategory::eq, "envelope_filter", "Kestrel", "Envelope filter", "Envelope filter" },
    { Effect::resonantFilter, DeviceCategory::eq, "resonant_filter", "Aperture", "Resonant filter", "Resonant filter" },
    { Effect::acousticSimulator, DeviceCategory::eq, "acoustic_simulator", "Larkspur", "Acoustic simulator", "Acoustic simulator" },
    { Effect::transparentOverdrive, DeviceCategory::distortion, "transparent_overdrive", "Lucent",
      "Transparent overdrive", "Transparent overdrive" },
    { Effect::bluesOverdrive, DeviceCategory::distortion, "blues_overdrive", "Briar",
      "Touch-sensitive blues overdrive", "Blues overdrive" },
    { Effect::midBoostOverdrive, DeviceCategory::distortion, "mid_boost_overdrive", "Keystone",
      "Mid-boost overdrive with sweepable focus", "Mid-boost overdrive" },
    { Effect::britishDistortion, DeviceCategory::distortion, "british_distortion", "Redcrest",
      "Cascaded British distortion with adjustable low-end input cut", "British distortion" },
    { Effect::hardClipDistortion, DeviceCategory::distortion, "hard_clip_distortion", "Rivet",
      "Classic hard clipping with adjustable asymmetry", "Hard-clipping distortion" },
    { Effect::modernDistortion, DeviceCategory::distortion, "modern_distortion", "Gravemark",
      "Modern high-gain distortion with split-band voicing", "Modern high-gain distortion" },
    { Effect::metalDistortion, DeviceCategory::distortion, "metal_distortion", "Slagline",
      "Metal distortion with sweepable mid scoop", "Metal distortion" },
    { Effect::siliconFuzz, DeviceCategory::distortion, "silicon_fuzz", "Quill",
      "Silicon fuzz with adjustable bias and gated breakup", "Silicon fuzz" },
    { Effect::germaniumFuzz, DeviceCategory::distortion, "germanium_fuzz", "Patina",
      "Germanium-style fuzz with temperature-dependent bias", "Germanium-style fuzz" },
    { Effect::octaveFuzz, DeviceCategory::distortion, "octave_fuzz", "Halation",
      "Analog-style octave fuzz with adjustable octave blend", "Octave fuzz" },
    { Effect::tubeSaturation, DeviceCategory::distortion, "tube_saturation", "Filament",
      "Triode-inspired saturation with adjustable bias and supply sag", "Tube saturation" },
    { Effect::tapeSaturation, DeviceCategory::distortion, "tape_saturation", "Oxide",
      "Magnetic tape saturation with playback head bump and high-frequency loss", "Tape saturation" },
    { Effect::cleanCrunch, DeviceCategory::distortion, "clean_crunch", "Daybreak",
      "Touch-sensitive drive with adjustable clipping headroom", "Clean-to-crunch drive" },
    { Effect::opticalCompressor, DeviceCategory::dynamics, "optical_compressor", "Phosphor",
      "Optical leveling with program-dependent recovery", "Optical compressor" },
    { Effect::fetCompressor, DeviceCategory::dynamics, "fet_compressor", "Latch",
      "Fast feedback compression with a FET-style gain stage", "FET compressor" },
    { Effect::guitarSustainer, DeviceCategory::dynamics, "guitar_sustainer", "Longleaf",
      "Note sustain with adjustable bloom and noise floor", "Guitar sustainer" },
    { Effect::noiseSuppressor, DeviceCategory::dynamics, "noise_suppressor", "Stillwire",
      "Hum notches and dynamic high-frequency noise reduction", "Noise suppressor" },
    { Effect::volumePedal, DeviceCategory::dynamics, "volume_pedal", "Headland",
      "Stereo volume pedal", "Volume pedal" },
    { Effect::expander, DeviceCategory::dynamics, "expander", "Breakline",
      "Stereo downward expander", "Expander" },
    { Effect::limiter, DeviceCategory::dynamics, "limiter", "Stonewall",
      "Stereo sample-peak limiter", "Limiter" },
    { Effect::cleanBoost, DeviceCategory::dynamics, "clean_boost", "Liftline",
      "Stereo clean boost", "Clean boost" },
    { Effect::analogChorus, DeviceCategory::modulation, "analog_chorus", "Seaglass",
      "Bucket-brigade-inspired chorus", "Analog-style chorus" },
    { Effect::dimensionChorus, DeviceCategory::modulation, "dimension_chorus", "Halocline",
      "Dual-delay chorus with opposed modulation", "Dimension chorus" },
    { Effect::throughZeroFlanger, DeviceCategory::modulation, "through_zero_flanger", "Nullwake",
      "Inverted delay sweep crosses the dry reference", "Through-zero flanger" },
    { Effect::multiStagePhaser, DeviceCategory::modulation, "multi_stage_phaser", "Facet",
      "Stereo phaser with 6, 8, and 12 stages", "Multi-stage phaser" },
    { Effect::digitalDelay, DeviceCategory::delay, "digital_delay", "Daymark",
      "Clean, same-time stereo repeats with adjustable high cut", "Digital delay" },
    { Effect::toneStackEq, DeviceCategory::eq, "tone_stack_eq", "Crestline",
      "Bass and treble shelves with a broad mid band", "Three-band amp-style EQ" },
    { Effect::octaver, DeviceCategory::pitch, "octaver", "Rootline",
      "One- and two-octave-down voices for single notes", "Monophonic octaver" },
    { Effect::pitchShifter, DeviceCategory::pitch, "pitch_shifter", "Switchback",
      "Stereo pitch shift with semitone and fine tuning", "Pitch shifter" },
    { Effect::detune, DeviceCategory::pitch, "detune", "Twinrail",
      "Opposing fine pitch shifts with adjustable spread", "Stereo detune" },
    { Effect::harmonizer, DeviceCategory::pitch, "harmonizer", "Keyline",
      "Scale-aware thirds and fifths for single notes", "Intelligent harmonizer" },
    { Effect::expressionPitch, DeviceCategory::pitch, "expression_pitch", "Switchyard",
      "Sweep between two pitches with a treadle or MIDI expression", "Expression pitch" },
    { Effect::polyphonicPitch, DeviceCategory::pitch, "polyphonic_pitch", "Chordline",
      "Transpose chords by up to an octave", "Polyphonic pitch" },
    { Effect::freeze, DeviceCategory::pitch, "freeze", "Frostline",
      "Hold a note or chord under the live guitar signal", "Spectral freeze" },
    { Effect::swell, DeviceCategory::pitch, "swell", "Dawnrise",
      "Automatically fade in picked notes and chords", "Automatic swell" },
    { Effect::feedbackSimulator, DeviceCategory::pitch, "feedback_simulator", "Howlback",
      "Build controlled feedback from held single notes", "Feedback simulator" },
    { Effect::guitarSynth, DeviceCategory::pitch, "guitar_synth", "Wireform",
      "Turn single guitar notes into a sine, saw, or pulse voice", "Monophonic guitar synth" },
    { Effect::stereoWidth, DeviceCategory::utility, "stereo_width", "Spanline",
      "Narrow or widen the stereo image while preserving its mono sum", "Stereo width processor" },
    { Effect::phaseInverter, DeviceCategory::utility, "phase_inverter", "Counterphase",
      "Reverse the polarity of the left or right channel", "Phase inverter" },
    { Effect::stereoBalance, DeviceCategory::utility, "stereo_balance", "Centerline",
      "Trim either stereo channel without crossfeed", "Stereo balance" },
    { Effect::standardGate, DeviceCategory::dynamics, "standard_gate", "Silent Core",
      "General cleanup with a separate closing threshold", "Standard Noise Gate" },
    { Effect::hardGate, DeviceCategory::dynamics, "hard_gate", "Iron Gate",
      "Fast palm-muted rhythm and high-gain stops", "Hard Noise Gate" },
    { Effect::softGate, DeviceCategory::dynamics, "soft_gate", "Velvet Gate",
      "Gradual downward dynamics for quiet guitar decays", "Soft Noise Gate" },
    { Effect::adaptiveGate, DeviceCategory::dynamics, "adaptive_gate", "Adaptive Silence",
      "Follows a bounded estimate of room or rig noise", "Adaptive Noise Gate" },
    { Effect::studioGate, DeviceCategory::dynamics, "studio_gate", "Precision Gate",
      "Peak or RMS detection with stereo linking and an independent key", "Studio Noise Gate" },
    { Effect::keyedGate, DeviceCategory::dynamics, "keyed_gate", "Signal Guardian",
      "Use a clean guitar key to gate the rig after a noisy amp", "Keyed Noise Gate" },
    { Effect::spectralSuppressor, DeviceCategory::dynamics, "spectral_suppressor", "Quiet Spectrum",
      "Continuous four-band noise reduction with learned noise floors", "Continuous Noise Suppressor" },
    { Effect::redvaleDriveOne, DeviceCategory::distortion, "redvale_drive_one", "Redvale Drive I",
      "Mid-focused overdrive", "Mid-focused overdrive" },
    { Effect::redvaleDriveTwo, DeviceCategory::distortion, "redvale_drive_two", "Redvale Drive II",
      "Tight overdrive with Hi Peak", "Tight overdrive with Hi Peak" },
    { Effect::redvaleChorus, DeviceCategory::modulation, "redvale_chorus", "Redvale Chorus",
      "Two moving delay taps per channel", "Two-voice chorus" }
}};

inline constexpr std::array ampDevices {
    studioDevices[static_cast<std::size_t>(Effect::amp)],
    StudioDevice { Effect::amp, DeviceCategory::amps, "harbor_amp", ampModelNames[index(AmpModel::harbor)],
                   "American vintage clean amplifier", "American vintage clean" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "sterling_amp", ampModelNames[index(AmpModel::sterling)],
                   "American black-panel clean amplifier", "American black-panel clean" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "fieldnote_amp", ampModelNames[index(AmpModel::fieldnote)],
                   "American tweed amplifier", "American tweed" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "ironwake_amp", ampModelNames[index(AmpModel::ironwake)],
                   "American modern high-gain amplifier", "American modern high gain" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "crownline_amp", ampModelNames[index(AmpModel::crownline)],
                   "British Class A amplifier", "British Class A" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "rookwell_amp", ampModelNames[index(AmpModel::rookwell)],
                   "British vintage crunch amplifier", "British vintage crunch" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "northwick_amp", ampModelNames[index(AmpModel::northwick)],
                   "British classic rock amplifier", "British classic rock" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "loxley_amp", ampModelNames[index(AmpModel::loxley)],
                   "British hot-rodded lead amplifier", "British hot-rodded lead" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "juniper_amp", ampModelNames[index(AmpModel::juniper)],
                   "Boutique blues amplifier", "Boutique blues" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "orison_amp", ampModelNames[index(AmpModel::orison)],
                   "Boutique melodic lead amplifier", "Boutique melodic lead" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "strata_amp", ampModelNames[index(AmpModel::strata)],
                   "Modern progressive metal amplifier", "Modern progressive metal" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "marlow_amp", ampModelNames[index(AmpModel::marlow)],
                   "Solid-state jazz clean amplifier", "Jazz clean" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "alder_preamp", ampModelNames[index(AmpModel::alder)],
                   "Acoustic pickup preamplifier", "Acoustic preamplifier" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "trestle_amp", ampModelNames[index(AmpModel::trestle)],
                   "Bass amplifier with parallel overdrive", "Bass amplifier" },
    StudioDevice { Effect::amp, DeviceCategory::amps, "redvale_amp", ampModelNames[index(AmpModel::redvale)],
                   "American high-gain lead amplifier with Depth and Presence", "American high-gain lead" }
};
static_assert(ampDevices.size() == ampModelNames.size());

inline constexpr std::array cabinetDevices {
    StudioDevice { Effect::cabinet, DeviceCategory::cabinets, "cabinet", cabinetModels[index(CabinetModel::foundry)].name,
                   "Closed-back guitar cabinet", "Closed-back guitar cabinet" },
    StudioDevice { Effect::cabinet, DeviceCategory::cabinets, "bedrock_cabinet", cabinetModels[index(CabinetModel::bedrock)].name,
                   "Sealed bass cabinet", "Sealed bass cabinet" },
    StudioDevice { Effect::cabinet, DeviceCategory::cabinets, "bramble_cabinet", cabinetModels[index(CabinetModel::bramble)].name,
                   "Open-back guitar cabinet", "Open-back guitar cabinet" },
    StudioDevice { Effect::cabinet, DeviceCategory::cabinets, "anvil_cabinet", cabinetModels[index(CabinetModel::anvil)].name,
                   "Twin-speaker closed-back guitar cabinet", "Closed-back guitar cabinet" },
    StudioDevice { Effect::cabinet, DeviceCategory::cabinets, "windrow_cabinet", cabinetModels[index(CabinetModel::windrow)].name,
                   "Twin-speaker open-back guitar cabinet", "Open-back guitar cabinet" },
    StudioDevice { Effect::cabinet, DeviceCategory::cabinets, "kindling_cabinet", cabinetModels[index(CabinetModel::kindling)].name,
                   "Compact closed-back practice cabinet", "Closed-back practice cabinet" },
    StudioDevice { Effect::cabinet, DeviceCategory::cabinets, "lark_cabinet", cabinetModels[index(CabinetModel::lark)].name,
                   "Compact open-back guitar cabinet", "Open-back guitar cabinet" },
    StudioDevice { Effect::cabinet, DeviceCategory::cabinets, "crossbeam_cabinet", cabinetModels[index(CabinetModel::crossbeam)].name,
                   "Four-speaker open-back guitar cabinet", "Open-back guitar cabinet" },
    StudioDevice { Effect::cabinet, DeviceCategory::cabinets, "redvale_cabinet", cabinetModels[index(CabinetModel::redvale)].name,
                   "Closed-back 4×12 with a voiced factory mic blend", "Closed-back guitar cabinet" }
};
static_assert(cabinetDevices.size() == cabinetModels.size());

inline const StudioDevice& studioDevice(Slot slot, AmpModel model = AmpModel::vesper)
{
    const auto effect = effectOf(slot);
    return effect == Effect::amp ? ampDevices[index(model)] : studioDevices[static_cast<std::size_t>(effect)];
}

inline juce::String slotTitle(Slot slot, AmpModel model = AmpModel::vesper)
{
    return juce::String(studioDevice(slot, model).title) + (isDuplicate(slot) ? " 2" : "");
}
} // namespace cyfrin::ui
