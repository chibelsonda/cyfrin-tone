#include "features/effects/modulation/RotarySpeaker.h"

namespace cyfrin
{
void RotarySpeaker::Rotor::prepare(double sampleRate, float excursionMilliseconds, float accelerationMilliseconds)
{
    const auto samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    center = 2.0f * samplesPerMillisecond;
    excursion = excursionMilliseconds * samplesPerMillisecond;
    lfo.prepare(sampleRate, accelerationMilliseconds);
    for (auto& line : lines)
        line.prepare(static_cast<std::size_t>(center + excursion) + 4);
}

Stereo RotarySpeaker::Rotor::process(Stereo band, float depth) noexcept
{
    const auto rotation = lfo.next();
    for (std::size_t i = 0; i < band.size(); ++i)
    {
        const auto motion = rotation[i] * depth;
        // The rotor grows louder as it gets closer to the virtual microphone.
        const auto gain = 1.0f - 0.28f * (depth - motion);
        const auto pickedUp = lines[i].readCubic(center - excursion * motion);
        lines[i].push(band[i]);
        band[i] = pickedUp * gain;
    }
    return band;
}

void RotarySpeaker::prepare(double sampleRate)
{
    horn.prepare(sampleRate, 0.65f, 220.0f);
    drum.prepare(sampleRate, 0.24f, 700.0f);
    crossover = {};
    crossoverCoefficient = lowpassCoefficient(800.0f, sampleRate);
    setSpeed(depth, 20.0f, sampleRate);
    setSpeed(mix, 20.0f, sampleRate);
}

void RotarySpeaker::configure(const Values& values, bool immediate) noexcept
{
    const auto rate = param(values, Param::rotaryRate);
    const auto width = param(values, Param::rotaryWidth);
    horn.lfo.configure(rate, width, immediate);
    drum.lfo.configure(rate * 0.78f, width, immediate);
    update(depth, param(values, Param::rotaryDepth) * 0.01f, immediate);
    update(mix, param(values, Param::rotaryMix) * 0.01f, immediate);
}

Stereo RotarySpeaker::process(Stereo input) noexcept
{
    Stereo low, high;
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        low[i] = crossover[i].process(input[i], crossoverCoefficient);
        high[i] = input[i] - low[i];
    }

    const auto amount = depth.next();
    const auto blend = mix.next();
    const auto drumSignal = drum.process(low, amount);
    const auto hornSignal = horn.process(high, amount);
    for (std::size_t i = 0; i < input.size(); ++i)
        input[i] = std::lerp(input[i], drumSignal[i] + hornSignal[i], blend);
    return input;
}
} // namespace cyfrin
