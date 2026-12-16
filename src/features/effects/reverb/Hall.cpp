#include "features/effects/reverb/Hall.h"
#include "core/dsp/TailMix.h"

#include <cmath>

namespace cyfrin
{
void Hall::prepare(double sampleRate)
{
    rate = sampleRate;
    constexpr std::array times { 0.0297, 0.0351, 0.0397, 0.0433, 0.0479, 0.0531, 0.0593, 0.0671 };
    constexpr std::array diffusionTimes { 0.0061, 0.0089, 0.0107, 0.0143 };
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        lengths[i] = static_cast<float>(std::lround(times[i] * rate));
        lines[i].prepare(static_cast<std::size_t>(lengths[i]) + 2);
        setSpeed(decay[i], 50, rate);
    }
    for (std::size_t i = 0; i < diffusers.size(); ++i)
    {
        diffuserLengths[i] = static_cast<float>(std::lround(diffusionTimes[i] * rate));
        diffusers[i].prepare(static_cast<std::size_t>(diffuserLengths[i]) + 2);
    }
    for (auto& line : predelay)
        line.prepare(static_cast<std::size_t>(rate * 0.025) + 2);
    lowCoefficient = lowpassCoefficient(90, rate);
    setSpeed(dampingCoefficient, 30, rate);
    setSpeed(mix, 15, rate);
    reset();
}

void Hall::reset() noexcept
{
    for (auto& line : lines)
        line.reset();
    for (auto& diffuser : diffusers)
        diffuser.reset();
    for (auto& line : predelay)
        line.reset();
    damping = {};
    dc = {};
}

void Hall::configure(const Values& values, bool immediate) noexcept
{
    const auto rt60 = param(values, Param::reverbDecay);
    // Each line gets a different round-trip gain so the common RT60 target still represents a 60 dB decay in the same time.
    for (std::size_t i = 0; i < decay.size(); ++i)
        update(decay[i], std::pow(0.001f, lengths[i] / (static_cast<float>(rate) * rt60)), immediate);
    update(dampingCoefficient, lowpassCoefficient(param(values, Param::reverbDamping), rate), immediate);
    update(mix, param(values, Param::reverbMix) * 0.01f, immediate);
}

Stereo Hall::process(Stereo samples, float sendGain) noexcept
{
    Stereo diffuse = samples;
    for (std::size_t channel = 0; channel < samples.size(); ++channel)
    {
        diffuse[channel] = predelay[channel].read(static_cast<float>(rate * 0.019));
        predelay[channel].push(samples[channel] * sendGain);
        for (std::size_t stage = 0; stage < 2; ++stage)
        {
            const auto i = channel * 2 + stage;
            const auto delayed = diffusers[i].read(diffuserLengths[i]);
            const auto input = diffuse[channel] + 0.62f * delayed;
            diffuse[channel] = delayed - 0.62f * input;
            diffusers[i].push(input);
        }
    }

    std::array<float, 8> wet {};
    float sum = 0;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        wet[i] = lines[i].read(lengths[i]);
        sum += wet[i];
    }
    const auto damp = dampingCoefficient.next();
    constexpr std::array<float, 8> leftSigns { 1, 1, 1, -1, 1, -1, -1, 1 };
    constexpr std::array<float, 8> rightSigns { 1, -1, 1, 1, -1, 1, 1, 1 };
    Stereo output {};
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        // Subtracting twice the mean of the eight taps forms an energy-preserving reflection before feedback damping.
        const auto reflected = wet[i] - sum * 0.25f;
        const auto filtered = damping[i].process(reflected - dc[i].process(reflected, lowCoefficient), damp);
        const auto injected = 0.34f * (leftSigns[i] * diffuse[0] + rightSigns[i] * diffuse[1]);
        lines[i].push(injected + decay[i].next() * filtered);
        output[0] += leftSigns[i] * wet[i];
        output[1] += rightSigns[i] * wet[i];
    }
    return mixWithTail(samples, { output[0] * 0.31f, output[1] * 0.31f }, mix.next(), sendGain);
}
} // namespace cyfrin
