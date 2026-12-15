#pragma once

#include "core/dsp/DspPrimitives.h"

#include <cmath>

namespace cyfrin
{
/**
 * @brief Mix an effect return while allowing a fading send to leave existing repeats audible.
 * @param input Dry frame.
 * @param tail Effect return for this frame.
 * @param mix Normalized wet mix in [0, 1].
 * @param sendGain Normalized send in [0, 1]. As it falls, dry gain returns to unity.
 */
inline Stereo mixWithTail(Stereo input, Stereo tail, float mix, float sendGain) noexcept
{
    if (sendGain == 1.0f)
        return { std::lerp(input[0], tail[0], mix), std::lerp(input[1], tail[1], mix) };

    // The send fades out while the wet return keeps its Mix level and the dry path returns to unity.
    const auto dryGain = 1.0f - mix * sendGain;
    return { input[0] * dryGain + tail[0] * mix, input[1] * dryGain + tail[1] * mix };
}
} // namespace cyfrin
