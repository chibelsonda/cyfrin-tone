#include "features/effects/modulation/OpticalVibe.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
void OpticalVibe::prepare(double sampleRate) noexcept
{
    channels = {};
    constexpr std::array stageFrequencies { 160.0, 420.0, 960.0, 2250.0 };
    for (std::size_t i = 0; i < stageFrequencies.size(); ++i)
        centerPoles[i] = std::tan(std::numbers::pi * stageFrequencies[i] / sampleRate);

    lampRise = timeCoefficient(12.0f, sampleRate);
    lampFall = timeCoefficient(45.0f, sampleRate);
    lfo.prepare(sampleRate);
    setSpeed(depth, 20.0f, sampleRate);
    setSpeed(mix, 20.0f, sampleRate);
}

void OpticalVibe::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::vibeRate), param(values, Param::vibeWidth), immediate);
    update(depth, param(values, Param::vibeDepth) * 0.0105f, immediate);
    update(mix, param(values, Param::vibeMode) > 0.5f ? 1.0f : 0.5f, immediate);
}

Stereo OpticalVibe::process(Stereo input) noexcept
{
    const auto motion = lfo.next();
    const auto excursion = depth.next();
    const auto blend = mix.next();
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        auto& channel = channels[i];
        const auto light = 0.5f + 0.5f * motion[i];
        const auto target = light * light;
        const auto lamp = channel.lamp.process(target, target > channel.lamp.value ? lampRise : lampFall);
        const auto shift = std::exp2(static_cast<double>(excursion * (2.0f * lamp - 1.0f)));
        auto wet = input[i];
        for (std::size_t stage = 0; stage < centerPoles.size(); ++stage)
        {
            const auto pole = centerPoles[stage] * shift;
            const auto reflection = static_cast<float>((pole - 1.0) / (pole + 1.0));
            const auto transmission = std::sqrt(1.0f - reflection * reflection);
            wet = channel.stages[stage].process(wet, reflection, transmission);
        }
        input[i] = std::lerp(input[i], wet, blend);
    }
    return input;
}
} // namespace cyfrin
