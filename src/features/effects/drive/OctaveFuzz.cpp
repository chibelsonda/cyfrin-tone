#include "features/effects/drive/OctaveFuzz.h"

#include <cmath>

namespace cyfrin
{
namespace
{
float rectify(float input) noexcept
{
    constexpr float knee = 0.0625f;
    const auto square = input * input;
    // A rounded full-wave fold with zero output at zero input.
    return square / (std::sqrt(square + knee * knee) + knee);
}
} // namespace

void OctaveFuzz::prepare(double rate, OversamplingMode mode) noexcept
{
    sampleRate = rate;
    channels = {};
    oversampler.prepare(rate, mode);
    const auto internalRate = rate * oversampler.factor();
    inputCoefficient = lowpassCoefficient(57.0f, internalRate);
    rectifierCoefficient = lowpassCoefficient(1800.0f, internalRate);
    rectifierDcCoefficient = lowpassCoefficient(42.0f, internalRate);
    outputCoefficient = lowpassCoefficient(16.0f, rate);
    for (auto* control : { &fuzz, &octave, &tone, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void OctaveFuzz::configure(const Values& values, bool immediate) noexcept
{
    update(fuzz, dbToGain(8.0f + 0.33f * param(values, Param::octaveFuzzDrive)), immediate);
    update(octave, param(values, Param::octaveFuzzMix) * 0.01f, immediate);
    const auto cutoff = std::lerp(1600.0f, 9200.0f, param(values, Param::octaveFuzzTone) * 0.01f);
    update(tone, lowpassCoefficient(cutoff, sampleRate), immediate);
    update(level, dbToGain(param(values, Param::octaveFuzzLevel)), immediate);
}

Stereo OctaveFuzz::process(Stereo samples) noexcept
{
    const auto gain = fuzz.next();
    const auto octaveGain = 0.52f * gain;
    const auto mix = octave.next();
    auto output = oversampler.process(samples, [&](Stereo input)
    {
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            auto& channel = channels[i];
            const auto coupled = input[i] - channel.inputCoupling.process(input[i], inputCoefficient);
            const auto base = 0.60f * saturate(gain * coupled);
            const auto folded = rectify(octaveGain * channel.rectifierInput.process(coupled, rectifierCoefficient));
            const auto centered = folded - channel.rectifierCoupling.process(folded, rectifierDcCoefficient);
            const auto upper = 0.64f * saturate(2.25f * centered);
            input[i] = std::lerp(base, upper, mix);
        }
        return input;
    });
    const auto toneCoefficient = tone.next();
    const auto outputGain = level.next();
    for (std::size_t i = 0; i < output.size(); ++i)
    {
        auto& channel = channels[i];
        const auto filtered = channel.tone.process(output[i], toneCoefficient);
        output[i] = (filtered - channel.outputCoupling.process(filtered, outputCoefficient)) * outputGain;
    }
    return output;
}
} // namespace cyfrin
