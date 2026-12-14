#include "features/analyzer/SpectralComparison.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace cyfrin
{
namespace
{
constexpr auto minimumEnergy = 0.001;

double bandDb(double fraction) { return 10.0 * std::log10(std::max(minimumEnergy, fraction)); }
} // namespace

SpectralComparison::SpectralComparison(const ToneReferenceProfile& reference, unsigned renderRate,
                                       const ToneReferenceProfile* weightAnchor)
    : bandCount(std::min(reference.sampleRate, renderRate) >= 40000 ? targetDb.size() : targetDb.size() - 1)
{
    const auto& anchor = weightAnchor == nullptr ? reference : *weightAnchor;
    const auto referenceEnergy = sharedEnergy(reference);
    const auto anchorEnergy = sharedEnergy(anchor);
    if (referenceEnergy < minimumEnergy || anchorEnergy < minimumEnergy)
        throw std::runtime_error("Reference and preset need measurable energy in the same frequency bands");

    // Keep the scoring weights fixed across candidates.
    for (std::size_t i = 0; i < bandCount; ++i)
    {
        const auto target = reference.bandEnergyFractions[i] / referenceEnergy;
        const auto initial = anchor.bandEnergyFractions[i] / anchorEnergy;
        targetDb[i] = bandDb(target);
        weights[i] = 0.5 * (target + initial);
    }
}

double SpectralComparison::errorDb(const ToneReferenceProfile& profile) const
{
    const auto energy = sharedEnergy(profile);
    if (energy < minimumEnergy)
        return std::numeric_limits<double>::infinity();
    double squaredError = 0;
    for (std::size_t i = 0; i < bandCount; ++i)
    {
        const auto error = bandDb(profile.bandEnergyFractions[i] / energy) - targetDb[i];
        squaredError += weights[i] * error * error;
    }
    return std::sqrt(squaredError);
}

double SpectralComparison::sharedEnergy(const ToneReferenceProfile& profile) const
{
    const auto& fractions = profile.bandEnergyFractions;
    return std::accumulate(fractions.begin(), fractions.begin() + static_cast<std::ptrdiff_t>(bandCount), 0.0);
}
} // namespace cyfrin
