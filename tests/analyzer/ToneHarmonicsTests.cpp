#include "core/serialization/Wave.h"
#include "features/analyzer/ToneReference.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace
{
using namespace cyfrin;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

Wave makeWave(unsigned rate, double hertz, bool stereo, auto sampleForPhase)
{
    Wave wave { rate, std::vector<float>(rate), stereo ? std::vector<float>(rate) : std::vector<float>() };
    for (std::size_t i = 0; i < wave.left.size(); ++i)
    {
        const auto phase = 2.0 * std::numbers::pi * hertz * static_cast<double>(i) / rate;
        const auto sample = static_cast<float>(sampleForPhase(phase));
        wave.left[i] = sample;
        if (stereo)
            wave.right[i] = -sample;
    }
    return wave;
}

void checkOvertoneLevels(unsigned rate, double pitch, bool stereo)
{
    const auto audio = makeWave(rate, pitch, stereo, [](double phase)
    {
        return 0.5 * (std::sin(phase) + 0.2 * std::sin(2 * phase) + 0.1 * std::sin(3 * phase));
    });
    const auto profile = analyzeToneReference(audio);
    const auto levels = profile.harmonics.levels();
    expect(levels.has_value() && profile.harmonics.pitchedWindows() > 10, "A sustained note had no overtone measurement");
    expect(std::abs(levels->evenDb - 20 * std::log10(0.2)) < 0.35 && std::abs(levels->oddDb + 20.0) < 0.35,
           "Overtone levels did not match the known ratios");
}

void checkSaturationAndGain()
{
    constexpr unsigned rate = 48000;
    constexpr auto pitch = 237.0;
    const auto dry = analyzeToneReference(makeWave(rate, pitch, false, [](double phase)
    {
        return 0.5 * std::sin(phase);
    }));
    const auto louder = analyzeToneReference(makeWave(rate, pitch, false, [](double phase)
    {
        return 0.9 * std::sin(phase);
    }));
    const auto saturated = analyzeToneReference(makeWave(rate, pitch, false, [](double phase)
    {
        return 0.5 * std::tanh(3.0 * std::sin(phase));
    }));
    const auto gain = HarmonicComparison::between(dry.harmonics, louder.harmonics);
    expect(gain.has_value() && gain->errorDb < 0.02, "The overtone comparison confused gain with saturation");
    const auto saturation = HarmonicComparison::between(dry.harmonics, saturated.harmonics);
    expect(saturation.has_value() && saturation->changeDb.oddDb > 25.0 && std::abs(saturation->changeDb.evenDb) < 0.1,
           "The overtone comparison missed the odd harmonics added by symmetric saturation");
}

void checkUnsupportedPassages()
{
    constexpr unsigned rate = 48000;
    const auto sine = [](double phase) { return 0.3 * std::sin(phase); };
    const auto lower = analyzeToneReference(makeWave(rate, 220, false, sine));
    const auto higher = analyzeToneReference(makeWave(rate, 466.16, false, sine));
    expect(!HarmonicComparison::between(lower.harmonics, higher.harmonics),
           "An overtone comparison was made between unrelated notes");

    const auto twoNotes = makeWave(rate, 220, false, [](double phase)
    {
        return 0.3 * (std::sin(phase) + std::sin(1.4983 * phase));
    });
    const auto chord = analyzeToneReference(twoNotes);
    expect(!chord.harmonics.levels(), "A two-note mixture was reported as a dominant harmonic series");

    const auto shortPassage = analyzeToneReferenceRange(twoNotes, 0.0, 0.02);
    expect(!shortPassage.harmonics.levels() && shortPassage.rmsDbfs > -20.0,
           "A short passage should retain level analysis without an overtone comparison");
}
} // namespace

int main()
{
    try
    {
        checkOvertoneLevels(22050, 69.3, true);
        checkOvertoneLevels(44100, 236.7, false);
        checkOvertoneLevels(96000, 579.2, true);
        checkSaturationAndGain();
        checkUnsupportedPassages();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
