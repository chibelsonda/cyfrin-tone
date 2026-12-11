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
float DelayLine::read(float delay) const noexcept
{
    const auto offset = static_cast<std::size_t>(delay);
    const auto fraction = delay - static_cast<float>(offset);
    const auto first = position >= offset ? position - offset : position + data.size() - offset;
    const auto second = first == 0 ? data.size() - 1 : first - 1;
    return std::lerp(data[first], data[second], fraction);
}
void DelayLine::push(float input) noexcept
{
    data[position] = keepNormal(input);
    if (++position == data.size())
        position = 0;
}
} // namespace cyfrin
