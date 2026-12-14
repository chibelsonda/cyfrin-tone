#include "ToneReferenceCommand.h"
#include "ToneCalibrationReport.h"
#include "ToneComparisonExport.h"

#include "core/serialization/Wave.h"
#include "features/analyzer/ToneCalibration.h"
#include "features/analyzer/ToneDelayAnalysis.h"
#include "features/analyzer/ToneReference.h"
#include "features/analyzer/ToneReverbAnalysis.h"
#include "features/analyzer/ToneRigRanking.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace
{
struct TimeRange
{
    double start, end;
};

double parseSeconds(std::string_view text)
{
    double seconds = 0;
    const auto* end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, seconds);
    if (result.ec != std::errc {} || result.ptr != end || !std::isfinite(seconds) || seconds < 0)
        throw std::runtime_error("Use nonnegative seconds for --range START END");
    return seconds;
}

TimeRange parseRange(std::span<char*> values)
{
    return { parseSeconds(values[0]), parseSeconds(values[1]) };
}

cyfrin::ToneReferenceProfile profileFor(const cyfrin::Wave& audio, std::optional<TimeRange> range)
{
    return range ? cyfrin::analyzeToneReferenceRange(audio, range->start, range->end)
                 : cyfrin::analyzeToneReference(audio);
}

void printProfile(const cyfrin::ToneReferenceProfile& profile)
{
    std::cout << "Reference " << (profile.stereo ? "stereo" : "mono") << " WAV at " << profile.sampleRate << " Hz\n"
              << std::fixed << std::setprecision(3)
              << "Range " << static_cast<double>(profile.firstFrame) / profile.sampleRate << " to "
              << static_cast<double>(profile.firstFrame + profile.frameCount) / profile.sampleRate
              << " s (" << profile.frameCount << " frames)\n"
              << std::setprecision(1)
              << "Peak " << profile.peakDbfs << " dBFS | RMS " << profile.rmsDbfs << " dBFS\n"
              << "Crest factor " << profile.crestDb << " dB | Active RMS spread " << profile.dynamicSpreadDb << " dB\n"
              << "Frames at or above full scale " << profile.fullScaleFrames << '\n';
    if (profile.stereo)
        std::cout << std::setprecision(2) << "Stereo correlation " << profile.stereoCorrelation
                  << std::setprecision(1) << " | Side energy " << profile.sideEnergyFraction * 100.0 << "%\n";

    std::cout << "Spectral centroid " << profile.centroidHz << " Hz | Strongest frequency " << profile.strongestHz << " Hz\n"
              << "Energy share by frequency band\n";
    for (std::size_t i = 0; i < profile.bandEnergyFractions.size(); ++i)
    {
        const auto low = cyfrin::ToneReferenceProfile::bandEdgesHz[i];
        const auto high = std::min(cyfrin::ToneReferenceProfile::bandEdgesHz[i + 1], static_cast<int>(profile.sampleRate / 2));
        std::cout << "  " << low << '-' << high << " Hz  " << profile.bandEnergyFractions[i] * 100.0 << "%\n";
    }
    const auto& harmonics = profile.harmonics;
    std::cout << "Pitched windows " << harmonics.pitchedWindows() << " of " << harmonics.analyzedWindows() << '\n';
    if (const auto levels = harmonics.levels())
        std::cout << "Overtones relative to fundamental  Even " << levels->evenDb
                  << " dB | Odd " << levels->oddDb << " dB\n";
    else
        std::cout << "Overtone levels unavailable for this passage\n";
}

cyfrin::Preset chooseRankedRig(const cyfrin::ToneReferenceProfile& reference, const cyfrin::Wave& dry,
                             cyfrin::DryPassage passage, const cyfrin::Preset& preset)
{
    using namespace cyfrin;
    const auto ranking = rankToneRigs(reference, dry, passage, preset, [](unsigned trial)
    {
        std::cerr << "Ranking rig " << trial << " of up to " << ToneRigRanking::maxRenders << '\n';
    });

    std::cout << std::fixed << std::setprecision(2)
              << "Rig ranking (" << ranking.candidates.size() << " usable of " << ranking.renders << " renders)\n";
    if (ranking.startingErrorDb)
        std::cout << "Starting rig spectral error " << *ranking.startingErrorDb << " dB\n";
    else
        std::cout << "Starting rig was excluded from the ranking\n";
    for (std::size_t i = 0; i < std::min<std::size_t>(5, ranking.candidates.size()); ++i)
    {
        const auto& entry = ranking.candidates[i];
        std::cout << "  " << i + 1 << ". " << ampModelNames[index(entry.amp)] << " / "
                  << cabinetModels[index(entry.cabinet)].name << " | Spectral error " << entry.spectralErrorDb
                  << " dB | RMS " << entry.rmsDbfs << " dBFS";
        if (entry.harmonicErrorDb)
            std::cout << " | Overtone error " << *entry.harmonicErrorDb << " dB";
        std::cout << '\n';
    }
    const auto& winner = ranking.candidates.front();
    std::cout << "Calibrating " << ampModelNames[index(winner.amp)] << " / "
              << cabinetModels[index(winner.cabinet)].name << '\n';
    return winner.applyTo(preset);
}

} // namespace

