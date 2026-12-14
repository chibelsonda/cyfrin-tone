#include "core/audio/OfflinePresetRender.h"
#include "core/serialization/Wave.h"
#include "features/analyzer/ToneCalibration.h"
#include "features/presets/MelodicLeadPreset.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace
{
using namespace cyfrin;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void checkCalibration(const Wave& dry)
{
    constexpr auto start = 1.0, end = 3.5;
    const DryPassage passage { 48000, 120000 };
    const auto initial = melodicLeadPreset();
    auto target = initial;
    target.values[index(Param::ampBass)] = 3.0f;
    target.values[index(Param::ampMiddle)] = -0.5f;
    target.values[index(Param::ampTreble)] = 2.0f;
    target.values[index(Param::output)] = -7.0f;
    const auto reference = analyzeToneReferenceRange(renderOfflinePreset(dry, target), start, end);

    unsigned progress = 0;
    const auto result = calibratePresetFromReference(reference, dry, passage, initial, [&](unsigned count)
    {
        expect(count == ++progress, "Render progress was out of order");
    });
    expect(result.renders == progress && progress <= ToneCalibration::maxRenders, "Calibration exceeded the render budget");
    expect(result.afterSpectralErrorDb < result.beforeSpectralErrorDb * 0.8, "Calibration did not reduce spectral error");
    expect(std::abs(result.after.rmsDbfs - reference.rmsDbfs) < 0.2, "Calibration did not recover the reference level");
    expect(result.after.fullScaleFrames == 0, "Calibration introduced clipping");
    expect(bounded(result.values) == result.values, "Calibration suggested an invalid parameter value");

    for (std::size_t i = 0; i < result.values.size(); ++i)
    {
        const auto control = static_cast<Param>(i);
        const auto allowed = control == Param::ampBass || control == Param::ampMiddle || control == Param::ampTreble
            || control == Param::output;
        expect(allowed || result.values[i] == initial.values[i], "An unrelated preset parameter changed");
    }

    auto applied = initial;
    applied.values = result.values;
    const auto verification = analyzeToneReferenceRange(renderOfflinePreset(dry, applied), start, end);
    expect(std::abs(verification.rmsDbfs - result.after.rmsDbfs) < 1.0e-6
           && std::abs(verification.centroidHz - result.after.centroidHz) < 1.0e-6,
           "Rendering the suggested settings did not reproduce the measured result");
}

void checkNoChangeAndCancel(const Wave& dry)
{
    const auto preset = melodicLeadPreset();
    const auto reference = analyzeToneReferenceRange(renderOfflinePreset(dry, preset), 1, 2);
    const DryPassage passage { 48000, 48000 };
    const auto unchanged = calibratePresetFromReference(reference, dry, passage, preset);
    expect(unchanged.renders == 1 && unchanged.values == preset.values, "Calibration changed an already matched preset");

    auto changed = preset;
    changed.values[index(Param::ampTreble)] += 3.0f;
    const auto other = analyzeToneReferenceRange(renderOfflinePreset(dry, changed), 1, 2);
    try
    {
        calibratePresetFromReference(other, dry, passage, preset, [](unsigned trial)
        {
            if (trial == 2)
                throw std::runtime_error("Canceled by caller");
        });
    }
    catch (const std::runtime_error& error)
    {
        expect(std::string_view(error.what()) == "Canceled by caller", "Calibration returned the wrong cancellation error");
        return;
    }
    throw std::runtime_error("Calibration swallowed cancellation");
}
} // namespace

int main(int argc, char** argv)
{
    try
    {
        if (argc != 2)
            throw std::runtime_error("Pass the recorded dry guitar fixture");
        const auto dry = readWave(argv[1], 480000, 4u * 1024u * 1024u);
        expect(dry.rate == 48000 && dry.left.size() >= 168000, "Unexpected calibration fixture format");
        checkCalibration(dry);
        checkNoChangeAndCancel(dry);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
