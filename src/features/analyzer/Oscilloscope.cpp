#include "features/analyzer/Oscilloscope.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
float amplitude(float value) noexcept
{
    return std::isfinite(value) ? std::clamp(value, -32.0f, 32.0f) : 0.0f;
}

float interpolate(std::span<const float> samples, float index) noexcept
{
    const auto first = static_cast<std::size_t>(index);
    const auto second = std::min(first + 1, samples.size() - 1);
    return std::lerp(amplitude(samples[first]), amplitude(samples[second]), index - static_cast<float>(first));
}
} // namespace

ScopeRange scopeRange(std::span<const float> samples, float first, float last) noexcept
{
    if (samples.empty() || !std::isfinite(first) || !std::isfinite(last))
        return {};

    const auto maximumIndex = static_cast<float>(samples.size() - 1);
    first = std::clamp(first, 0.0f, maximumIndex);
    last = std::clamp(last, first, maximumIndex);
    const auto start = interpolate(samples, first), end = interpolate(samples, last);
    ScopeRange range { std::min(start, end), std::max(start, end) };
    for (auto i = static_cast<std::size_t>(std::ceil(first)); i <= static_cast<std::size_t>(last); ++i)
    {
        const auto sample = amplitude(samples[i]);
        range.minimum = std::min(range.minimum, sample);
        range.maximum = std::max(range.maximum, sample);
    }
    return range;
}

ScopeWindow scopeWindow(std::span<const float> leftSamples, std::span<const float> rightSamples,
                        float rate, float milliseconds) noexcept
{
    ScopeWindow window {};
    if (leftSamples.size() < 2 || (!rightSamples.empty() && rightSamples.size() != leftSamples.size())
        || !std::isfinite(rate) || rate < 8000.0f || rate > 384000.0f || !std::isfinite(milliseconds) || milliseconds <= 0.0f)
        return window;

    window.channels = { leftSamples, rightSamples };
    const auto size = static_cast<int>(leftSamples.size());
    const auto maximumIntervals = static_cast<float>(size - 1);
    const auto intervals = static_cast<int>(std::round(std::clamp(milliseconds * rate * 0.001f, 1.0f, maximumIntervals)));
    const auto latestStart = size - 1 - intervals;
    const auto preTrigger = intervals / 5;
    const auto lastCrossing = latestStart + preTrigger;
    const auto firstCrossing = std::max(preTrigger + 1, lastCrossing - static_cast<int>(0.06f * rate));
    window.start = static_cast<float>(latestStart);
    window.intervals = static_cast<float>(intervals);
    window.milliseconds = window.intervals * 1000.0f / rate;
    window.triggerPosition = static_cast<float>(preTrigger) / window.intervals;

    if (firstCrossing > lastCrossing)
        return window;
    const auto first = static_cast<float>(firstCrossing - 1);
    const auto last = static_cast<float>(lastCrossing);
    const auto left = scopeRange(window.channels[0], first, last);
    const auto right = scopeRange(window.channels[1], first, last);
    const auto useRight = right.maximum - right.minimum > 1.05f * (left.maximum - left.minimum);
    const auto reference = window.channels[useRight ? 1u : 0u];
    const auto range = useRight ? right : left;
    const auto threshold = std::max(0.00012f, 0.025f * (range.maximum - range.minimum));
    if (range.minimum > -threshold || range.maximum < threshold)
        return window;

    // Take the newest rising crossing with room for the full time window. Interpolate to stabilize the trace between samples.
    auto previous = amplitude(reference[static_cast<std::size_t>(firstCrossing - 1)]);
    auto armed = previous <= -threshold;
    for (int i = firstCrossing; i <= lastCrossing; ++i)
    {
        const auto next = amplitude(reference[static_cast<std::size_t>(i)]);
        armed = armed || next <= -threshold;
        if (armed && previous < 0.0f && next >= 0.0f)
        {
            const auto crossing = static_cast<float>(i - 1) - previous / (next - previous);
            window.start = crossing - static_cast<float>(preTrigger);
            window.trigger = useRight ? ScopeWindow::Trigger::right : ScopeWindow::Trigger::left;
            armed = false;
        }
        previous = next;
    }
    return window;
}
} // namespace cyfrin
