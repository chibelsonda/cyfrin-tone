#include "features/analyzer/ToneRigRanking.h"

#include "core/audio/OfflinePresetRender.h"
#include "core/dsp/DspPrimitives.h"
#include "features/analyzer/SpectralComparison.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>

namespace cyfrin
{
namespace
{
/// Refine spectral near ties using harmonic error only when the whole group has that measurement.
void refineNearTies(std::span<ToneRigCandidate> candidates)
{
    constexpr auto closeSpectralErrorDb = 0.15;
    while (!candidates.empty())
    {
        const auto end = std::ranges::upper_bound(candidates, candidates.front().spectralErrorDb + closeSpectralErrorDb,
                                                 {}, &ToneRigCandidate::spectralErrorDb);
        const auto close = candidates.first(static_cast<std::size_t>(end - candidates.begin()));
        if (close.size() > 1 && std::ranges::all_of(close, [](const ToneRigCandidate& candidate)
            { return candidate.harmonicErrorDb.has_value(); }))
            std::ranges::stable_sort(close, {}, [closeSpectralErrorDb](const auto& candidate)
            {
                return candidate.spectralErrorDb + std::min(closeSpectralErrorDb, 0.02 * *candidate.harmonicErrorDb);
            });
        candidates = candidates.subspan(close.size());
    }
}
} // namespace

Preset ToneRigCandidate::applyTo(Preset preset) const
{
    preset.values[index(Param::ampModel)] = static_cast<float>(index(amp));
    // Keep the source mic for amp-only candidates, as Studio does when the cabinet stays installed.
    if (preset.cabinet != cabinet)
        preset.microphone = CabinetMicrophone::factory;
    preset.cabinet = cabinet;
    return preset;
}

ToneRigRanking rankToneRigs(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                            const Preset& preset, const std::function<void(unsigned)>& onRender)
{
    const auto effectActive = [&](Effect effect, Param power)
    {
        return param(preset.values, power) >= 0.5f
            && (preset.chain.empty() || std::ranges::find(preset.chain, effect) != preset.chain.end());
    };
    if (param(preset.values, Param::bypass) >= 0.5f || param(preset.values, Param::mix) <= 0.0f
        || !effectActive(Effect::amp, Param::ampOn) || !effectActive(Effect::cabinet, Param::cabOn))
        throw std::runtime_error("Rig ranking requires a preset with an enabled amplifier and cabinet");
    if (index(preset.cabinet) >= cabinetModels.size())
        throw std::runtime_error("Rig ranking requires a modeled cabinet as the starting cabinet");

    return rankToneRigModels(reference, dry, passage, ampModelFor(param(preset.values, Param::ampModel)), preset.cabinet,
        [&preset](const Wave& audio, const ToneRigCandidate& candidate) { return renderOfflinePreset(audio, candidate.applyTo(preset)); },
        onRender);
}

ToneRigRanking rankToneRigModels(const ToneReferenceProfile& reference, const Wave& dry, DryPassage passage,
                                 AmpModel startingAmp, CabinetModel startingCabinet,
                                 const std::function<Wave(const Wave&, const ToneRigCandidate&)>& render,
                                 const std::function<void(unsigned)>& onRender)
{
    const auto prepared = prepareDryPassage(dry, passage);
    const SpectralComparison comparison(reference, dry.rate);
    ToneRigRanking result;
    result.candidates.reserve(ToneRigRanking::maxRenders);
    const auto evaluate = [&](AmpModel model, CabinetModel cabinet)
    {
        ++result.renders;
        if (onRender)
            onRender(result.renders);
        ToneRigCandidate candidate { model, cabinet };
        const auto audio = render(prepared.audio, candidate);
        try
        {
            const auto profile = prepared.analyzeRender(audio);
            candidate.spectralErrorDb = comparison.errorDb(profile);
            candidate.rmsDbfs = profile.rmsDbfs;
            if (profile.fullScaleFrames != 0 || !std::isfinite(candidate.spectralErrorDb))
                return;
            if (const auto match = HarmonicComparison::between(reference.harmonics, profile.harmonics))
                candidate.harmonicErrorDb = match->errorDb;
            result.candidates.push_back(candidate);
        }
        catch (const std::runtime_error&)
        {
            // Unmeasurable renders do not enter the ranking.
        }
    };

    evaluate(startingAmp, startingCabinet);
    if (!result.candidates.empty())
        result.startingErrorDb = result.candidates.front().spectralErrorDb;
    for (std::size_t i = 0; i < ampModelNames.size(); ++i)
        if (const auto model = static_cast<AmpModel>(i); model != startingAmp)
            evaluate(model, startingCabinet);

    if (result.candidates.empty())
        throw std::runtime_error("No amplifier produced a measurable, unclipped render with the starting cabinet");
    std::ranges::stable_sort(result.candidates, {}, &ToneRigCandidate::spectralErrorDb);
    const auto shortlisted = std::min<std::size_t>(result.candidates.size(), ToneRigRanking::shortlistedAmps);
    // Appending keeps the shortlisted amplifiers at the front until the final sort.
    for (std::size_t i = 0; i < shortlisted; ++i)
        for (const auto& cabinet : cabinetModels)
            if (cabinet.model != startingCabinet)
                evaluate(result.candidates[i].amp, cabinet.model);

    const auto bestCabinet = std::ranges::min_element(result.candidates, {}, &ToneRigCandidate::spectralErrorDb)->cabinet;
    if (bestCabinet != startingCabinet)
        for (std::size_t i = 0; i < ampModelNames.size(); ++i)
        {
            const auto model = static_cast<AmpModel>(i);
            const auto alreadyTested = std::ranges::any_of(std::span(result.candidates).first(shortlisted),
                [model](const auto& candidate) { return candidate.amp == model; });
            if (!alreadyTested)
                evaluate(model, bestCabinet);
        }

    std::ranges::stable_sort(result.candidates, {}, &ToneRigCandidate::spectralErrorDb);
    refineNearTies(result.candidates);
    return result;
}
} // namespace cyfrin
