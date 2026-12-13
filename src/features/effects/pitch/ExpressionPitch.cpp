#include "features/effects/pitch/ExpressionPitch.h"

#include <cmath>

namespace cyfrin
{
void ExpressionPitch::prepare(double sampleRate)
{
    // At +24 semitones the read head advances four samples for every input sample.
    constexpr double maximumAgeStep = 3.0;
    shifter.prepare(sampleRate, maximumAgeStep, std::min(10000.0f, static_cast<float>(sampleRate * 0.095)));
    setSpeed(ratio, 8.0f, sampleRate);
    setSpeed(mix, 14.0f, sampleRate);
    configure(defaults(), true);
}

void ExpressionPitch::configure(const Values& values, bool immediate) noexcept
{
    const auto heel = param(values, Param::expressionPitchHeel);
    const auto toe = param(values, Param::expressionPitchToe);
    const auto position = param(values, Param::expressionPitchPosition) * 0.01f;
    const auto shift = std::lerp(heel, toe, position);
    update(ratio, std::exp2(shift / 12.0f), immediate);
    update(mix, param(values, Param::expressionPitchMix) * 0.01f, immediate);
    if (immediate)
        shifter.configure(ratio.current, true);
}

Stereo ExpressionPitch::process(Stereo input) noexcept
{
    const auto smoothedRatio = ratio.next();
    // Return to the direct path when float rounding stalls the final approach to unity.
    const auto neutral = ratio.target == 1.0f && std::abs(smoothedRatio - 1.0f) < 0.00015f;
    shifter.configure(neutral ? 1.0 : smoothedRatio, false);
    const auto wet = shifter.process(input);
    const auto amount = mix.next();
    return { std::lerp(input[0], wet[0], amount), std::lerp(input[1], wet[1], amount) };
}
} // namespace cyfrin
