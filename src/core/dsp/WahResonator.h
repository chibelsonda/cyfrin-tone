#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
/// Response coefficients for the pedal-controlled wah resonance.
struct WahResponse
{
    double centreHz, warpedCentre;
    /// Map a pedal position to the response at the given sample rate in Hz.
    static WahResponse design(double rate, float position) noexcept;
    /// Evaluate the modeled amplitude in dB at the requested frequency in Hz.
    double magnitudeDb(double rate, double frequency) const noexcept;
};

/// Stereo wah filter that consumes a prewarped center frequency.
class WahResonator
{
public:
    void reset() noexcept { cells = {}; }
    /// Process a frame at the given prewarped center using independent channel state.
    Stereo process(Stereo input, double warpedCentre) noexcept;

private:
    std::array<StateVariableFilter<double>, 2> cells {};
};
} // namespace cyfrin
