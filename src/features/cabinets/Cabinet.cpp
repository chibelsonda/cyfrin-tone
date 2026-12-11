#include "features/cabinets/Cabinet.h"

namespace cyfrin
{
void Cabinet::prepare(double sampleRate, std::span<const float> impulse)
{
    rate = sampleRate;
    low = {};
    high = {};
    setSpeed(lowCoefficient, 10, rate);
    setSpeed(highCoefficient, 10, rate);
    for (auto& convolver : convolvers)
        convolver.prepare(impulse);
}
void Cabinet::configure(const Values& values, bool immediate) noexcept
{
    update(lowCoefficient, lowpassCoefficient(param(values, Param::cabLowCut), rate), immediate);
    update(highCoefficient, lowpassCoefficient(param(values, Param::cabHighCut), rate), immediate);
}
Stereo Cabinet::process(Stereo samples) noexcept
{
    const auto lowCut = lowCoefficient.next();
    const auto highCut = highCoefficient.next();
    for (std::size_t channel = 0; channel < samples.size(); ++channel)
    {
        const auto filtered = convolvers[channel].process(samples[channel]);
        samples[channel] = high[channel].process(filtered - low[channel].process(filtered, lowCut), highCut);
    }
    return samples;
}
} // namespace cyfrin
