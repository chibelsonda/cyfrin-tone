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
    float read(float delay) const noexcept;
    // The caller leaves room for one newer and two older samples around the tap.
    float readCubic(float delay) const noexcept;
    void push(float input) noexcept;
private:
    std::size_t readIndex(std::size_t offset) const noexcept;
    std::vector<float> data;
    std::size_t position = 0;
};
} // namespace cyfrin
