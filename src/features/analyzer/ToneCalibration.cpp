#include "features/analyzer/ToneCalibration.h"

#include "core/audio/OfflinePresetRender.h"
#include "core/dsp/DspPrimitives.h"
#include "features/analyzer/SpectralComparison.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace cyfrin
{
namespace
{
constexpr auto toneControls = std::span(toneCalibrationControls).first<3>();
constexpr std::array toneStepsDb { 3.0f, 1.0f };
static_assert(2 + 2 * toneControls.size() * toneStepsDb.size() == ToneCalibration::maxRenders);
constexpr auto spectralImprovementDb = 0.02;
constexpr auto outputSpectralToleranceDb = 0.1;

struct Trial
{
    Values values;
    ToneReferenceProfile profile;
    double errorDb;
};

float controlValue(Param parameter, double value)
{
    const auto& definition = parameters[index(parameter)];
    const auto minimum = static_cast<double>(definition.minimum);
    const auto maximum = static_cast<double>(definition.maximum);
    const auto clamped = std::clamp(value, minimum, maximum);
    const auto snapped = minimum + std::round((clamped - minimum) / definition.step) * definition.step;
    return static_cast<float>(std::clamp(snapped, minimum, maximum));
}
} // namespace

ToneCalibration calibrateRigFromReference(const ToneReferenceProfile& reference, const Wave& dry,
                                           DryPassage passage, const Values& initial, bool adjustAmpTone,
                                           const std::function<Wave(const Wave&, const Values&)>& renderRig,
                                           const std::function<void(unsigned)>& onRender)
{
    const auto prepared = prepareDryPassage(dry, passage);
    if (!std::isfinite(reference.rmsDbfs))
        throw std::runtime_error("Reference level is invalid");

    unsigned renders = 0;
    const auto render = [&](const Values& candidate)
    {
        ++renders;
        if (onRender)
            onRender(renders);
        return renderRig(prepared.audio, candidate);
    };
    const auto baseline = prepared.analyzeRender(render(initial));
    const SpectralComparison comparison(reference, baseline.sampleRate, &baseline);
    const auto baselineError = comparison.errorDb(baseline);
    Trial best { initial, baseline, baselineError };

    const auto evaluate = [&](Values candidate, Param control, float value) -> std::optional<Trial>
    {
        auto& setting = candidate[index(control)];
        if (std::abs(value - setting) < 0.001f)
            return std::nullopt;
        setting = value;
        const auto audio = render(candidate);
        try
        {
            const auto profile = prepared.analyzeRender(audio);
            if (profile.fullScaleFrames == 0)
                return Trial { candidate, profile, comparison.errorDb(profile) };
        }
        catch (const std::runtime_error&)
        {
            // Extreme settings can make a trial silent. Keep the most recent playable render.
        }
        return std::nullopt;
    };

    const auto wetActive = param(initial, Param::bypass) < 0.5f && param(initial, Param::mix) > 0.0f;
    if (wetActive && adjustAmpTone)
        for (const auto stepDb : toneStepsDb)
            for (const auto control : toneControls)
            {
                if (best.errorDb <= spectralImprovementDb)
                    break;
                const auto starting = best.values;
                const auto value = param(starting, control);
                for (const auto direction : { -1.0f, 1.0f })
                    if (const auto trial = evaluate(starting, control, controlValue(control, value + direction * stepDb));
                        trial && trial->errorDb + spectralImprovementDb < best.errorDb)
                        best = *trial;
            }

    const auto levelDifference = reference.rmsDbfs - best.profile.rmsDbfs;
    if (wetActive && std::abs(levelDifference) >= 0.1)
    {
        const auto headroom = -0.2 - best.profile.peakDbfs;
        const auto adjustment = std::max(-12.0, std::min({ levelDifference, headroom, 12.0 }));
        const auto output = controlValue(Param::output, param(best.values, Param::output) + adjustment);
        if (const auto trial = evaluate(best.values, Param::output, output);
            trial && trial->errorDb <= best.errorDb + outputSpectralToleranceDb
            && std::abs(reference.rmsDbfs - trial->profile.rmsDbfs) < std::abs(levelDifference))
            best = *trial;
    }

    return { best.values, baseline, best.profile, baselineError, best.errorDb, renders };
}

ToneCalibration calibratePresetFromReference(const ToneReferenceProfile& reference, const Wave& dry,
                                             DryPassage passage, const Preset& preset,
                                             const std::function<void(unsigned)>& onRender)
{
    const auto ampActive = param(preset.values, Param::ampOn) >= 0.5f
        && (preset.chain.empty() || std::ranges::find(preset.chain, Effect::amp) != preset.chain.end());
    return calibrateRigFromReference(reference, dry, passage, preset.values, ampActive,
        [&preset](const Wave& audio, const Values& values)
        {
            auto candidate = preset;
            candidate.values = values;
            return renderOfflinePreset(audio, candidate);
        }, onRender);
}
} // namespace cyfrin
