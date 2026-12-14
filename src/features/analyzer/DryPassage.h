#pragma once

#include "core/serialization/Wave.h"

namespace cyfrin
{
struct ToneReferenceProfile;

struct DryPassage
{
    std::size_t firstFrame;
    std::size_t frameCount;
};

struct PreparedDryPassage
{
    Wave audio;
    std::size_t preRollFrames;

    ToneReferenceProfile analyzeRender(const Wave& rendered) const;
};

PreparedDryPassage prepareDryPassage(const Wave& dry, DryPassage passage);
} // namespace cyfrin
