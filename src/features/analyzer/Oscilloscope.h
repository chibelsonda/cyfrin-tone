#pragma once

#include <array>
#include <span>

namespace cyfrin
{
struct ScopeRange { float minimum = 0.0f, maximum = 0.0f; };

struct ScopeWindow
{
    enum class Trigger { free, left, right };

    std::array<std::span<const float>, 2> channels;
    float start = 0.0f, intervals = 0.0f, milliseconds = 0.0f;
    Trigger trigger = Trigger::free;
    float triggerPosition = 0.0f;
};

ScopeWindow scopeWindow(std::span<const float> left, std::span<const float> right, float rate, float milliseconds) noexcept;
ScopeRange scopeRange(std::span<const float> samples, float first, float last) noexcept;
} // namespace cyfrin
