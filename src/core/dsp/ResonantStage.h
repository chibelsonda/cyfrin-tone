#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

#include <complex>

namespace cyfrin
{
/// Selectable low-pass, band-pass, high-pass, and notch output taps.
enum class ResonantMode { lowPass, bandPass, highPass, notch };
inline constexpr std::array resonantModeNames { "Low-pass", "Band-pass", "High-pass", "Notch" };
constexpr auto index(ResonantMode mode) noexcept { return static_cast<std::size_t>(mode); }

inline ResonantMode resonantMode(float choice) noexcept
{
    return static_cast<ResonantMode>(static_cast<int>(std::round(choice)));
}

/// Weights for combining the filter's simultaneous response taps.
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

/// Filter design shared by the processor and response display.
struct ResonantResponse
{
    /// Prepare a response model from the rate and cutoff in Hz, resonance setting, and selected filter output.
    static ResonantResponse design(double rate, float frequency, float resonance, ResonantMode mode,
                                   float mixPercent = 100.0f) noexcept;
    /// Evaluate the complex response used by the graph.
    std::complex<double> transfer(double warpedInput) const noexcept;
    /// Return the response magnitude in dB at a frequency in Hz for the supplied sample rate.
    double magnitudeDb(double rate, double frequency) const noexcept;

    double warpedFrequency, damping;
    ResonantTaps taps;
};

/// Stereo state-variable processing stage whose response is selected by a weighted combination of taps.
class ResonantStage
{
public:
    void reset() noexcept { cells = {}; }
    /// Apply the supplied prewarped cutoff, damping, and tap mix to one stereo input frame.
    Stereo process(Stereo input, double warpedFrequency, double damping, ResonantTaps taps) noexcept;

private:
    std::array<StateVariableFilter<double>, 2> cells {};
};
} // namespace cyfrin
