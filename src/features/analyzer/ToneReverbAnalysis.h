#pragma once

#include <optional>

namespace cyfrin
{
struct ToneReferenceProfile;
struct Wave;

/// Estimate reference tail decay in seconds when the selected dry and reference passages provide usable evidence.
std::optional<double> estimateReverbDecaySeconds(const Wave& dry, const ToneReferenceProfile& dryPassage,
                                                 const Wave& reference, const ToneReferenceProfile& referencePassage);
} // namespace cyfrin
