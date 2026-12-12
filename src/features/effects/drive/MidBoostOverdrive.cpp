#include "features/effects/drive/MidBoostOverdrive.h"

#include <cmath>
#include <numeric>

namespace cyfrin
{
namespace
{
constexpr float damping = 1.0f / 1.45f;

double integratedClip(double input) noexcept
{
    const auto magnitude = std::abs(input);
    return magnitude - std::log1p(magnitude);
}

double clip(double input) noexcept
{
    return input / (1.0 + std::abs(input));
}
} // namespace

void MidBoostOverdrive::prepare(double rate) noexcept
{
    channels = {};
    sampleRate = rate;
    dcCoefficient = lowpassCoefficient(14.0f, rate);
    for (auto* control : { &drive, &focus, &mids, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void MidBoostOverdrive::configure(const Values& values, bool immediate) noexcept
{
    update(drive, dbToGain(-6.0f + 0.36f * param(values, Param::midBoostDrive)), immediate);
    update(focus, static_cast<float>(prewarpFrequency(sampleRate, param(values, Param::midBoostFocus))), immediate);
    update(mids, dbToGain(param(values, Param::midBoostMids)) - 1.0f, immediate);
    update(level, dbToGain(param(values, Param::midBoostLevel)), immediate);
}

Stereo MidBoostOverdrive::process(Stereo samples) noexcept
{
    const auto gain = static_cast<double>(drive.next());
    const auto bandMix = static_cast<double>(mids.next()) / gain;
    const auto tone = StateVariableFilter<float>::design(focus.next(), damping);
    const auto output = level.next();
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        auto& channel = channels[i];
        const auto band = channel.midBand.process(samples[i], tone).band * damping;
        const auto driven = band * gain;
        const auto integrated = integratedClip(driven);
        const auto delta = driven - channel.lastInput;
        // Average the nonlinear branch over the previous-to-current sample interval.
        const auto shaped = std::abs(delta) < 1.0e-5 ? clip(std::midpoint(driven, channel.lastInput))
                                                     : (integrated - channel.lastIntegral) / delta;
        channel.lastInput = driven;
        channel.lastIntegral = integrated;
        const auto boosted = static_cast<float>(shaped * bandMix);
        samples[i] = output * (samples[i] + boosted - channel.dc.process(boosted, dcCoefficient));
    }
    return samples;
}
} // namespace cyfrin
