#pragma once

#include <optional>

namespace cyfrin
{
struct ToneReferenceProfile;
struct Wave;

std::optional<double> estimateReverbDecaySeconds(const Wave& dry, const ToneReferenceProfile& dryPassage,
                                                 const Wave& reference, const ToneReferenceProfile& referencePassage);
} // namespace cyfrin
