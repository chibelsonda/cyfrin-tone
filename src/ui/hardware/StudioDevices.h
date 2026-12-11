#pragma once

#include "core/graph/Rack.h"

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
    { Effect::pingPong, DeviceCategory::delay, "ping_pong", "Crosswind", "Ping-pong delay", "Ping-pong delay" }
}};

inline const StudioDevice& studioDevice(Slot slot)
{
    return studioDevices[static_cast<std::size_t>(effectOf(slot))];
}

inline juce::String slotTitle(Slot slot)
{
    return juce::String(studioDevice(slot).title) + (isDuplicate(slot) ? " 2" : "");
}
} // namespace cyfrin::ui
