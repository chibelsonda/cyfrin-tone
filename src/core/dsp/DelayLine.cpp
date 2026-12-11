#include "core/dsp/DelayLine.h"

#include "core/dsp/DspPrimitives.h"

#include <cmath>

namespace cyfrin
{
void DelayLine::prepare(std::size_t capacity)
{
    data.assign(capacity, 0.0f);
    position = 0;
}
void DelayLine::reset() noexcept
{
    std::fill(data.begin(), data.end(), 0.0f);
    position = 0;
}
std::size_t DelayLine::readIndex(std::size_t offset) const noexcept
{
    return position >= offset ? position - offset : position + data.size() - offset;
}

float DelayLine::read(float delay) const noexcept
{
    const auto offset = static_cast<std::size_t>(delay);
    const auto fraction = delay - static_cast<float>(offset);
    const auto first = readIndex(offset);
    const auto second = first == 0 ? data.size() - 1 : first - 1;
    return std::lerp(data[first], data[second], fraction);
}

float DelayLine::readCubic(float delay) const noexcept
{
    const auto offset = static_cast<std::size_t>(delay);
    const auto t = delay - static_cast<float>(offset);
    const auto a = data[readIndex(offset)];
    const auto b = data[readIndex(offset + 1)];
    const auto slopeA = 0.5f * (b - data[readIndex(offset - 1)]);
    const auto slopeB = 0.5f * (data[readIndex(offset + 2)] - a);
    const auto delta = b - a;
    // Cubic Hermite interpolation with centered endpoint slopes.
    return a + t * (slopeA + t * (3.0f * delta - 2.0f * slopeA - slopeB
                                  + t * (slopeA + slopeB - 2.0f * delta)));
}
void DelayLine::push(float input) noexcept
{
    data[position] = keepNormal(input);
    if (++position == data.size())
        position = 0;
}
} // namespace cyfrin
