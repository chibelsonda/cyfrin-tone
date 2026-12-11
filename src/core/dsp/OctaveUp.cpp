#include "core/dsp/OctaveUp.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
void OctaveUp::prepare(double sampleRate)
{
    halfWindow = static_cast<std::size_t>(std::lround(0.016 * sampleRate));
    for (auto& line : lines)
        line.prepare(2 * halfWindow + 3);
    coefficient = lowpassCoefficient(std::min(4200.0f, 0.12f * static_cast<float>(sampleRate)), sampleRate);
    reset();
}

void OctaveUp::reset() noexcept
{
    for (auto& line : lines)
        line.reset();
    filters = {};
    phase = 0;
}

Stereo OctaveUp::process(Stereo input) noexcept
{
    // Decreasing the tap age by one while the write head advances reads at twice the input speed.
    const auto newer = halfWindow + 2 - phase;
    const auto older = newer + halfWindow;
    const auto x = static_cast<float>(phase) / static_cast<float>(halfWindow);
    const auto weight = x * x * (3.0f - 2.0f * x);
    Stereo octave;
    for (std::size_t channel = 0; channel < lines.size(); ++channel)
    {
        auto sample = input[channel];
        for (auto& filter : filters[channel])
            sample = filter.process(sample, coefficient);

        auto& line = lines[channel];
        octave[channel] = std::lerp(line.readSample(newer), line.readSample(older), weight);
        line.push(sample);
    }
    if (++phase == halfWindow)
        phase = 0;
    return octave;
}
} // namespace cyfrin
