#include "features/effects/modulation/MultiStagePhaser.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
constexpr double centerHz = 720.0;
constexpr float sweepOctaves = 2.0f;
constexpr float feedbackLimit = 0.60f;

struct Coefficients
{
    float reflection, transmission;
};

Coefficients allPassCoefficients(double angle) noexcept
{
    const auto pole = std::tan(angle);
    const auto reflection = static_cast<float>((pole - 1.0) / (pole + 1.0));
    return { reflection, std::sqrt(1.0f - reflection * reflection) };
}
} // namespace

void MultiStagePhaser::prepare(double sampleRate) noexcept
{
    channels = {};
    prewarpScale = std::numbers::pi * centerHz / sampleRate;
    lfo.prepare(sampleRate);
    for (auto* control : { &depth, &feedback, &mix })
        setSpeed(*control, 20.0f, sampleRate);
    for (auto& weight : tapWeights)
        setSpeed(weight, 15.0f, sampleRate);
    configure(defaults(), true);
}

void MultiStagePhaser::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::multiStagePhaserRate), param(values, Param::multiStagePhaserWidth), immediate);
    update(depth, param(values, Param::multiStagePhaserDepth) * (sweepOctaves / 100.0f), immediate);
    update(feedback, std::clamp(param(values, Param::multiStagePhaserFeedback) * 0.01f, -feedbackLimit, feedbackLimit), immediate);
    update(mix, param(values, Param::multiStagePhaserMix) * 0.01f, immediate);
    const auto choice = std::round(param(values, Param::multiStagePhaserStages));
    for (std::size_t i = 0; i < tapWeights.size(); ++i)
        update(tapWeights[i], choice == static_cast<float>(i) ? 1.0f : 0.0f, immediate);
}

Stereo MultiStagePhaser::process(Stereo input) noexcept
{
    const auto modulation = lfo.next();
    const auto excursion = depth.next();
    const auto regeneration = feedback.next();
    const auto amount = mix.next();
    std::array<float, stageCounts.size()> weights {};
    for (std::size_t i = 0; i < weights.size(); ++i)
        weights[i] = tapWeights[i].next();

    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        auto& state = channels[channel];
        const auto angle = prewarpScale * std::exp2(static_cast<double>(excursion * modulation[channel]));
        const std::array poles { allPassCoefficients(angle * 0.75), allPassCoefficients(angle / 0.75) };
        auto signal = input[channel] + regeneration * state.previousWet;
        float wet = 0.0f;
        std::size_t stage = 0;
        // The whole cascade stays warm while the three output taps crossfade.
        for (std::size_t tap = 0; tap < stageCounts.size(); ++tap)
        {
            for (; stage < stageCounts[tap]; ++stage)
            {
                const auto& pole = poles[stage % poles.size()];
                signal = state.stages[stage].process(signal, pole.reflection, pole.transmission);
            }
            wet += weights[tap] * signal;
        }
        // Bound the feedback send for hot internal rack levels without clipping the wet output.
        state.previousWet = keepNormal(std::clamp(wet, -2.0f, 2.0f));
        input[channel] = std::lerp(input[channel], wet, amount);
    }
    return input;
}
} // namespace cyfrin
