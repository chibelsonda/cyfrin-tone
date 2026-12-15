#pragma once

#include <array>
#include <cstdint>

namespace cyfrin
{
/// Identifies the available audio stems and their independent gain controls in a saved take.
enum class TakeTrack { dry, processed, backing, microphone, practiceMix, cameraMicrophone, inputGainDI };

/// Non-destructive edit stored beside a take. Preview and export read the original media.
struct TakeEdit
{
    std::int64_t start = 0, end = 0; // Source sample frames. Zero end means the original end.
    std::int64_t fadeIn = 0, fadeOut = 0;
    float gainDb = 0.0f;
    int videoOffsetMs = 0;
    std::array<float, 7> trackGains {};

    std::int64_t endFrame(std::int64_t original) const noexcept { return end == 0 ? original : end; }
    /// Check whether trim and fade lengths fit the original sample-frame count.
    bool valid(std::int64_t original) const noexcept;
    /// Return the non-destructive fade envelope at the requested sample frame.
    float fadeGain(std::int64_t relativeFrame, std::int64_t length) const noexcept;
    TakeEdit forTrack(TakeTrack track) const noexcept;
    bool operator==(const TakeEdit&) const = default;
};
} // namespace cyfrin
