#include "apps/plugin/Processor.h"
#include "core/audio/OfflinePresetRender.h"
#include "features/analyzer/StudioToneCalibration.h"
#include "features/recorder/TakeReamp.h"

#include <cmath>
#include <stdexcept>
#include <string_view>

namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}
} // namespace

void runStudioToneRankingTests(const cyfrin::Wave& dry)
{
    using namespace cyfrin;
    constexpr std::size_t vesperClean = 1;
    const auto studioPreset = studioPresets()[vesperClean];
    const ToneRigCandidate target { AmpModel::crownline, CabinetModel::bramble };
    constexpr double length = 0.7;
    const DryPassage passage { dry.rate, static_cast<std::size_t>(std::lround(length * dry.rate)) };
    auto excerpt = dry;
    excerpt.left.resize(passage.firstFrame + passage.frameCount);
    const auto reference = analyzeToneReferenceRange(renderOfflinePreset(std::move(excerpt), target.applyTo(studioPreset)), 1, 1 + length);

    auto processor = std::make_unique<Processor>();
    expect(processor->selectFactoryPreset(vesperClean), "Could not start with Vesper Clean");
    processor->prepareToPlay(dry.rate, 128);
    const auto starting = processor->snapshotReampRig();

    std::stop_source stop;
    try
    {
        rankStudioRigs(reference, dry, passage, starting, stop.get_token(), [&](unsigned trial)
        {
            if (trial == 2)
                stop.request_stop();
        });
        expect(false, "Studio rig ranking ignored cancellation");
    }
    catch (const std::runtime_error& error)
    {
        expect(stop.stop_requested() && std::string_view(error.what()) == "Calibration canceled.", "Ranking returned the wrong cancellation result");
    }

    auto custom = starting;
    custom.primaryCabinetCustom = true;
    try
    {
        rankStudioRigs(reference, dry, passage, custom);
        expect(false, "Ranking accepted a custom primary cabinet");
    }
    catch (const std::runtime_error& error)
    {
        expect(std::string_view(error.what()).find("modeled cabinet") != std::string_view::npos,
               "Ranking returned an unexpected eligibility error");
    }

    const auto ranking = rankStudioRigs(reference, dry, passage, starting);
    expect(ranking.startingErrorDb && *ranking.startingErrorDb > 0.5 && !ranking.candidates.empty(),
           "Studio ranking did not score the current rig or any alternatives");
    const auto& best = ranking.candidates.front();
    expect(best.amp == target.amp && best.cabinet == target.cabinet && best.spectralErrorDb < 0.001,
           "Studio ranking did not find the known reference pair");
    const auto comparison = renderRankedStudioComparison(dry, passage, starting, best, dry.rate);
    expect(comparison.before.left != comparison.after.left
           && std::abs(comparison.levels.beforeLufs - comparison.levels.afterLufs) < 0.05,
           "The two selected rigs were not rendered and loudness matched");
    expect(starting.sameSettingsAs(processor->snapshotReampRig()), "Ranking or auditioning edited the live rig");

    auto edited = starting.primary;
    edited[index(Param::ampPresence)] += 1.0f;
    processor->setValues(edited);
    expect(!processor->applyRankedToneRig(starting, best) && processor->ampModel(Slot::amp) == AmpModel::vesper,
           "Applying a stale rank changed the live amp");
    processor->setValues(starting.primary);
    expect(processor->applyRankedToneRig(starting, best), "The reviewed pair could not be applied");
    const auto final = processor->snapshotReampRig();
    auto expected = starting.primary;
    expected[index(Param::ampModel)] = static_cast<float>(index(best.amp));
    expect(final.primary == expected && final.primaryCabinet == CabinetVoicing { best.cabinet }
           && final.playback.chain == starting.playback.chain && final.duplicates == starting.duplicates,
           "Applying the ranked pair changed other rig settings or used a different cabinet");
}
