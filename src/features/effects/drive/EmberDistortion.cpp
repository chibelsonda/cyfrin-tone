#include "features/effects/drive/EmberDistortion.h"

namespace cyfrin
{
void EmberDistortion::prepare(double sampleRate) noexcept
{
    *this = EmberDistortion {};
    rate = sampleRate;
    lowCoefficient = lowpassCoefficient(590.0f, rate * 4);
    for (auto* control : { &gain, &tone, &level })
        setSpeed(*control, 12, rate);
    waveshaper.prepare(rate);
}

void EmberDistortion::configure(const Values& values, bool immediate) noexcept
{
    update(gain, 0.95f + 6.8f * param(values, Param::driveGain) * 0.01f, immediate);
    update(tone, lowpassCoefficient(900 + 54 * param(values, Param::driveTone), rate * 4), immediate);
    update(level, dbToGain(param(values, Param::driveLevel)), immediate);
}

Stereo EmberDistortion::process(Stereo samples) noexcept
{
    const auto boost = gain.next();
    const auto outputLevel = level.next();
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
} // namespace cyfrin
