#pragma once

#include "core/Preset.h"

namespace cyfrin::ui
{
struct StudioDevice
{
    Effect effect;
    const char* assetId;
    const char* title;
    const char* stageDescription;
    const char* gearDescription;
    Param firstControl;
    Param lastControl;
};

inline constexpr StudioDevice ember {
    Effect::drive, "drive", "Ember", "Tube distortion", "Distortion pedal",
    Param::driveGain, Param::driveLevel
};

inline constexpr StudioDevice vesper {
    Effect::amp, "amp", "Vesper 50", "Boutique valve amplifier", "Valve amplifier",
    Param::ampGain, Param::ampMaster
};

inline constexpr StudioDevice foundry {
    Effect::cabinet, "cabinet", "Cabinet", "Cabinet", "Speaker cabinet",
    Param::cabLowCut, Param::cabHighCut
};
} // namespace cyfrin::ui
