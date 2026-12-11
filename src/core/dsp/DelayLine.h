#pragma once

#include <cstddef>
#include <vector>

namespace cyfrin
{
class DelayLine
{
public:
    void prepare(std::size_t capacity);
    void reset() noexcept;
    float readSample(std::size_t delay) const noexcept;
    float read(float delay) const noexcept;
    // The caller leaves room for one newer and two older samples around the tap.
    float readCubic(float delay) const noexcept;
    float allPass(float input, float delay, float coefficient) noexcept;
    void push(float input) noexcept;
private:
    std::vector<float> data;
    std::size_t position = 0, validSamples = 0;
};
} // namespace cyfrin
