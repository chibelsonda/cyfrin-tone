#pragma once

#include <optional>

namespace cyfrin
{
struct ToneReferenceProfile;
struct Wave;

/// Candidate repeat timing and the level evidence used to support the estimate.
struct ToneDelayEstimate
{
    std::optional<double> leftMs, rightMs;
};

/// Compare the dry and reference passages for measurable repeat timing.
ToneDelayEstimate estimateToneDelay(const Wave& dry, const ToneReferenceProfile& dryPassage,
                                    const Wave& reference, const ToneReferenceProfile& referencePassage);
} // namespace cyfrin
