#pragma once

#include "core/dsp/ButterworthFilter.h"

#include <cmath>

namespace cyfrin
{
/// Stereo oversampler with linear interpolation and a four-pole causal decimator.
class CausalOversampler
{
public:
    /// Set the ratio and reset filter histories outside playback. The cutoff tracks the base rate in Hz.
    void prepare(double rate, OversamplingMode mode = OversamplingMode::standard) noexcept
    {
        ratio = oversamplingFactor(mode);
        step = 1.0f / static_cast<float>(ratio);
        previous = {};
        decimation.prepare(rate * ratio, static_cast<float>(0.37 * rate), true);
    }

    /// Number of shaping samples generated for each input frame.
    unsigned factor() const noexcept { return ratio; }

    template<class Shape>
    /// Interpolate a frame, apply the shaping callback at the oversampled rate for each channel, then decimate to one stereo frame.
    Stereo process(Stereo input, Shape shape) noexcept
    {
        Stereo result {};
        for (unsigned phase = 1; phase <= ratio; ++phase)
        {
            const auto amount = static_cast<float>(phase) * step;
            const Stereo interpolated { std::lerp(previous[0], input[0], amount),
                                        std::lerp(previous[1], input[1], amount) };
            result = decimation.process(shape(interpolated));
        }
        previous = input;
        return result;
    }

private:
    Stereo previous {};
    ButterworthFilter<PassBand::low> decimation;
    unsigned ratio = 4;
    float step = 0.25f;
};
} // namespace cyfrin
