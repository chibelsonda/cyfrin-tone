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
    void push(float input) noexcept;
private:
    std::vector<float> data;
    std::size_t position = 0;
};
} // namespace cyfrin
