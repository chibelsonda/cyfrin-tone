#pragma once

#include "features/amplifiers/AmpModel.h"
#include "features/analyzer/DryPassage.h"
#include "features/analyzer/ToneReference.h"

#include <functional>
#include <optional>
#include <vector>

namespace cyfrin
{
/// One amp and cabinet candidate with its comparison measurements.
struct ToneRigCandidate
{
    AmpModel amp;
    CabinetModel cabinet;
    double spectralErrorDb = 0, rmsDbfs = 0;
    std::optional<double> harmonicErrorDb {};

    /// Apply the candidate to a copy of the preset, using the factory mic when the cabinet changes.
    Preset applyTo(Preset preset) const;
};

/// Ranked candidates and measurements from the offline model search.
struct ToneRigRanking
{
    static constexpr unsigned shortlistedAmps = 3;
    static constexpr unsigned maxRenders = ampModelNames.size() + shortlistedAmps * (cabinetModels.size() - 1)
        + (ampModelNames.size() - shortlistedAmps);

    std::vector<ToneRigCandidate> candidates;
    std::optional<double> startingErrorDb;
    unsigned renders = 0;
};

/// Rank model variants using a portable preset and the analyzed reference.
ToneRigRanking rankToneRigs(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                            const Preset& preset, const std::function<void(unsigned)>& onRender = {});
/// Evaluate alternate amp and cabinet models while preserving other model-independent controls.
ToneRigRanking rankToneRigModels(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                                 AmpModel startingAmp, CabinetModel startingCabinet,
                                 const std::function<Wave(const Wave&, const ToneRigCandidate&)>& render,
                                 const std::function<void(unsigned)>& onRender = {});
} // namespace cyfrin
