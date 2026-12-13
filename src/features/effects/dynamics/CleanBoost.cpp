#include "features/effects/dynamics/CleanBoost.h"

namespace cyfrin
{
void CleanBoost::prepare(double sampleRate) noexcept
{
    setSpeed(gain, 8.0f, sampleRate);
    configure(defaults(), true);
}

void CleanBoost::configure(const Values& values, bool immediate) noexcept
{
    update(gain, dbToGain(param(values, Param::cleanBoostGain)), immediate);
}

Stereo CleanBoost::process(Stereo input) noexcept
{
    const auto level = gain.next();
    return { input[0] * level, input[1] * level };
}
} // namespace cyfrin
