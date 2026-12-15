#pragma once

#include "features/analyzer/ToneReference.h"

namespace cyfrin
{
/// Scores an analyzed spectrum against the prepared reference using per-band spectral weights.
class SpectralComparison
{
public:
    SpectralComparison(const ToneReferenceProfile& reference, unsigned renderRate,
                       const ToneReferenceProfile* weightAnchor = nullptr);
    /// Compare the profile to the reference and return the weighted error in dB.
    double errorDb(const ToneReferenceProfile& profile) const;

private:
    /// Measure the energy in the profile's bands that overlap the weighted reference.
    double sharedEnergy(const ToneReferenceProfile& profile) const;

    using Bands = decltype(ToneReferenceProfile::bandEnergyFractions);
    Bands targetDb {}, weights {};
    std::size_t bandCount;
};
} // namespace cyfrin