void analyzeReferenceCommand(std::span<char*> arguments)
{
    const auto hasRange = arguments.size() == 4 && std::string_view(arguments[1]) == "--range";
    if (arguments.size() != 1 && !hasRange)
        throw std::runtime_error("Use --analyze-reference FILE.wav [--range START END]");

    const auto range = hasRange ? std::optional(parseRange(arguments.subspan(2))) : std::nullopt;
    printProfile(profileFor(cyfrin::readToneReferenceWave(arguments[0]), range));
}

void calibrateToneCommand(const cyfrin::Preset& preset, const char* referenceFile, const char* dryFile,
                          std::span<char*> options)
{
    constexpr auto usage =
        "Use --calibrate REFERENCE.wav DRY.wav PRESET [--range START END] [--di-range START END] "
        "[--rank-rigs] [--ab-dir DIRECTORY]";
    std::optional<TimeRange> referenceRange, dryRange;
    std::optional<std::filesystem::path> comparisonDirectory;
    bool rankRigs = false;
    while (!options.empty())
    {
        const auto name = std::string_view(options.front());
        if (name == "--rank-rigs")
        {
            if (rankRigs)
                throw std::runtime_error(usage);
            rankRigs = true;
            options = options.subspan(1);
            continue;
        }
        if (name == "--ab-dir")
        {
            if (comparisonDirectory || options.size() < 2 || std::string_view(options[1]).empty()
                || std::string_view(options[1]).starts_with("--"))
                throw std::runtime_error(usage);
            comparisonDirectory.emplace(options[1]);
            options = options.subspan(2);
            continue;
        }
        auto* range = name == "--range" ? &referenceRange : name == "--di-range" ? &dryRange : nullptr;
        if (range == nullptr || range->has_value() || options.size() < 3)
            throw std::runtime_error(usage);
        *range = parseRange(options.subspan(1, 2));
        options = options.subspan(3);
    }

    if (comparisonDirectory && std::filesystem::exists(*comparisonDirectory))
        throw std::runtime_error("Choose a new directory for the A/B comparison");

    const auto dry = cyfrin::readToneReferenceWave(dryFile);
    const auto passage = profileFor(dry, dryRange);
    const auto [reference, effects] = [&]
    {
        const auto audio = cyfrin::readToneReferenceWave(referenceFile);
        auto profile = profileFor(audio, referenceRange);
        ReferenceEffectEstimates measured { cyfrin::estimateToneDelay(dry, passage, audio, profile), std::nullopt };
        if (!measured.delay.leftMs && !measured.delay.rightMs)
            measured.reverbDecaySeconds = cyfrin::estimateReverbDecaySeconds(dry, passage, audio, profile);
        return std::pair { std::move(profile), measured };
    }();
    const cyfrin::DryPassage selected { passage.firstFrame, passage.frameCount };
    auto calibrated = rankRigs ? chooseRankedRig(reference, dry, selected, preset) : preset;
    const auto calibration = cyfrin::calibratePresetFromReference(reference, dry, selected,
        calibrated, [](unsigned trial)
        {
            std::cerr << "Rendering trial " << trial << " of up to " << cyfrin::ToneCalibration::maxRenders << '\n';
        });
    calibrated.values = calibration.values;

    printToneCalibrationReport(preset, calibrated, reference, passage, calibration, effects);

    if (comparisonDirectory)
    {
        std::cerr << "Rendering A/B clips\n";
        const auto levels = exportToneComparison(*comparisonDirectory, dry, selected, preset, calibrated);
        std::cout << std::setprecision(2) << "A/B comparison written to " << *comparisonDirectory << '\n'
                  << "Phrase loudness  A " << levels.beforeLufs << " LUFS | B " << levels.afterLufs << " LUFS\n";
    }
}
