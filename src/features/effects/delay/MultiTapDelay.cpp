#include "features/effects/delay/MultiTapDelay.h"

#include "core/dsp/TailMix.h"
#include "features/effects/delay/DelayTiming.h"

#include <algorithm>

namespace cyfrin
{
namespace
{
constexpr std::array tapRatios { 0.375f, 0.5f, 0.75f, 1.0f };
constexpr std::array tapGains { 0.40f, 0.30f, 0.18f, 0.12f };
constexpr std::array tapBalances { -1.0f, 1.0f, -0.65f, 0.65f };
}

void MultiTapDelay::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    delay.prepare(samplesPerMillisecond, 480.0f, 2000.0f);
    feedbackLow = {};
    feedbackCoefficient = lowpassCoefficient(5800.0f, sampleRate);
    for (auto* control : { &feedback, &spread, &mix })
        setSpeed(*control, 20.0f, sampleRate);
}

void MultiTapDelay::reset() noexcept
{
    delay.reset();
    feedbackLow = {};
}

void MultiTapDelay::configure(const Values& values, double bpm, bool immediate) noexcept
{
    delay.setTarget(delayMilliseconds(values, multiTapTiming, bpm) * samplesPerMillisecond, immediate);
    update(feedback, param(values, Param::multiTapFeedback) * 0.01f, immediate);
    update(spread, param(values, Param::multiTapSpread) * 0.01f, immediate);
    update(mix, param(values, Param::multiTapMix) * 0.01f, immediate);
}

Stereo MultiTapDelay::process(Stereo input, float sendGain) noexcept
{
    const auto taps = delay.readTaps(tapRatios);
    const auto width = spread.next();
    Stereo echoes {};
    for (std::size_t tap = 0; tap < taps.size(); ++tap)
    {
        const auto balance = width * tapBalances[tap];
        echoes[0] += taps[tap][0] * tapGains[tap] * (1.0f - std::max(0.0f, balance));
        echoes[1] += taps[tap][1] * tapGains[tap] * (1.0f - std::max(0.0f, -balance));
    }

    // Only the last tap feeds back, so each pass repeats the same rhythmic pattern.
    const auto regeneration = feedback.next();
    Stereo write;
    for (std::size_t channel = 0; channel < write.size(); ++channel)
        write[channel] = input[channel] * sendGain
            + regeneration * feedbackLow[channel].process(taps.back()[channel], feedbackCoefficient);
    delay.push(write);
    return mixWithTail(input, echoes, mix.next(), sendGain);
}
} // namespace cyfrin
