#include "core/serialization/Wave.h"
#include "features/analyzer/ToneReference.h"
#include "features/analyzer/ToneReverbAnalysis.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace
{
using namespace cyfrin;
constexpr auto release = 0.60;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

Wave makeWave(unsigned rate, double seconds, bool stereo, auto signal)
{
    Wave wave { rate, std::vector<float>(static_cast<std::size_t>(std::lround(seconds * rate))), {} };
    if (stereo)
        wave.right.resize(wave.left.size());
    for (std::size_t i = 0; i < wave.left.size(); ++i)
    {
        wave.left[i] = static_cast<float>(signal(static_cast<double>(i) / rate));
        if (stereo)
            wave.right[i] = -wave.left[i];
    }
    return wave;
}

double note(double seconds)
{
    return seconds >= 0.04 && seconds < release ? 0.40 * std::sin(2.0 * std::numbers::pi * seconds * 301.0) : 0.0;
}

Wave makeReference(unsigned rate, double decaySeconds, double noiseAmplitude, bool stereo)
{
    std::uint32_t random = 1;
    return makeWave(rate, 6.0, stereo, [&](double time)
    {
        constexpr auto offset = 0.016;
        const auto white = [&]
        {
            random = random * 1664525u + 1013904223u;
            return static_cast<double>(random >> 8) / 8388608.0 - 1.0;
        };
        const auto tailNoise = white();
        const auto background = white();
        const auto elapsed = time - release - offset;
        const auto envelope = elapsed >= 0.0 ? 0.09 * std::pow(10.0, -3.0 * elapsed / decaySeconds) : 0.0;
        return 0.8 * note(time - offset) + envelope * tailNoise + noiseAmplitude * background;
    });
}

std::optional<double> measure(const Wave& dry, const Wave& reference, double referenceEnd = 6.0)
{
    const auto dryPassage = analyzeToneReference(dry);
    const auto refPassage = analyzeToneReferenceRange(reference, 0.0, referenceEnd);
    return estimateReverbDecaySeconds(dry, dryPassage, reference, refPassage);
}

void checkKnownDecays()
{
    const auto dry = makeWave(48000, 1.1, false, note);
    for (const auto expected : { 0.65, 2.4, 4.8 })
    {
        const auto reference = makeReference(44100, expected, 0.00004, true);
        const auto decay = measure(dry, reference);
        expect(decay && std::abs(*decay - expected) < 0.08 * expected,
               "The estimate did not match the known exponential tail");
    }
}

void checkUnsupportedTails()
{
    const auto dry = makeWave(48000, 1.1, false, note);
    const auto reference = makeReference(48000, 2.4, 0.00004, false);
    expect(!measure(dry, reference, 1.18), "An abruptly truncated tail produced a decay estimate");
    expect(!measure(dry, makeReference(48000, 2.4, 0.008, false)),
           "A tail too close to the background noise was accepted");
    expect(!measure(dry, makeWave(48000, 6.0, false, note)), "The clean guitar was reported as reverb");

    const auto sustained = makeWave(48000, 1.1, false, [](double time)
    {
        return 0.4 * std::sin(2.0 * std::numbers::pi * 301.0 * time);
    });
    expect(!measure(sustained, reference), "A decay was estimated while the dry source was still playing");

    const auto echo = makeWave(48000, 6.0, false, [](double time)
    {
        const auto pulse = [](double seconds) { return seconds > 0.55 ? note(seconds) : 0.0; };
        return pulse(time) + 0.4 * pulse(time - 0.22) + 0.2 * pulse(time - 0.44) + 0.1 * pulse(time - 0.66);
    });
    expect(!measure(dry, echo), "Sparse echo taps were reported as a reverb tail");
}
} // namespace

int main()
{
    try
    {
        checkKnownDecays();
        checkUnsupportedTails();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
