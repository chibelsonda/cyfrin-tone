#pragma once

#include "core/parameters/Preset.h"

namespace cyfrin
{
/// Build the factory melodic lead rig from its portable control values.
Preset melodicLeadPreset() noexcept;
/// Build the sustain-focused variation of the factory melodic lead rig.
Preset melodicLeadSustainPreset() noexcept;
} // namespace cyfrin
