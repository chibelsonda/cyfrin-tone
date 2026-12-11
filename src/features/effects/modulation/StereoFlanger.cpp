#include "features/effects/modulation/StereoFlanger.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float centerMilliseconds = 3.0f;
constexpr float excursionMilliseconds = 2.5f;
} // namespace

void StereoFlanger::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    lfo.prepare(sampleRate);
    feedbackFilter = {};
    lowCut = {};
    feedbackCoefficient = lowpassCoefficient(7200.0f, sampleRate);
    lowCutCoefficient = lowpassCoefficient(90.0f, sampleRate);
    const auto capacity = static_cast<std::size_t>((centerMilliseconds + excursionMilliseconds) * samplesPerMillisecond) + 4;
    for (auto& line : lines)
        line.prepare(capacity);
    for (auto* control : { &depth, &feedback, &mix })
        setSpeed(*control, 20.0f, sampleRate);
}

void StereoFlanger::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::flangerRate), param(values, Param::flangerWidth), immediate);
    update(depth, param(values, Param::flangerDepth) * (excursionMilliseconds / 100.0f), immediate);
    // The cubic tap has a maximum absolute weight sum of 1.25. The low-pass loop and
    // 0.70 feedback keep the worst-case return gain below one at every delay position.
    update(feedback, std::clamp(param(values, Param::flangerFeedback) * 0.01f, -0.70f, 0.70f), immediate);
    update(mix, param(values, Param::flangerMix) * 0.01f, immediate);
}

Stereo StereoFlanger::process(Stereo input) noexcept
{
    const auto modulation = lfo.next();
    const auto excursion = depth.next();
    const auto regeneration = feedback.next();
    const auto amount = mix.next();
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        const auto delay = (centerMilliseconds + excursion * modulation[channel]) * samplesPerMillisecond;
        const auto tap = lines[channel].readCubic(delay);
        const auto filtered = feedbackFilter[channel].process(tap, feedbackCoefficient);
        lines[channel].push(input[channel] + regeneration * filtered);
        const auto wet = filtered - lowCut[channel].process(filtered, lowCutCoefficient);
        input[channel] = std::lerp(input[channel], wet, amount);
    }
    return input;
}
} // namespace cyfrin
