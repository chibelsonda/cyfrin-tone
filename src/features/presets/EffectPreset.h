#pragma once

#include "features/amplifiers/AmpModel.h"

#include <optional>
#include <string>

namespace cyfrin
{
inline constexpr std::size_t effectPresetByteLimit = 4096;
inline constexpr std::array ampPresetExtras { Param::namInput, Param::namOutput, Param::ampModel };
inline constexpr std::size_t maxEffectSettings = []
{
    const auto range = effectControls[static_cast<std::size_t>(Effect::amp)];
    return index(range.last) - index(range.first) + 1 + ampPresetExtras.size()
        + namCalibrationParams.size() + ampModelControls.size();
}();

struct EffectPreset
{
    Effect effect = Effect::count;
    std::array<float, maxEffectSettings> settings {};
};

std::span<const Param> effectPresetParameters(Effect effect) noexcept;
std::string encodeEffectPreset(const EffectPreset& preset);
std::optional<EffectPreset> decodeEffectPreset(std::string_view text);
} // namespace cyfrin
