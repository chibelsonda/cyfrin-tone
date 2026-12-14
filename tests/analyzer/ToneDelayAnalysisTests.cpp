#include "core/serialization/Wave.h"
#include "features/analyzer/ToneDelayAnalysis.h"
#include "features/analyzer/ToneReference.h"

#include <array>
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

double take(double time, bool alternate = false)
{
    constexpr std::array attacks { 0.12, 0.39, 0.93, 1.25, 1.74, 2.29 };
    constexpr std::array pitches { 181.0, 473.0, 258.0, 642.0, 344.0, 764.0 };
    double signal = 0.0;
    for (std::size_t i = 0; i < attacks.size(); ++i)
    {
        const auto age = time - attacks[i] - (alternate ? 0.021 * static_cast<double>(i + 1) : 0.0);
        if (age <= 0.0 || age >= 0.28)
            continue;
        const auto envelope = std::sin(std::numbers::pi * age / 0.28) * std::exp(-12.0 * age);
        const auto pitch = alternate ? pitches[attacks.size() - 1 - i] : pitches[i];
        const auto phase = 2.0 * std::numbers::pi * age * (pitch + 600.0 * age);
        signal += envelope * (0.5 * std::sin(phase) + 0.13 * std::sin(2.0 * phase));
    }
    return signal;
}

Wave makeWave(unsigned rate, bool stereo, auto signalAt)
{
    Wave wave { rate, std::vector<float>(4 * rate), {} };
    if (stereo)
        wave.right.resize(wave.left.size());
    for (std::size_t i = 0; i < wave.left.size(); ++i)
    {
        const auto seconds = static_cast<double>(i) / rate;
        wave.left[i] = static_cast<float>(signalAt(seconds, false));
        if (stereo)
            wave.right[i] = static_cast<float>(signalAt(seconds, true));
    }
    return wave;
}

ToneDelayEstimate measure(const Wave& dry, const Wave& reference, double referenceStart = 0.0, double dryStart = 0.0)
{
    const auto source = analyzeToneReferenceRange(dry, dryStart, dryStart + 3.8);
    const auto target = analyzeToneReferenceRange(reference, referenceStart, referenceStart + 3.8);
    return estimateToneDelay(dry, source, reference, target);
}

void checkStereoDelayAndOffset()
{
    const auto dry = makeWave(44100, true, [](double time, bool right) { return (right ? -0.7 : 0.2) * take(time); });
    const auto reference = makeWave(48000, true, [](double time, bool right)
    {
        const auto offset = time - 0.018;
        const auto repeat = right ? 0.574 : 0.337;
        const auto signal = 0.7 * take(offset) + 0.22 * take(offset - repeat) + 0.07 * take(offset - 2.0 * repeat);
        return right ? -signal : signal;
    });
    const auto result = measure(dry, reference, 0.03, 0.0);
    expect(result.leftMs && std::abs(*result.leftMs - 337.0) < 1.0, "Wrong left repeat with differing rates or trim");
    expect(result.rightMs && std::abs(*result.rightMs - 574.0) < 1.0, "Wrong right repeat after polarity inversion");
}

void checkNoRepeat()
{
    const auto dry = makeWave(48000, false, [](double time, bool) { return take(time); });
    const auto shifted = makeWave(48000, false, [](double time, bool) { return 0.8 * take(time - 0.015); });
    expect(!measure(dry, shifted).leftMs, "A trim offset was mistaken for an echo");

    const auto unrelated = makeWave(48000, false, [](double time, bool)
    {
        return 0.8 * take(time, true) + 0.3 * take(time - 0.4, true);
    });
    expect(!measure(dry, unrelated).leftMs, "An echo on a different take was attributed to the dry passage");

    const auto lateOnly = makeWave(48000, false, [](double time, bool) { return take(time - 0.5); });
    expect(!measure(dry, lateOnly).leftMs, "A repeat was estimated without the direct signal");

    const auto steady = makeWave(48000, false, [](double time, bool)
    {
        return 0.35 * std::sin(2.0 * std::numbers::pi * 220.0 * time);
    });
    expect(!measure(steady, steady).leftMs, "A sustained sine produced a false delay estimate");
}

void checkLongMonoDelay()
{
    const auto dry = makeWave(48000, false, [](double time, bool) { return take(time); });
    const auto reference = makeWave(48000, false, [](double time, bool)
    {
        return 0.8 * take(time - 0.014) + 0.2 * take(time - 1.654);
    });
    const auto delay = measure(dry, reference);
    expect(delay.leftMs && std::abs(*delay.leftMs - 1640.0) < 1.0, "Wrong long mono repeat or positive trim offset");
    expect(!delay.rightMs, "A mono reference produced a right-channel estimate");
}
} // namespace

int main()
{
    try
    {
        checkStereoDelayAndOffset();
        checkNoRepeat();
        checkLongMonoDelay();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
