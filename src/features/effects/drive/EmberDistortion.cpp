#include "features/effects/drive/EmberDistortion.h"

namespace cyfrin
{
template<unsigned Factor>
void EmberDistortion::Voice<Factor>::prepare(double rate) noexcept
{
    waveshaper.prepare(rate);
    lowCoefficient = lowpassCoefficient(590.0f, rate * Factor);
    setSpeed(tone, 12.0f, rate);
}

template<unsigned Factor>
void EmberDistortion::Voice<Factor>::reset() noexcept
{
    waveshaper.reset();
    low = toneFilter = {};
}

template<unsigned Factor>
void EmberDistortion::Voice<Factor>::configureTone(double rate, float cutoff, bool immediate) noexcept
{
    update(tone, lowpassCoefficient(cutoff, rate * Factor), immediate);
}

template<unsigned Factor>
Stereo EmberDistortion::Voice<Factor>::process(Stereo samples, float boost, float outputLevel) noexcept
{
    const auto toneCoefficient = tone.next();
    return waveshaper.process(samples, outputLevel, [this, boost, toneCoefficient](std::size_t channel, float input)
    {
        const auto bassBand = low[channel].process(input, lowCoefficient);
        // Keep part of the bass outside the clipping stage so hard drive retains the low notes.
        const auto edge = (input - 0.68f * bassBand) * boost;
        const auto shaped = saturate(edge * (edge >= 0 ? 1.15f : 0.82f)) + 0.25f * bassBand;
        return toneFilter[channel].process(shaped, toneCoefficient) * 0.62f;
    });
}

void EmberDistortion::prepare(double sampleRate) noexcept
{
    *this = EmberDistortion {};
    rate = sampleRate;
    for (auto* control : { &gain, &level })
        setSpeed(*control, 12, rate);
    const auto initialMode = static_cast<std::size_t>(parameters[index(Param::driveOversampling)].initial);
    forEachVoice([&](auto& voice, Smoother& weight, std::size_t mode)
    {
        voice.prepare(rate);
        setSpeed(weight, 8.0f, rate);
        weight.setImmediate(mode == initialMode ? 1.0f : 0.0f);
    });
}

void EmberDistortion::configure(const Values& values, bool immediate) noexcept
{
    update(gain, 0.95f + 6.8f * param(values, Param::driveGain) * 0.01f, immediate);
    update(level, dbToGain(param(values, Param::driveLevel)), immediate);
    const auto cutoff = 900 + 54 * param(values, Param::driveTone);
    const auto selected = static_cast<std::size_t>(oversamplingModeFor(param(values, Param::driveOversampling)));
    forEachVoice([&](auto& voice, Smoother& weight, std::size_t mode)
    {
        const auto dormant = weight.current == 0.0f && weight.target == 0.0f;
        const auto active = mode == selected;
        update(weight, active ? 1.0f : 0.0f, immediate);
        if (!active && weight.current == 0.0f)
            return;
        if (dormant)
            voice.reset();
        voice.configureTone(rate, cutoff, immediate || dormant);
    });
}

Stereo EmberDistortion::process(Stereo samples) noexcept
{
    const auto boost = gain.next();
    const auto outputLevel = level.next();
    Stereo output {};
    float total = 0.0f;
    forEachVoice([&](auto& voice, Smoother& envelope, std::size_t)
    {
        const auto weight = envelope.current == envelope.target ? envelope.current : envelope.next();
        if (weight == 0.0f)
            return;
        const auto sample = voice.process(samples, boost, outputLevel);
        if (total == 0.0f)
            output = sample;
        else
            for (std::size_t channel = 0; channel < output.size(); ++channel)
                output[channel] = std::lerp(output[channel], sample[channel], weight / (total + weight));
        total += weight;
    });
    return output;
}
} // namespace cyfrin
