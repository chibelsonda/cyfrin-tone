#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/// Stereo peaking biquad that smooths coefficient changes while maintaining channel history.
class PeakingFilter
{
public:
    /// Normalized biquad feed-forward and feedback terms used by both channels.
    struct Coefficients
    {
        float b0, b1, b2, a1, a2;
        double magnitudeDb(double rate, double frequency) const noexcept;
    };

    /// Design the peaking biquad from rate and center frequency in Hz, dimensionless Q, and gain in dB.
    static Coefficients design(double rate, float frequency, float q, float gainDb) noexcept;
    /// Reset both filter histories and initialize coefficient smoothing at the sample rate in Hz.
    void prepare(double rate) noexcept;
    /// Set target filter coefficients, optionally applying them immediately.
    void configure(Coefficients target, bool immediate) noexcept;
    /// Advance the coefficient ramps and filter one stereo frame.
    Stereo process(Stereo samples) noexcept;

private:
    std::array<Smoother, 5> coefficients;
    Stereo first {}, second {};
};
} // namespace cyfrin
