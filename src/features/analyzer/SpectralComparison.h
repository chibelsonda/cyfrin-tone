#pragma once

#include "features/analyzer/ToneReference.h"

namespace cyfrin
{
class SpectralComparison
{
public:
    SpectralComparison(const ToneReferenceProfile& reference, unsigned renderRate,
                       const ToneReferenceProfile* weightAnchor = nullptr);
    double errorDb(const ToneReferenceProfile& profile) const;

private:
    double sharedEnergy(const ToneReferenceProfile& profile) const;

    using Bands = decltype(ToneReferenceProfile::bandEnergyFractions);
    Bands targetDb {}, weights {};
    std::size_t bandCount;
};
} // namespace cyfrin
