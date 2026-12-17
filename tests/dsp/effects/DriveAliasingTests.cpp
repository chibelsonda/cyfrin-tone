#include "TestSuites.h"
#include "TestSupport.h"

#include "features/amplifiers/CircuitAmplifier.h"
#include "features/effects/drive/BritishDistortion.h"
#include "features/effects/drive/EmberDistortion.h"
#include "features/effects/drive/GermaniumFuzz.h"
#include "features/effects/drive/MetalDistortion.h"
#include "features/effects/drive/ModernDistortion.h"
#include "features/effects/drive/OctaveFuzz.h"
#include "features/effects/drive/SelectableDrive.h"
#include "features/effects/drive/RedvaleDrive.h"
#include "features/effects/drive/SiliconFuzz.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace cyfrin::test
{
namespace
{
/// Measure the fraction of spectral power outside the in-band harmonics of a steady input tone.
template<class Processor>
double measureAliasResidue(Processor& processor)
{
    constexpr auto rate = 48000u;
    constexpr auto frequency = 7001u;
    double power = 0, dc = 0;
    std::array<std::complex<double>, (rate / 2) / frequency> harmonics {};
    for (unsigned i = 0; i < 2 * rate; ++i)
    {
        const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
        const auto output = static_cast<double>(processor.process({ static_cast<float>(0.25 * std::sin(phase)), 0.0f })[0]);
        if (i < rate)
            continue;
        power += output * output;
        dc += output;
        for (std::size_t h = 0; h < harmonics.size(); ++h)
            harmonics[h] += output * std::polar(1.0, -static_cast<double>(h + 1) * phase);
    }
    auto wantedPower = dc * dc;
    for (const auto harmonic : harmonics)
        wantedPower += 2 * std::norm(harmonic);
    expect(std::isfinite(power) && power > 0.001, "The aliasing test did not produce a finite output tone");
    return std::max(0.0, 1.0 - wantedPower / (power * rate));
}

/// Verify the selectable pair uses both ratios and that 8× meets the high-drive alias budget.
template<class Pedal, Param Quality>
void verifyAliasResidue(Param drive, double maximumDb, const char* message)
{
    SelectableDrive<Pedal, Quality> pedal;
    pedal.prepare(48000);
    auto settings = defaults();
    settings[index(drive)] = parameters[index(drive)].maximum;
    settings[index(Quality)] = 0.0f;
    pedal.configure(settings, true);
    const auto standard = measureAliasResidue(pedal);
    settings[index(Quality)] = 1.0f;
    pedal.configure(settings, true);
    const auto high = measureAliasResidue(pedal);
    expect(high < 0.5 * standard && high < std::pow(10.0, maximumDb / 10.0), message);
}

/// Exercise a fade reversal, stereo isolation, and reuse of a ratio after its history becomes dormant.
void verifyCausalDriveTransitions()
{
    using Drive = SelectableDrive<BritishDistortion, Param::britishOversampling>;
    constexpr auto rate = 48000u;
    constexpr auto firstChange = rate / 10;
    constexpr auto reversal = firstChange + 120;
    constexpr auto finalChange = rate / 4;
    Drive observed;
    BritishDistortion standard, high;
    observed.prepare(rate);
    standard.prepare(rate, OversamplingMode::standard);
    high.prepare(rate, OversamplingMode::high);
    auto settings = defaults();
    settings[index(Param::britishDrive)] = 80.0f;
    settings[index(Param::britishOversampling)] = 0.0f;
    observed.configure(settings, true);
    standard.configure(settings, true);
    high.configure(settings, true);

    for (unsigned frame = 0; frame < rate / 2; ++frame)
    {
        if (frame == firstChange || frame == reversal || frame == finalChange)
        {
            settings[index(Param::britishOversampling)] = frame == reversal ? 0.0f : 1.0f;
            observed.configure(settings, false);
        }
        const Stereo input { 0.18f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 440.0 * frame / rate)), 0.0f };
        const auto value = observed.process(input);
        const auto lowReference = standard.process(input);
        const auto highReference = high.process(input);
        expect(std::isfinite(value[0]) && value[1] == 0.0f, "Drive oversampling leaked into the silent channel");
        if (frame == firstChange || frame == finalChange)
            expect(std::abs(value[0] - lowReference[0]) < 0.002f, "Drive oversampling jumped between ratios");
        if (frame > reversal + rate / 50 && frame < finalChange)
            expect(value == lowReference, "A reversed fade did not return to its original voice");
        if (frame > 2 * rate / 5)
            expect(std::abs(value[0] - highReference[0]) < 0.00002f, "A dormant 8× voice failed to settle on reactivation");
    }
}

/// Verify each oversampling ratio lands the largest impulse sample on the declared rack latency.
template<unsigned Factor>
void checkDecimatorLatency()
{
    OversampledWaveshaperAt<Factor> shape;
    shape.prepare(48000);
    float peak = 0.0f;
    std::size_t peakFrame = 0;
    for (std::size_t frame = 0; frame < 24; ++frame)
    {
        const auto input = frame == 0 ? 0.25f : 0.0f;
        const auto output = shape.process({ input, 0.0f }, 1.0f, [](std::size_t, float sample) { return sample; });
        if (std::abs(output[0]) > peak)
        {
            peak = std::abs(output[0]);
            peakFrame = frame;
        }
        expect(output[1] == 0.0f, "Ember's decimator leaked across channels");
    }
    expect(peak > 0.1f && peakFrame == OversampledWaveshaper::latency, "An oversampling ratio moved the dry reference");
}

