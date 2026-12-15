#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>

namespace cyfrin::ui
{
/// Format playback or recording time in seconds for display in the transport.
inline juce::String transportTime(double seconds, bool hundredths = false)
{
    const auto scale = hundredths ? 100 : 10;
    const auto units = static_cast<int>(std::max(0.0, seconds) * scale);
    return juce::String(units / (60 * scale)).paddedLeft('0', 2)
        + ":" + juce::String(units / scale % 60).paddedLeft('0', 2)
        + "." + juce::String(units % scale).paddedLeft('0', hundredths ? 2 : 1);
}
} // namespace cyfrin::ui
