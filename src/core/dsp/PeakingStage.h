#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

#include <complex>

namespace cyfrin
{
/// A single fixed-center EQ band with smoothed gain and a sample-rate-aware response model.
class PeakingStage
{
public:
    /// Parameters for constructing the same filter response used in the graph and callback.
    struct Response
    {
        double warpedCentre;
        double numeratorDamping;
        double denominatorDamping;

        /// Evaluate the complex filter response at a prewarped frequency.
        std::complex<double> transfer(double warpedFrequency) const noexcept;
        /// Return the filter response magnitude in dB at a prewarped frequency.
        double magnitudeDb(double warpedFrequency) const noexcept;
    };

    static constexpr double upperFrequencyLimit(double rate) noexcept { return rate * 0.49; }
    static constexpr bool supports(double rate, float frequency) noexcept { return frequency < upperFrequencyLimit(rate); }
    /// Design the response at the rate and center frequency in Hz, with dimensionless Q and gain in dB.
    static Response response(double rate, float frequency, float q, float gain) noexcept;

    /// Set sample rate and center frequency in Hz and the dimensionless quality factor.
    void prepare(double rate, float frequency, float quality) noexcept;
    /// Set the band gain in dB, with the option to snap rather than ramp.
    void configure(float gain, bool immediate) noexcept;
    /// Apply the band to a stereo frame using the current gain.
    Stereo process(Stereo input) noexcept;

private:
    Smoother amplitude;
    std::array<StateVariableFilter<float>, 2> cells;
    float frequencyFactor = 0.0f, q = 1.0f, targetGain = 0.0f;
};
} // namespace cyfrin
