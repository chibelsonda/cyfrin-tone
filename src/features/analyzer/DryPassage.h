#pragma once

#include "core/serialization/Wave.h"

namespace cyfrin
{
struct ToneReferenceProfile;

/// Time selection in seconds within a dry reference recording.
struct DryPassage
{
    std::size_t firstFrame;
    std::size_t frameCount;
};

/// Trimmed dry source with analysis context shared across offline calibration renders.
struct PreparedDryPassage
{
    Wave audio;
    std::size_t preRollFrames;

    /// Analyze the rendered clip over the prepared passage's matching interval.
    ToneReferenceProfile analyzeRender(const Wave& rendered) const;
};

/// Validate the selected range and prepare the audio used by offline tone analysis.
PreparedDryPassage prepareDryPassage(const Wave& dry, DryPassage passage);
} // namespace cyfrin
