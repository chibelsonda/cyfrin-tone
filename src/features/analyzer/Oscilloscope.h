#pragma once

#include <array>
#include <span>

namespace cyfrin
{
/// Minimum and maximum linear amplitudes across a display bin.
struct ScopeRange { float minimum = 0.0f, maximum = 0.0f; };

/// Visible waveform interval and trigger information for the scope.
struct ScopeWindow
{
    /// Choose free scrolling or the channel used to align the time window.
    enum class Trigger { free, left, right };

    std::array<std::span<const float>, 2> channels;
    float start = 0.0f, intervals = 0.0f, milliseconds = 0.0f;
    Trigger trigger = Trigger::free;
    float triggerPosition = 0.0f;
};

/// Choose a visible interval from the sample buffers using the rate in Hz and requested duration in ms.
ScopeWindow scopeWindow(std::span<const float> left, std::span<const float> right, float rate, float milliseconds) noexcept;
/// Return the amplitude envelope for the specified sample interval, including fractional positions.
ScopeRange scopeRange(std::span<const float> samples, float first, float last) noexcept;
} // namespace cyfrin
