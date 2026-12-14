#include "features/analyzer/DryPassage.h"

#include "core/audio/Engine.h"
#include "features/analyzer/ToneReference.h"

#include <algorithm>
#include <stdexcept>

namespace cyfrin
{
ToneReferenceProfile PreparedDryPassage::analyzeRender(const Wave& rendered) const
{
    return analyzeToneReferenceRange(rendered, static_cast<double>(preRollFrames) / audio.rate,
                                     static_cast<double>(audio.left.size()) / audio.rate);
}

PreparedDryPassage prepareDryPassage(const Wave& dry, DryPassage passage)
{
    if (dry.rate < Engine::minimumSampleRate || dry.rate > Engine::maximumSampleRate
        || (!dry.right.empty() && dry.right.size() != dry.left.size()) || passage.firstFrame > dry.left.size()
        || passage.frameCount == 0 || passage.frameCount > dry.left.size() - passage.firstFrame
        || passage.frameCount > ToneReferenceProfile::maxDurationSeconds * static_cast<std::size_t>(dry.rate))
        throw std::runtime_error("Select a valid dry guitar passage of up to 60 seconds");

    constexpr std::size_t preRollSeconds = 4;
    const auto preRoll = std::min(passage.firstFrame, preRollSeconds * dry.rate);
    const auto first = static_cast<std::ptrdiff_t>(passage.firstFrame - preRoll);
    const auto last = static_cast<std::ptrdiff_t>(passage.firstFrame + passage.frameCount);
    PreparedDryPassage result { { dry.rate, { dry.left.begin() + first, dry.left.begin() + last }, {} }, preRoll };
    if (!dry.right.empty())
        result.audio.right.assign(dry.right.begin() + first, dry.right.begin() + last);
    return result;
}
} // namespace cyfrin
