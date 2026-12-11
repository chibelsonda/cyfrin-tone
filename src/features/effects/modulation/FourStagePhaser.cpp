#include "features/effects/modulation/FourStagePhaser.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
constexpr auto centerHz = 620.0;
constexpr auto sweepOctaves = 2.0f;
constexpr auto feedbackLimit = 0.65f;
} // namespace

void FourStagePhaser::prepare(double sampleRate) noexcept
{
    channels = {};
    prewarpScale = std::numbers::pi * centerHz / sampleRate;
    lfo.prepare(sampleRate);
    for (auto* control : { &depth, &feedback, &mix })
        setSpeed(*control, 20.0f, sampleRate);
}

void FourStagePhaser::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::phaserRate), param(values, Param::phaserWidth), immediate);
    update(depth, param(values, Param::phaserDepth) * (sweepOctaves / 100.0f), immediate);
    update(feedback, std::clamp(param(values, Param::phaserFeedback) * 0.01f, -feedbackLimit, feedbackLimit), immediate);
    update(mix, param(values, Param::phaserMix) * 0.01f, immediate);
}

Stereo FourStagePhaser::process(Stereo input) noexcept
{
    const auto modulation = lfo.next();
    const auto excursion = depth.next();
    const auto regeneration = feedback.next();
    const auto amount = mix.next();

    for (std::size_t channel = 0; channel < channels.size(); ++channel)
    {
        const auto pole = std::tan(prewarpScale * std::exp2(static_cast<double>(excursion * modulation[channel])));
        const auto reflection = static_cast<float>((pole - 1.0) / (pole + 1.0));
        const auto transmission = std::sqrt(1.0f - reflection * reflection);
        auto& state = channels[channel];
        auto wet = input[channel] + regeneration * state.previousWet;
        for (auto& stage : state.stages)
            wet = stage.process(wet, reflection, transmission);
        state.previousWet = keepNormal(wet);
        input[channel] = std::lerp(input[channel], wet, amount);
    }
    return input;
}
} // namespace cyfrin
