#pragma once

#include "core/dsp/ButterworthFilter.h"

#include <cmath>

namespace cyfrin
{
template<unsigned Factor>
/// Fixed-ratio stereo oversampler for nonlinear functions, with separate interpolation and decimation state.
class CausalOversamplerAt
{
public:
    static constexpr unsigned factor = Factor;

    /// Reset filter histories for the base processing rate in Hz.
    void prepare(double rate) noexcept
    {
        previous = {};
        decimation.prepare(rate * factor, static_cast<float>(0.37 * rate), true);
    }

    template<class Shape>
    /// Interpolate a frame, apply the shaping callback at the oversampled rate for each channel, then decimate to one stereo frame.
    Stereo process(Stereo input, Shape shape) noexcept
    {
        Stereo result {};
        for (unsigned phase = 1; phase <= factor; ++phase)
        {
            const auto amount = static_cast<float>(phase) / factor;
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
};
using CausalOversampler = CausalOversamplerAt<4>;
} // namespace cyfrin
