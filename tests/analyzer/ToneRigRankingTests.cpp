#include "core/audio/OfflinePresetRender.h"
#include "features/analyzer/ToneRigRanking.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace
{
using namespace cyfrin;
constexpr DryPassage passage { 48000, 33600 };

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

/// Verify ranking order and how candidates carry the source cabinet and microphone into a render.
void checkRanking(const Wave& dry, const ToneReferenceProfile& reference, const Preset& preset)
{
    unsigned progress = 0;
    const auto result = rankToneRigs(reference, dry, passage, preset, [&](unsigned count)
    {
        expect(count == ++progress, "Rig ranking progress skipped a trial");
    });
    expect(progress == result.renders && progress == ToneRigRanking::maxRenders, "Unexpected rig render budget");
    expect(result.candidates.size() == result.renders, "A known playable rig was excluded or counted twice");
    expect(result.startingErrorDb && *result.startingErrorDb > 0.5, "The starting rig score was not recorded");

    const auto& best = result.candidates.front();
    expect(best.amp == AmpModel::crownline && best.cabinet == CabinetModel::bramble && best.spectralErrorDb < 0.001,
           "Ranking failed to find the known amp and cabinet combination");
    expect(best.rmsDbfs == reference.rmsDbfs, "Ranking reported the wrong render level");
    expect(best.harmonicErrorDb && *best.harmonicErrorDb < 0.001, "The matched rig had an incorrect overtone error");

    std::array<std::array<bool, cabinetModels.size()>, ampModelNames.size()> seen {};
    double highestPrecedingErrorDb = 0;
    bool overtonesBrokeTie = false;
    const ToneRigCandidate* previous = nullptr;
    for (const auto& candidate : result.candidates)
    {
        auto& previouslyScored = seen[index(candidate.amp)][index(candidate.cabinet)];
        expect(!previouslyScored, "Rig ranking scored the same pair twice");
        previouslyScored = true;
        expect(candidate.spectralErrorDb + 0.151 >= highestPrecedingErrorDb,
               "Overtone ranking changed the order of spectrally distinct rigs");
        if (previous != nullptr && previous->spectralErrorDb > candidate.spectralErrorDb
            && previous->harmonicErrorDb && candidate.harmonicErrorDb
            && *previous->harmonicErrorDb < *candidate.harmonicErrorDb)
            overtonesBrokeTie = true;
        previous = &candidate;
        highestPrecedingErrorDb = std::max(highestPrecedingErrorDb, candidate.spectralErrorDb);
    }
    expect(overtonesBrokeTie, "Harmonic evidence did not refine any close spectral match");
    expect(std::ranges::all_of(seen, [](const auto& cabinets) { return cabinets[index(CabinetModel::bramble)]; }),
           "The best alternate cabinet was not checked against every amplifier");

    const auto rankedPreset = best.applyTo(preset);
    auto expected = preset.values;
    expected[index(Param::ampModel)] = static_cast<float>(index(AmpModel::crownline));
    expect(rankedPreset.values == expected && rankedPreset.cabinet == CabinetModel::bramble
               && std::ranges::equal(rankedPreset.chain, preset.chain),
           "Applying the selected rig changed unrelated controls or routing");

    auto micPreset = preset;
    micPreset.microphone = CabinetMicrophone::coilD1;
    const ToneRigCandidate sameCabinet { best.amp, micPreset.cabinet };
    expect(sameCabinet.applyTo(micPreset).microphone == CabinetMicrophone::coilD1
               && best.applyTo(micPreset).microphone == CabinetMicrophone::factory,
           "Ranking failed to preserve the source microphone or reset it for a replacement cabinet");
}

void checkCancellation(const Wave& dry, const ToneReferenceProfile& reference, const Preset& preset)
{
    try
    {
        rankToneRigs(reference, dry, passage, preset, [](unsigned trial)
        {
            if (trial == 2)
                throw std::runtime_error("Canceled by caller");
        });
    }
    catch (const std::runtime_error& error)
    {
        expect(std::string_view(error.what()) == "Canceled by caller", "Rig ranking returned the wrong cancellation error");
        return;
    }
    throw std::runtime_error("Rig ranking swallowed cancellation");
}

void checkInactiveCabinet(const Wave& dry, const ToneReferenceProfile& reference, Preset preset)
{
    constexpr std::array ampOnly { Effect::amp };
    preset.chain = ampOnly;
    try
    {
        rankToneRigs(reference, dry, passage, preset,
                    [](unsigned) { throw std::runtime_error("Unexpected render"); });
    }
    catch (const std::runtime_error& error)
    {
        expect(std::string_view(error.what()).find("enabled amplifier and cabinet") != std::string_view::npos,
               "Rig ranking accepted a preset whose chain omits the cabinet");
        return;
    }
    throw std::runtime_error("Rig ranking accepted an inactive cabinet");
}
} // namespace

int main(int argc, char** argv)
{
    try
    {
        if (argc != 2)
            throw std::runtime_error("Pass the recorded dry guitar fixture");
        const auto dry = readWave(argv[1], 480000, 4u * 1024u * 1024u);
        expect(dry.rate == 48000 && dry.right.empty() && dry.left.size() >= 81600, "Unexpected ranking fixture format");
        const auto presets = studioPresets();
        const auto match = std::ranges::find_if(presets, [](const auto& preset)
        {
            return std::string_view(preset.id) == "vesper-clean";
        });
        expect(match != presets.end(), "Missing Vesper Clean preset");
        const auto& preset = *match;
        const auto target = ToneRigCandidate { AmpModel::crownline, CabinetModel::bramble }.applyTo(preset);
        auto excerpt = dry;
        excerpt.left.resize(passage.firstFrame + passage.frameCount);
        const auto reference = analyzeToneReferenceRange(renderOfflinePreset(std::move(excerpt), target), 1.0, 1.7);
        checkRanking(dry, reference, preset);
        checkCancellation(dry, reference, preset);
        checkInactiveCabinet(dry, reference, preset);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
