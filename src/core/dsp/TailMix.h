#pragma once

#include "core/dsp/DspPrimitives.h"

#include <cmath>

namespace cyfrin
{
inline Stereo mixWithTail(Stereo input, Stereo tail, float mix, float sendGain) noexcept
{
    if (sendGain == 1.0f)
        return { std::lerp(input[0], tail[0], mix), std::lerp(input[1], tail[1], mix) };

    // The send fades out while the wet return keeps its Mix level and the dry path returns to unity.
    const auto dryGain = 1.0f - mix * sendGain;
    return { input[0] * dryGain + tail[0] * mix, input[1] * dryGain + tail[1] * mix };
}
} // namespace cyfrin
