#pragma once

#include <algorithm>
#include <array>
#include <optional>

namespace cyfrin
{
inline constexpr std::array harmonyKeys { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
inline constexpr std::array harmonyScales { "Major", "Natural minor" };

struct HarmonyInterval
{
    const char* name;
    int degrees;
};

inline constexpr std::array harmonyIntervals {
    HarmonyInterval { "Third up", 2 }, HarmonyInterval { "Fifth up", 4 },
    HarmonyInterval { "Third down", -2 }, HarmonyInterval { "Fifth down", -4 }
};

inline std::optional<int> harmonySemitones(int note, int key, std::size_t scale, std::size_t interval) noexcept
{
    constexpr std::array scales { std::array { 0, 2, 4, 5, 7, 9, 11 },
                                  std::array { 0, 2, 3, 5, 7, 8, 10 } };
    const auto relative = (note - key) % 12;
    const auto pitchClass = relative < 0 ? relative + 12 : relative;
    const auto& degrees = scales[scale];
    const auto degree = std::ranges::find(degrees, pitchClass);
    if (degree == degrees.end())
        return std::nullopt;
    constexpr auto length = static_cast<int>(scales[0].size());
    const auto target = static_cast<int>(degree - degrees.begin()) + harmonyIntervals[interval].degrees;
    const auto octave = (target < 0 ? -12 : target >= length ? 12 : 0);
    return degrees[static_cast<std::size_t>((target + length) % length)] + octave - pitchClass;
}
} // namespace cyfrin
