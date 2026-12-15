#pragma once

#include <cmath>
#include <optional>

namespace cyfrin
{
/// Lower supported host or local tempo in beats per minute.
inline constexpr double minimumTempo = 30.0;
/// Upper supported host or local tempo in beats per minute.
inline constexpr double maximumTempo = 320.0;
/// Fallback tempo in beats per minute when host timing is unavailable.
inline constexpr double defaultTempo = 120.0;
/// Update a tap history from a monotonic timestamp in milliseconds and return a supported tempo in BPM.
inline std::optional<double> tempoFromTap(double timeMs, std::optional<double>& previous) noexcept
{
    if (!std::isfinite(timeMs))
        return {};
    const auto interval = timeMs - previous.value_or(timeMs);
    previous = timeMs;
    constexpr double millisecondsPerMinute = 60000.0;
    if (interval < millisecondsPerMinute / maximumTempo || interval > millisecondsPerMinute / minimumTempo)
        return {};
    return millisecondsPerMinute / interval;
}

} // namespace cyfrin
