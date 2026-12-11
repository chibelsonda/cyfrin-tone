#pragma once

#include "core/parameters/Preset.h"

#include <optional>
#include <string>

namespace cyfrin
{
inline constexpr std::size_t effectPresetByteLimit = 4096;
inline constexpr std::size_t maxEffectSettings = 11;

struct EffectPreset
{
    Effect effect = Effect::count;
    std::array<float, maxEffectSettings> settings {};
};

std::span<const Param> effectPresetParameters(Effect effect) noexcept;
std::string encodeEffectPreset(const EffectPreset& preset);
std::optional<EffectPreset> decodeEffectPreset(std::string_view text);
} // namespace cyfrin
