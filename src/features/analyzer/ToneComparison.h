#pragma once

#include "core/serialization/Wave.h"

namespace cyfrin
{
inline constexpr std::size_t toneComparisonTailSeconds = 4;

/// Level information for the original and adjusted clips after matching.
struct ToneComparisonLevels
{
    double beforeLufs, afterLufs;
};

/// Before and after audio clips with the gain matching results used in audition.
struct ToneComparison
{
    Wave before, after;
    ToneComparisonLevels levels {};
};

// Measure the phrase and reserve peak headroom across the complete clips, including their tails.
/// Normalize audition levels against each other over the supplied phrase length in sample frames.
ToneComparisonLevels matchToneComparisonLevel(Wave& before, Wave& after, std::size_t phraseFrames);
} // namespace cyfrin
