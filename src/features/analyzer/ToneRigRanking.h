#pragma once

#include "features/amplifiers/AmpModel.h"
#include "features/analyzer/DryPassage.h"
#include "features/analyzer/ToneReference.h"

#include <functional>
#include <optional>
#include <vector>

namespace cyfrin
{
struct ToneRigCandidate
{
    AmpModel amp;
    CabinetModel cabinet;
    double spectralErrorDb = 0, rmsDbfs = 0;
    std::optional<double> harmonicErrorDb {};

    Preset applyTo(Preset preset) const;
};

struct ToneRigRanking
{
    static constexpr unsigned shortlistedAmps = 3;
    static constexpr unsigned maxRenders = ampModelNames.size() + shortlistedAmps * (cabinetModels.size() - 1)
        + (ampModelNames.size() - shortlistedAmps);

    std::vector<ToneRigCandidate> candidates;
    std::optional<double> startingErrorDb;
    unsigned renders = 0;
};

ToneRigRanking rankToneRigs(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                            const Preset& preset, const std::function<void(unsigned)>& onRender = {});
ToneRigRanking rankToneRigModels(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                                 AmpModel startingAmp, CabinetModel startingCabinet,
                                 const std::function<Wave(const Wave&, const ToneRigCandidate&)>& render,
                                 const std::function<void(unsigned)>& onRender = {});
} // namespace cyfrin
