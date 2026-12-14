#include "ToneCalibrationReport.h"

#include "features/amplifiers/AmpModel.h"
#include "features/analyzer/ToneCalibration.h"

#include <iomanip>
#include <iostream>
#include <string_view>

namespace
{
void printRange(std::string_view label, const cyfrin::ToneReferenceProfile& profile)
{
    std::cout << label << ' ' << static_cast<double>(profile.firstFrame) / profile.sampleRate << " to "
              << static_cast<double>(profile.firstFrame + profile.frameCount) / profile.sampleRate << " s\n";
}

void printDelayEstimate(const cyfrin::ToneDelayEstimate& estimate, bool stereo)
{
    if (!estimate.leftMs && !estimate.rightMs)
    {
        std::cout << "No reliable reference delay estimate\n";
        return;
    }
    const auto printChannel = [](std::string_view label, std::optional<double> milliseconds)
    {
        if (milliseconds)
            std::cout << label << *milliseconds << " ms";
        else
            std::cout << label << "unresolved";
    };
    std::cout << "Reference delay estimate (strongest repeat) " << std::setprecision(1);
    printChannel(stereo ? "L " : "", estimate.leftMs);
    if (stereo)
        printChannel(" | R ", estimate.rightMs);
    std::cout << '\n' << std::setprecision(2);
}

void printSettings(const cyfrin::Preset& before, const cyfrin::Preset& after)
{
    using namespace cyfrin;
    if (before.values == after.values && before.cabinet == after.cabinet)
    {
        std::cout << "The base settings gave the closest accepted render.\n";
        return;
    }

    const auto amp = index(Param::ampModel);
    std::cout << "Editable settings\n" << std::setprecision(1);
    if (before.values[amp] != after.values[amp])
        std::cout << "  Amp  " << ampModelNames[index(ampModelFor(before.values[amp]))] << " to "
                  << ampModelNames[index(ampModelFor(after.values[amp]))] << '\n';
    if (before.cabinet != after.cabinet)
        std::cout << "  Cabinet  " << cabinetModels[index(before.cabinet)].name << " to "
                  << cabinetModels[index(after.cabinet)].name << '\n';
    for (std::size_t i = 0; i < after.values.size(); ++i)
        if (i != amp && before.values[i] != after.values[i])
            std::cout << "  " << parameters[i].name << "  " << before.values[i] << " to " << after.values[i] << " dB\n";

    std::cout << "Offline render overrides\n ";
    if (before.cabinet != after.cabinet)
        std::cout << " --cabinet " << cabinetModels[index(after.cabinet)].id;
    for (std::size_t i = 0; i < after.values.size(); ++i)
        if (before.values[i] != after.values[i])
            std::cout << " --set " << parameters[i].id << '=' << after.values[i];
    std::cout << '\n';
}
} // namespace

void printToneCalibrationReport(const cyfrin::Preset& base, const cyfrin::Preset& calibrated,
                                const cyfrin::ToneReferenceProfile& reference, const cyfrin::ToneReferenceProfile& dry,
                                const cyfrin::ToneCalibration& calibration, const ReferenceEffectEstimates& effects)
{
    std::cout << "Base rig " << base.name << " (" << base.id << ")\n" << std::fixed << std::setprecision(3);
    printRange("Reference passage", reference);
    printRange("Dry guitar passage", dry);
    std::cout << std::setprecision(2)
              << "Spectral error " << calibration.beforeSpectralErrorDb << " to " << calibration.afterSpectralErrorDb << " dB\n"
              << "Rendered RMS " << calibration.before.rmsDbfs << " to " << calibration.after.rmsDbfs
              << " dBFS | Reference " << reference.rmsDbfs << " dBFS\n"
              << "Full-scale frames " << calibration.before.fullScaleFrames << " to " << calibration.after.fullScaleFrames << '\n';
    printDelayEstimate(effects.delay, reference.stereo);
    if (effects.reverbDecaySeconds)
        std::cout << "Reference reverb decay estimate " << *effects.reverbDecaySeconds << " s (60 dB extrapolated)\n";
    else if (effects.delay.leftMs || effects.delay.rightMs)
        std::cout << "Reference reverb decay unresolved with a strong delay repeat\n";
    else
        std::cout << "No reliable reference reverb decay estimate\n";
    if (const auto match = cyfrin::HarmonicComparison::between(dry.harmonics, reference.harmonics))
        std::cout << "Reference overtone change vs dry DI over " << match->matchedWindows << " matched windows  Even "
                  << match->changeDb.evenDb << " dB | Odd " << match->changeDb.oddDb << " dB\n";
    else
        std::cout << "Too few shared pitched windows to compare reference overtones with the dry DI\n";
    const auto beforeHarmonics = cyfrin::HarmonicComparison::between(reference.harmonics, calibration.before.harmonics);
    const auto afterHarmonics = cyfrin::HarmonicComparison::between(reference.harmonics, calibration.after.harmonics);
    if (beforeHarmonics && afterHarmonics)
        std::cout << "Overtone error " << beforeHarmonics->errorDb << " to " << afterHarmonics->errorDb << " dB\n";
    if (reference.fullScaleFrames > 0 || dry.fullScaleFrames > 0)
        std::cout << "Source full-scale frames  Reference " << reference.fullScaleFrames << " | Dry guitar "
                  << dry.fullScaleFrames << '\n';
    printSettings(base, calibrated);
}
