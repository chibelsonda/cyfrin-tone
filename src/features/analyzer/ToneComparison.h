#pragma once

#include "core/serialization/Wave.h"

namespace cyfrin
{
inline constexpr std::size_t toneComparisonTailSeconds = 4;

struct ToneComparisonLevels
{
    double beforeLufs, afterLufs;
};

struct ToneComparison
{
    Wave before, after;
    ToneComparisonLevels levels {};
};

// Measure the phrase and reserve peak headroom across the complete clips, including their tails.
ToneComparisonLevels matchToneComparisonLevel(Wave& before, Wave& after, std::size_t phraseFrames);
} // namespace cyfrin
