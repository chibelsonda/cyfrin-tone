#pragma once

#include <cstddef>
#include <nlohmann/json_fwd.hpp>

namespace cyfrin
{
/// Validate the bounded mono WaveNet topology and return the exact weight count required by NAM Core.
std::size_t waveNetWeightCount(const nlohmann::json& config);
} // namespace cyfrin
