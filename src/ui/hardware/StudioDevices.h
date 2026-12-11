#pragma once

#include "core/graph/Rack.h"

#include <juce_core/juce_core.h>

namespace cyfrin::ui
{
struct StudioDevice
{
    Effect effect;
    const char* assetId;
    const char* title;
    const char* stageDescription;
    const char* gearDescription;
};

inline constexpr std::array<StudioDevice, effectCount> studioDevices {{
    { Effect::gate, "gate", "Hush", "Noise gate", "Noise gate" },
    { Effect::compressor, "compressor", "Relay", "Studio compressor", "Compressor" },
    { Effect::drive, "drive", "Ember", "Tube distortion", "Distortion pedal" },
    { Effect::amp, "amp", "Vesper 50", "Boutique valve amplifier", "Valve amplifier" },
    { Effect::cabinet, "cabinet", "Cabinet", "Cabinet", "Speaker cabinet" },
    { Effect::equalizer, "equalizer", "Vector", "Parametric EQ", "Parametric EQ" },
    { Effect::delay, "delay", "Afterimage", "Stereo delay", "Stereo delay" },
    { Effect::reverb, "reverb", "Atrium", "Hall reverb", "Hall reverb" }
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
