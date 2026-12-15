#pragma once

#include "core/parameters/Preset.h"

namespace cyfrin
{
/// Enable Velvet Gate with bounded attenuation for Factory rigs that need input cleanup.
void enablePresetInputGate(Values& settings) noexcept;

/// Return the shared factory presets demonstrating the noise control family.
std::span<const Preset> noiseControlPresets();
}
