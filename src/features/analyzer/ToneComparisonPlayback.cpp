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

void ToneComparisonPlayback::clear(const ToneComparison* comparison)
{
    std::shared_ptr<const ToneComparison> discarded;
    const std::scoped_lock lock(control);
    if (!comparison || clips.get() != comparison)
        return;
    clips.swap(discarded);
    side.reset();
    cursor = 0;
    monitorBlend.setCurrentAndTargetValue(0.0f);
}

bool ToneComparisonPlayback::play(std::shared_ptr<const ToneComparison> comparison, ToneComparisonSide next)
{
    const std::scoped_lock lock(control);
    if (rate == 0 || !comparison || comparison->before.rate != rate || comparison->after.rate != rate)
        return false;
    const auto frames = comparison->before.left.size();
    if (frames == 0 || comparison->after.left.size() != frames
        || (!comparison->before.right.empty() && comparison->before.right.size() != frames)
        || (!comparison->after.right.empty() && comparison->after.right.size() != frames))
        return false;

    const auto blend = next == ToneComparisonSide::after ? 1.0f : 0.0f;
    if (clips != comparison)
    {
        clips.swap(comparison); // Release the previous pair after the control lock is released.
        side.reset();
    }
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

void ToneComparisonPlayback::stop(const ToneComparison* comparison)
{
    const std::scoped_lock lock(control);
    if (!comparison || clips.get() != comparison)
        return;
    side.reset();
    monitorBlend.setTargetValue(0.0f);
}

std::optional<ToneComparisonSide> ToneComparisonPlayback::playing(const ToneComparison* comparison) const
{
    const std::scoped_lock lock(control);
    return comparison && clips.get() == comparison ? side : std::nullopt;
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
    const auto& beforeRight = before.right.empty() ? before.left : before.right;
    const auto& afterRight = after.right.empty() ? after.left : after.right;
    for (int sample = 0; sample < output.getNumSamples() && cursor < frames; ++sample, ++cursor)
    {
        const auto balance = clipBlend.getNextValue();
        const auto remaining = static_cast<float>(frames - cursor - 1);
        // Fade back to the live signal before the last frame, even without a stop request.
        const auto mix = monitorBlend.getNextValue() * std::min(remaining / fadeFrames, 1.0f);
        const auto a = std::lerp(before.left[cursor], after.left[cursor], balance);
        const auto b = std::lerp(beforeRight[cursor], afterRight[cursor], balance);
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
