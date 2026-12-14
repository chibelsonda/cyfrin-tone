#include "features/analyzer/ToneComparisonPlayback.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
constexpr double fadeSeconds = 0.008;
}

void ToneComparisonPlayback::setSampleRate(unsigned next)
{
    const std::scoped_lock lock(control);
    rate = next;
    side.reset();
    cursor = 0;
    clipBlend.reset(rate, fadeSeconds);
    monitorBlend.reset(rate, fadeSeconds);
    monitorBlend.setCurrentAndTargetValue(0.0f);
}

unsigned ToneComparisonPlayback::sampleRate() const
{
    const std::scoped_lock lock(control);
    return rate;
}

void ToneComparisonPlayback::setClips(std::shared_ptr<const ToneComparison> next)
{
    const std::scoped_lock lock(control);
    clips.swap(next);
    side.reset();
    cursor = 0;
    monitorBlend.setCurrentAndTargetValue(0.0f);
}

bool ToneComparisonPlayback::play(ToneComparisonSide next)
{
    const std::scoped_lock lock(control);
    if (rate == 0 || !clips || clips->before.rate != rate)
        return false;

    const auto blend = next == ToneComparisonSide::after ? 1.0f : 0.0f;
    if (!side)
    {
        cursor = 0;
        clipBlend.setCurrentAndTargetValue(blend);
        monitorBlend.setCurrentAndTargetValue(0.0f);
        monitorBlend.setTargetValue(1.0f);
    }
    else
        clipBlend.setTargetValue(blend);
    side = next;
    return true;
}

void ToneComparisonPlayback::stop()
{
    const std::scoped_lock lock(control);
    side.reset();
    monitorBlend.setTargetValue(0.0f);
}

std::optional<ToneComparisonSide> ToneComparisonPlayback::playing() const
{
    const std::scoped_lock lock(control);
    return side;
}

bool ToneComparisonPlayback::render(juce::AudioBuffer<float>& output) noexcept
{
    const std::unique_lock lock(control, std::try_to_lock);
    if (!lock || (!side && !monitorBlend.isSmoothing()) || output.getNumChannels() == 0)
        return false;

    const auto& [before, after, levels] = *clips;
    const auto frames = before.left.size();
    const auto fadeFrames = std::max(1.0f, static_cast<float>(rate * fadeSeconds));
    auto* left = output.getWritePointer(0);
    auto* right = output.getNumChannels() > 1 ? output.getWritePointer(1) : nullptr;
    for (int sample = 0; sample < output.getNumSamples() && cursor < frames; ++sample, ++cursor)
    {
        const auto balance = clipBlend.getNextValue();
        const auto remaining = static_cast<float>(frames - cursor - 1);
        const auto mix = monitorBlend.getNextValue() * std::min(remaining / fadeFrames, 1.0f);
        const auto a = std::lerp(before.left[cursor], after.left[cursor], balance);
        const auto b = std::lerp(before.right[cursor], after.right[cursor], balance);
        left[sample] = std::lerp(left[sample], right != nullptr ? a : 0.5f * (a + b), mix);
        if (right != nullptr)
            right[sample] = std::lerp(right[sample], b, mix);
    }
    if (cursor == frames)
    {
        side.reset();
        monitorBlend.setCurrentAndTargetValue(0.0f);
    }
    return true;
}
} // namespace cyfrin
