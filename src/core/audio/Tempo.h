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

/// Meter and click division for a tempo expressed in quarter notes per minute.
struct MusicalMeter
{
    static constexpr int maximumBeatsPerBar = 12;
    static constexpr int maximumSubdivisions = 4;

    int beats = 4;
    int beatUnit = 4; // Denominator of the time signature.
    int subdivisions = 1; // Even click pulses per denominator beat.

    /// Check that the meter fits the editor, click and count-in limits.
    constexpr bool valid() const noexcept
    {
        return beats >= 1 && beats <= maximumBeatsPerBar && subdivisions >= 1 && subdivisions <= maximumSubdivisions
            && (beatUnit == 2 || beatUnit == 4 || beatUnit == 8 || beatUnit == 16);
    }

    /// Convert a denominator beat to seconds. @pre The meter and quarter-note tempo are valid.
    constexpr double beatSeconds(double quarterBpm) const noexcept { return 240.0 / (quarterBpm * beatUnit); }
    constexpr double barSeconds(double quarterBpm) const noexcept { return beats * beatSeconds(quarterBpm); }

    bool operator==(const MusicalMeter&) const = default;
};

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
