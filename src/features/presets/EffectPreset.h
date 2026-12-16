#pragma once

#include "features/amplifiers/AmpModel.h"

#include <optional>
#include <string>

namespace cyfrin
{
inline constexpr std::size_t effectPresetByteLimit = 4096;
inline constexpr std::array ampPresetExtras { Param::namInput, Param::namOutput, Param::ampModel, Param::ampOversampling };
inline constexpr std::size_t maxEffectSettings = []
{
    const auto range = effectControls[static_cast<std::size_t>(Effect::amp)];
    return index(range.last) - index(range.first) + 1 + ampPresetExtras.size()
        + namCalibrationParams.size() + ampModelControls.size();
}();

/// Portable settings for one effect. Array positions follow effectPresetParameters().
struct EffectPreset
{
    Effect effect = Effect::count;
    std::array<float, maxEffectSettings> settings {};
};

/// Return the allowed parameter IDs for the effect's portable preset.
std::span<const Param> effectPresetParameters(Effect effect) noexcept;
/// Serialize the supported control values into the versioned effect-preset format.
std::string encodeEffectPreset(const EffectPreset& preset);
/// Parse and validate a complete effect preset before applying any automation changes.
std::optional<EffectPreset> decodeEffectPreset(std::string_view text);
} // namespace cyfrin
