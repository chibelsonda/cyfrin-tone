#pragma once

#include <optional>

namespace cyfrin
{
struct ToneReferenceProfile;
struct Wave;

struct ToneDelayEstimate
{
    std::optional<double> leftMs, rightMs;
};

ToneDelayEstimate estimateToneDelay(const Wave& dry, const ToneReferenceProfile& dryPassage,
                                    const Wave& reference, const ToneReferenceProfile& referencePassage);
} // namespace cyfrin
