#pragma once

#include "ui/controls/TransportTime.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace cyfrin::ui
{
/// Minimum time span in seconds for ordinary zoom in Takes & Video.
inline constexpr double minimumTimelineSpan = 0.05;

/** Keep the advancing playhead within the leading three quarters of the visible time range.
    @param playhead Current transport position in the same units as @p start and @p span.
    @param start Current left edge of the visible range, in seconds or logical pixels.
    @param span Positive width of the visible range in the same units as @p start.
    @return Requested left edge. The caller clamps it to its scrollable range.
*/
inline double playbackFollowStart(double playhead, double start, double span) noexcept
{
    const auto anchor = span * 0.75;
    return playhead < start || playhead > start + anchor ? playhead - anchor : start;
}

/// Offer the supported display multipliers without changing the track or audio gain.
inline juce::PopupMenu waveformHeightMenu(int selected, std::function<void(int)> choose)
{
    juce::PopupMenu menu;
    for (const auto scale : { 1, 2, 4 })
        menu.addItem(juce::String(scale) + juce::String::fromUTF8("×"), true, scale == selected, [choose, scale] { choose(scale); });
    return menu;
}

/// Match a track zoom modifier chord and return one discrete wheel step in either direction.
inline int trackWheelStep(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel,
                          int modifiers = juce::ModifierKeys::shiftModifier)
{
    using Keys = juce::ModifierKeys;
    if ((event.mods.getRawFlags() & Keys::allKeyboardModifiers) != modifiers || wheel.isInertial)
        return 0;

    // Some platforms deliver Shift-wheel movement on the horizontal axis.
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;
    return (delta > 0.0f) - (delta < 0.0f);
}

/// Ctrl+Shift on Windows and Linux, or Command+Shift on macOS.
inline constexpr int combinedZoomModifiers = juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier;

/// Advance the display multiplier by one preset in the requested direction.
inline int stepWaveformHeight(int current, int direction)
{
    return direction > 0 ? std::min(4, current * 2) : std::max(1, current / 2);
}

/** Step between lane heights spaced by a factor of √2, with an exact stop at the view height.
    @param current Displayed lane height in logical pixels.
    @param minimum Smallest useful lane height in logical pixels.
    @param maximum Available track height in logical pixels, at least the minimum.
    @param direction Positive to enlarge, negative to shrink.
*/
inline int stepTrackLaneHeight(int current, int minimum, int maximum, int direction)
{
    if (minimum >= maximum)
        return maximum;

    constexpr double step = 1.414213562373095;
    auto smaller = minimum;
    for (auto height = minimum * step; ; height *= step)
    {
        const auto candidate = std::min(maximum, juce::roundToInt(height));
        if (candidate > current || candidate == maximum || (candidate == current && direction < 0))
            return direction > 0 ? candidate : smaller;
        smaller = candidate;
    }
}

/// Convert a modified wheel event to a zoom factor. Return 1 for ordinary scrolling.
inline double timelineWheelZoom(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (!event.mods.isCommandDown() || wheel.deltaY == 0.0f || wheel.isInertial)
        return 1.0;
    if (wheel.isSmooth)
        return std::exp2(std::clamp(static_cast<double>(wheel.deltaY) * 4.0, -1.0, 1.0));
    return wheel.deltaY > 0.0f ? 2.0 : 0.5;
}

/// Return a readable time-ruler interval in seconds at or above the requested label spacing.
inline double timelineTickInterval(double target)
{
    constexpr std::array intervals { 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5,
        1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0, 600.0, 1200.0, 1800.0, 3600.0 };
    const auto step = std::lower_bound(intervals.begin(), intervals.end(), target);
    return step == intervals.end() ? intervals.back() : *step;
}

/// Format a ruler tick with enough precision to distinguish adjacent ticks.
inline juce::String timelineTickLabel(double time, double step)
{
    if (step >= 1.0)
        return transportTime(time).upToFirstOccurrenceOf(".", false, false);
    return juce::String(time, step >= 0.1 ? 1 : step >= 0.01 ? 2 : 3) + " s";
}
} // namespace cyfrin::ui
