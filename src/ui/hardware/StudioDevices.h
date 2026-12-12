#pragma once

#include "core/graph/Rack.h"
#include "features/amplifiers/AmpModel.h"

#include <juce_core/juce_core.h>

namespace cyfrin::ui
{
enum class DeviceCategory { amps, cabinets, dynamics, distortion, eq, delay, reverb, modulation };
inline constexpr std::array deviceCategoryNames { "Amps", "Cabinets", "Dynamics", "Distortion",
                                                  "EQ", "Delay", "Reverb", "Modulation" };

constexpr auto index(DeviceCategory category) noexcept { return static_cast<std::size_t>(category); }
constexpr bool isPedalCategory(DeviceCategory category) noexcept
{
    return category != DeviceCategory::amps && category != DeviceCategory::cabinets;
}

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
    { Effect::acousticSimulator, DeviceCategory::eq, "acoustic_simulator", "Larkspur", "Acoustic simulator", "Acoustic simulator" }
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
                   "Bass amplifier with parallel overdrive", "Bass amplifier" }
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
                   "Compact open-back guitar cabinet", "Open-back guitar cabinet" }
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
