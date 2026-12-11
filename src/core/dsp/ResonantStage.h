#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

#include <complex>

namespace cyfrin
{
enum class ResonantMode { lowPass, bandPass, highPass, notch };
inline constexpr std::array resonantModeNames { "Low-pass", "Band-pass", "High-pass", "Notch" };
constexpr auto index(ResonantMode mode) noexcept { return static_cast<std::size_t>(mode); }

inline ResonantMode resonantMode(float choice) noexcept
{
    return static_cast<ResonantMode>(static_cast<int>(std::round(choice)));
}

struct ResonantTaps
{
    double low, band, high;
};

constexpr ResonantTaps tapsFor(ResonantMode mode) noexcept
{
    constexpr std::array taps { ResonantTaps { 1, 0, 0 }, ResonantTaps { 0, 1, 0 },
                                ResonantTaps { 0, 0, 1 }, ResonantTaps { 1, 0, 1 } };
    return taps[index(mode)];
}

struct ResonantResponse
{
    static ResonantResponse design(double rate, float frequency, float resonance, ResonantMode mode,
                                   float mixPercent = 100.0f) noexcept;
    std::complex<double> transfer(double warpedInput) const noexcept;
    double magnitudeDb(double rate, double frequency) const noexcept;

    double warpedFrequency, damping;
    ResonantTaps taps;
};

class ResonantStage
{
public:
    void reset() noexcept { cells = {}; }
    Stereo process(Stereo input, double warpedFrequency, double damping, ResonantTaps taps) noexcept;

private:
    std::array<StateVariableFilter<double>, 2> cells {};
};
} // namespace cyfrin
