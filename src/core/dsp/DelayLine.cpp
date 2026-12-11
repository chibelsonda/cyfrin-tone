#include "core/dsp/DelayLine.h"

#include "core/dsp/DspPrimitives.h"

#include <cmath>

namespace cyfrin
{
void DelayLine::prepare(std::size_t capacity)
{
    data.assign(capacity, 0.0f);
    position = 0;
    validSamples = capacity;
}
void DelayLine::reset() noexcept
{
    position = 0;
    // Treat unwritten history as silence without clearing a large buffer on the audio thread.
    validSamples = 0;
}
float DelayLine::readSample(std::size_t offset) const noexcept
{
    if (offset > validSamples || (offset == 0 && validSamples != data.size()))
        return 0.0f;
    return data[position >= offset ? position - offset : position + data.size() - offset];
}

float DelayLine::read(float delay) const noexcept
{
    const auto offset = static_cast<std::size_t>(delay);
    const auto fraction = delay - static_cast<float>(offset);
    return std::lerp(readSample(offset), readSample(offset + 1), fraction);
}

float DelayLine::readCubic(float delay) const noexcept
{
    const auto offset = static_cast<std::size_t>(delay);
    const auto t = delay - static_cast<float>(offset);
    const auto a = readSample(offset);
    const auto b = readSample(offset + 1);
    const auto slopeA = 0.5f * (b - readSample(offset - 1));
    const auto slopeB = 0.5f * (readSample(offset + 2) - a);
    const auto delta = b - a;
    // Cubic Hermite interpolation with centered endpoint slopes.
    return a + t * (slopeA + t * (3.0f * delta - 2.0f * slopeA - slopeB
                                  + t * (slopeA + slopeB - 2.0f * delta)));
}
float DelayLine::allPass(float input, float delay, float coefficient) noexcept
{
    const auto delayed = read(delay);
    const auto stored = input + coefficient * delayed;
    const auto output = delayed - coefficient * stored;
    push(stored);
    return output;
}

void DelayLine::push(float input) noexcept
{
    data[position] = keepNormal(input);
    if (validSamples < data.size())
        ++validSamples;
    if (++position == data.size())
        position = 0;
}
} // namespace cyfrin
