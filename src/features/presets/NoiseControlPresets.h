#pragma once

#include "core/parameters/Preset.h"

namespace cyfrin
{
/// Return the shared factory presets demonstrating the noise control family.
std::span<const Preset> noiseControlPresets();
}
