#pragma once

#include <array>
#include <cstdint>

namespace cyfrin
{
enum class TakeTrack { dry, processed, backing, microphone, practiceMix, cameraMicrophone, inputGainDI };

struct TakeEdit
{
    std::int64_t start = 0, end = 0; // Source sample frames. Zero end means the original end.
    std::int64_t fadeIn = 0, fadeOut = 0;
    float gainDb = 0.0f;
    int videoOffsetMs = 0;
    std::array<float, 7> trackGains {};

    std::int64_t endFrame(std::int64_t original) const noexcept { return end == 0 ? original : end; }
    bool valid(std::int64_t original) const noexcept;
    float fadeGain(std::int64_t relativeFrame, std::int64_t length) const noexcept;
    TakeEdit forTrack(TakeTrack track) const noexcept;
    bool operator==(const TakeEdit&) const = default;
};
} // namespace cyfrin