/// Check the alias tradeoff and exercise a mode switch while another mode is fading.
void verifyEmberOversampling()
{
    constexpr auto rate = 48000u;
    auto settings = defaults();
    settings[index(Param::driveGain)] = 100.0f;
    std::array<double, oversamplingChoices.size()> residue {};
    for (std::size_t mode = 0; mode < residue.size(); ++mode)
    {
        EmberDistortion ember;
        ember.prepare(rate);
        settings[index(Param::driveOversampling)] = static_cast<float>(mode);
        ember.configure(settings, true);
        residue[mode] = measureAliasResidue(ember);
    }
    expect(residue[1] < 0.55 * residue[0] && residue[2] < residue[1], "Ember's higher ratios did not reduce alias power");

    checkDecimatorLatency<2>();
    checkDecimatorLatency<4>();
    checkDecimatorLatency<8>();

    EmberDistortion switching, standard, high;
    for (auto* pedal : { &switching, &standard, &high })
        pedal->prepare(rate);
    high.configure(settings, true);
    settings[index(Param::driveOversampling)] = 1.0f;
    switching.configure(settings, true);
    standard.configure(settings, true);
    constexpr auto firstSwitch = rate / 10;
    constexpr auto secondSwitch = firstSwitch + 130;
    for (unsigned frame = 0; frame < rate / 2; ++frame)
    {
        if (frame == firstSwitch || frame == secondSwitch)
        {
            settings[index(Param::driveOversampling)] = frame == firstSwitch ? 0.0f : 2.0f;
            switching.configure(settings, false);
        }
        const Stereo input { 0.18f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 440.0 * frame / rate)), 0.0f };
        const auto observed = switching.process(input);
        const auto previous = standard.process(input);
        const auto destination = high.process(input);
        expect(observed[1] == 0.0f && std::isfinite(observed[0]), "Ember mode switching produced an invalid stereo output");
        if (frame == firstSwitch)
            expect(std::abs(observed[0] - previous[0]) < 0.002f, "Ember replaced the outgoing mode abruptly");
        if (frame > rate / 3)
            expect(std::abs(observed[0] - destination[0]) < 1.0e-5f, "Ember did not settle on the latest mode");
    }
}

/// Check that three representative circuits benefit from higher ratios on the same high-drive probe.
void verifyAmpAliasResidue()
{
    CircuitAmplifier amp;
    amp.prepare(48000);
    auto settings = defaults();
    settings[index(Param::ampGain)] = 85.0f;
    settings[index(Param::ampMaster)] = -6.0f;
    for (const auto model : { AmpModel::vesper, AmpModel::ironwake, AmpModel::orison })
    {
        settings[index(Param::ampModel)] = static_cast<float>(index(model));
        std::array<double, oversamplingChoices.size()> residue {};
        for (std::size_t mode = 0; mode < residue.size(); ++mode)
        {
            settings[index(Param::ampOversampling)] = static_cast<float>(mode);
            amp.configure(settings, true);
            residue[mode] = measureAliasResidue(amp);
        }
        expect(residue[1] < 0.75 * residue[0] && residue[2] < 0.95 * residue[1],
               "The circuit amp did not reduce alias residue at higher ratios");
    }
}
} // namespace

/// Guard high-drive residue at 48 kHz and transitions between selectable oversampling ratios.
void runDriveAliasingTests()
{
    for (const auto voice : { RedvaleDrive::Voice::one, RedvaleDrive::Voice::two })
    {
        RedvaleDrive pedal(voice);
        auto settings = defaults();
        settings[index(Param::redvaleDriveOneGain)] = settings[index(Param::redvaleDriveTwoGain)] = 100.0f;
        pedal.prepare(48000);
        pedal.configure(settings, true);
        const auto limitDb = voice == RedvaleDrive::Voice::one ? -28.0 : -21.0;
        expect(measureAliasResidue(pedal) < std::pow(10.0, limitDb / 10.0), "Redvale high-drive residue regressed");
    }
    verifyEmberOversampling();
    verifyAmpAliasResidue();
    verifyCausalDriveTransitions();
    verifyAliasResidue<MetalDistortion, Param::metalOversampling>(Param::metalDrive, -27.0, "Slagline alias residue regressed");
    verifyAliasResidue<BritishDistortion, Param::britishOversampling>(Param::britishDrive, -30.0, "Redcrest alias residue regressed");
    verifyAliasResidue<ModernDistortion, Param::modernOversampling>(Param::modernDrive, -28.0, "Gravemark alias residue regressed");
    verifyAliasResidue<SiliconFuzz, Param::siliconFuzzOversampling>(Param::siliconFuzzDrive, -26.0, "Quill alias residue regressed");
    verifyAliasResidue<GermaniumFuzz, Param::germaniumFuzzOversampling>(Param::germaniumFuzzDrive, -32.0, "Patina alias residue regressed");
    verifyAliasResidue<OctaveFuzz, Param::octaveFuzzOversampling>(Param::octaveFuzzDrive, -31.0, "Halation alias residue regressed");
}
} // namespace cyfrin::test
