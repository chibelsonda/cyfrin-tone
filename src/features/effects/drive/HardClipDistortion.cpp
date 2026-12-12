#include "features/effects/drive/HardClipDistortion.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace cyfrin
{
namespace
{
constexpr float clipThreshold = 0.48f;

float filterCutoff(const Values& values) noexcept
{
    return std::lerp(9400.0f, 1200.0f, param(values, Param::hardClipFilter) * 0.01f);
}

float averageClamp(double previous, double current, double lower) noexcept
{
    // Integrate the hard clamp over the interval. Both endpoints use the
    // current thresholds so automation cannot introduce an integral jump.
    const auto integral = [lower](double x)
    {
        const auto limit = std::clamp(x, lower, static_cast<double>(clipThreshold));
        return limit * (x - 0.5 * limit);
    };
    const auto delta = current - previous;
    return static_cast<float>(std::abs(delta) < 1.0e-5
        ? std::clamp(std::midpoint(previous, current), lower, static_cast<double>(clipThreshold))
        : (integral(current) - integral(previous)) / delta);
}
} // namespace

void HardClipDistortion::prepare(double rate) noexcept
{
    channels = {};
    inputCoefficient = lowpassCoefficient(120.0f, rate);
    outputCoefficient = lowpassCoefficient(17.0f, rate);
    for (auto* control : { &drive, &asymmetry, &level })
        setSpeed(*control, 12.0f, rate);
    const auto initial = defaults();
    filter.prepare(2.0 * rate, filterCutoff(initial), true);
    configure(initial, true);
}

void HardClipDistortion::configure(const Values& values, bool immediate) noexcept
{
    update(drive, dbToGain(3.0f + 0.33f * param(values, Param::hardClipDrive)), immediate);
    update(asymmetry, param(values, Param::hardClipAsymmetry) * 0.0055f, immediate);
    update(level, dbToGain(param(values, Param::hardClipLevel)), immediate);
    filter.configure(filterCutoff(values), true, immediate);
}

Stereo HardClipDistortion::process(Stereo samples) noexcept
{
    const auto gain = drive.next();
    const auto lower = -clipThreshold * (1.0f - asymmetry.next());
    const auto outputGain = level.next();
    Stereo first {}, second {};
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        auto& channel = channels[i];
        const auto coupled = samples[i] - channel.inputCoupling.process(samples[i], inputCoefficient);
        const auto current = coupled * gain;
        const auto middle = std::midpoint(channel.previous, current);
        first[i] = averageClamp(channel.previous, middle, lower);
        second[i] = averageClamp(middle, current, lower);
        channel.previous = current;
    }
    filter.process(first);
    auto output = filter.process(second);
    for (std::size_t i = 0; i < samples.size(); ++i)
        output[i] = outputGain * (output[i] - channels[i].outputCoupling.process(output[i], outputCoefficient));
    return output;
}
} // namespace cyfrin
