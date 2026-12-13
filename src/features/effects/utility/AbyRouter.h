#pragma once

#include <array>

namespace cyfrin
{
enum class AbyMode { a, b, both };
inline constexpr std::array abyModes { AbyMode::a, AbyMode::b, AbyMode::both };
inline constexpr std::array abyModeNames { "A", "B", "Y" };

constexpr AbyMode abyModeFor(float value) noexcept
{
    return value < 0.5f ? AbyMode::a : value < 1.5f ? AbyMode::b : AbyMode::both;
}

class AbyRouter
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(AbyMode mode, bool immediate) noexcept;
    float position(float blend) noexcept;

private:
    AbyMode selected = AbyMode::both;
    float bWeight = 0.0f, blendWeight = 1.0f;
    unsigned fadeSamples = 1, remaining = 0;
};
} // namespace cyfrin
