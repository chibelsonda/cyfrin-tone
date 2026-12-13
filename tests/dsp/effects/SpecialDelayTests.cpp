#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"

#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <utility>

namespace cyfrin::test
{
namespace
{
void multiTapDelayDsp()
{
    using namespace cyfrin;
    constexpr double rate = 48000;
    MultiTapDelay delay;
    delay.prepare(rate);
    auto values = defaults();
    values[index(Param::multiTapTime)] = 400;
    values[index(Param::multiTapFeedback)] = 0;
    values[index(Param::multiTapMix)] = 100;
    constexpr std::array gain { 0.40f, 0.30f, 0.18f, 0.12f };

    for (const auto width : { 0.0f, 100.0f })
    {
        delay.reset();
        values[index(Param::multiTapSpread)] = width;
        delay.configure(values, 120, true);
        constexpr std::array positions { 7200, 9600, 14400, 19200 };
        constexpr std::array fullLeft { 1.0f, 0.0f, 1.0f, 0.35f };
        constexpr std::array fullRight { 0.0f, 1.0f, 0.35f, 1.0f };
        std::size_t tap = 0;
        for (int frame = 0; frame <= positions.back() + 32; ++frame)
        {
            const auto result = delay.process(frame == 0 ? Stereo { 0.5f, -0.25f } : Stereo {});
            Stereo expected {};
            if (tap < positions.size() && frame == positions[tap])
            {
                expected = { 0.5f * gain[tap] * (width > 0.0f ? fullLeft[tap] : 1.0f),
                             -0.25f * gain[tap] * (width > 0.0f ? fullRight[tap] : 1.0f) };
                ++tap;
            }
            expect(std::abs(result[0] - expected[0]) < 1.0e-6f && std::abs(result[1] - expected[1]) < 1.0e-6f,
                   "The multi-tap delay timing, stereo isolation or spread was incorrect");
        }
    }

    constexpr std::array syncedLastTaps { 24000, 12000, 18000, 8000 };
    values[index(Param::multiTapSync)] = 1;
    values[index(Param::multiTapSpread)] = 0;
    values[index(Param::multiTapFeedback)] = 75;
    for (std::size_t division = 0; division < syncedLastTaps.size(); ++division)
    {
        delay.reset();
        values[index(Param::multiTapDivision)] = static_cast<float>(division);
        delay.configure(values, 120, true);
        const auto finalTap = syncedLastTaps[division];
        const auto firstRegeneratedTap = finalTap + 3 * finalTap / 8;
        for (int frame = 0; frame <= firstRegeneratedTap; ++frame)
        {
            const auto result = delay.process(frame == 0 ? Stereo { 0.5f, 0 } : Stereo {});
            expect(result[1] == 0, "The multi-tap feedback leaked into the other channel");
            if (frame == finalTap)
                expect(std::abs(result[0] - 0.5f * gain.back()) < 1.0e-5f,
                       "The final tap did not follow the synced beat division");
            if (frame > finalTap + 2 && frame < firstRegeneratedTap - 2)
                expect(std::abs(result[0]) < 1.0e-6f, "An earlier tap regenerated before the end of the pattern");
            if (frame == firstRegeneratedTap)
                expect(result[0] > 0.05f && result[0] < 0.15f, "The final tap did not regenerate the pattern");
        }
    }

    for (const auto sampleRate : { 22050.0, rate, 192000.0 })
    {
        delay.prepare(sampleRate);
        values[index(Param::multiTapSync)] = 0;
        values[index(Param::multiTapTime)] = 50;
        delay.configure(values, 120, true);
        Stereo previous {};
        const auto frames = static_cast<int>(sampleRate * 0.4);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 2 || frame == frames / 2 + 32)
            {
                values[index(Param::multiTapTime)] = frame == frames / 2 ? 1500.0f : 73.0f;
                delay.configure(values, 120, false);
            }
            const auto signal = static_cast<float>(0.1 * std::sin(2 * std::numbers::pi * 170 * frame / sampleRate));
            const auto result = delay.process({ signal, -signal });
            expect(std::isfinite(result[0]) && std::abs(result[0]) < 0.41f
                   && std::abs(result[0] - previous[0]) < 0.025f && std::abs(result[0] + result[1]) < 1.0e-6f,
                   "A live multi-tap time change was unstable or discontinuous");
            previous = result;
        }
    }
}

void duckingDelayDsp()
{
    using namespace cyfrin;
    constexpr double rate = 48000;
    std::array<DuckingDelay, 3> delays;
    auto values = defaults();
    values[index(Param::duckingTime)] = 400;
    values[index(Param::duckingFeedback)] = 75;
    values[index(Param::duckingMix)] = 50;
    constexpr std::array amounts { 0.0f, 100.0f, 100.0f };
    constexpr std::array releases { 60.0f, 60.0f, 800.0f };
    for (std::size_t i = 0; i < delays.size(); ++i)
    {
        delays[i].prepare(rate);
        values[index(Param::duckingAmount)] = amounts[i];
        values[index(Param::duckingRelease)] = releases[i];
        delays[i].configure(values, 120, true);
    }

    constexpr Stereo note { 0.25f, -0.125f };
    constexpr int noteEnd = 24000;
    constexpr int recoveryCheck = noteEnd + 9600;
    constexpr int restoreReturn = 50000;
    for (int frame = 0; frame < 60000; ++frame)
    {
        if (frame == restoreReturn)
        {
            values[index(Param::duckingAmount)] = 0;
            for (auto& delay : delays)
                delay.configure(values, 120, true);
        }

        const auto input = frame < noteEnd ? note : Stereo {};
        const auto open = delays[0].process(input);
        const auto fast = delays[1].process(input);
        const auto slow = delays[2].process(input);
        if (frame == 1000)
            expect(fast == Stereo { 0.125f, -0.0625f } && fast == open && slow == open,
                   "Ducking changed the dry signal before an echo could arrive");
        if (frame == 21000)
        {
            const auto wetLeft = fast[0] - 0.5f * note[0];
            const auto wetRight = fast[1] - 0.5f * note[1];
            expect(wetLeft > 0 && wetLeft < 0.25f * (open[0] - 0.5f * note[0])
                   && std::abs(wetLeft + 2.0f * wetRight) < 1.0e-6f && fast == slow,
                   "The delay did not duck both echoes together while the guitar was playing");
        }
        if (frame == recoveryCheck)
            expect(open[0] > 0.1f && fast[0] > 0.75f * open[0] && slow[0] < 0.4f * open[0],
                   "Release did not control how quickly the echoes returned after the note");
        if (frame >= restoreReturn)
            expect(fast == open && slow == open, "Ducking changed the captured feedback history");
    }

    auto& synced = delays.front();
    synced.reset();
    values[index(Param::duckingSync)] = 1;
    values[index(Param::duckingFeedback)] = 0;
    values[index(Param::duckingMix)] = 100;
    synced.configure(values, 30, true);
    for (int frame = 0; frame <= 96000; ++frame)
    {
        const auto result = synced.process(frame == 0 ? Stereo { 0.25f, 0 } : Stereo {});
        expect(result == (frame == 96000 ? Stereo { 0.25f, 0 } : Stereo {}),
               "Ducking Delay did not follow the two-second sync tap or lost stereo separation");
    }
}

void modulatedDelayDsp()
{
    using namespace cyfrin;
    constexpr double rate = 48000;
    const auto source = [](double seconds, std::size_t channel)
    {
        const auto frequency = channel == 0 ? 117.0 : 173.0;
        return static_cast<float>(0.2 * std::sin(2.0 * std::numbers::pi * frequency * seconds));
    };

    ModulatedDelay delay;
    auto values = defaults();
    values[index(Param::modDelaySync)] = 1;
    values[index(Param::modDelayDivision)] = 1;
    values[index(Param::modDelayMix)] = 100;
    values[index(Param::modDelayFeedback)] = 0;
    for (const auto [speed, depth] : { std::pair { 1.0f, 0.0f }, std::pair { 1.0f, 100.0f }, std::pair { 2.5f, 100.0f } })
    {
        delay.prepare(rate);
        values[index(Param::modDelayRate)] = speed;
        values[index(Param::modDelayDepth)] = depth;
        delay.configure(values, 120, true);
        for (int frame = 0; frame < 50000; ++frame)
        {
            const auto time = frame / rate;
            const auto actual = delay.process({ source(time, 0), source(time, 1) });
            if (frame >= 12500 && frame % 499 == 0)
            {
                const auto excursion = 0.006 * (depth / 100.0) * std::cos(2.0 * std::numbers::pi * speed * time);
                expect(std::abs(actual[0] - source(time - 0.25 + excursion, 0)) < 0.0004f
                       && std::abs(actual[1] - source(time - 0.25 - excursion, 1)) < 0.0004f,
                       "The stereo sweep did not follow the selected rate, depth and synced delay");
            }
        }
    }

    delay.prepare(rate);
    values[index(Param::modDelayRate)] = 0.5f;
    values[index(Param::modDelayDivision)] = 0;
    delay.configure(values, 30, true);
    for (int frame = 0; frame <= 96288; ++frame)
    {
        const auto actual = delay.process(frame == 0 ? Stereo { 0.25f, -0.125f } : Stereo {});
        // The impulse reaches each tap slightly off its exact sweep extremum.
        if (frame == 95712)
            expect(actual[0] > 0.245f && actual[1] == 0.0f, "The left delay did not reach the short end of its sweep");
        if (frame == 96288)
            expect(actual[0] == 0.0f && actual[1] < -0.122f, "The right delay did not reach the long end of its sweep");
    }

    values[index(Param::modDelaySync)] = 0;
    values[index(Param::modDelayFeedback)] = 75;
    for (const auto sampleRate : { 22050.0, rate, 192000.0 })
    {
        delay.prepare(sampleRate);
        values[index(Param::modDelayTime)] = 35;
        values[index(Param::modDelayDepth)] = 0;
        values[index(Param::modDelayRate)] = 0.1f;
        delay.configure(values, 120, true);
        Stereo previous {};
        const auto frames = static_cast<int>(0.4 * sampleRate);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 2 || frame == frames / 2 + 32)
            {
                values[index(Param::modDelayTime)] = frame == frames / 2 ? 1400.0f : 80.0f;
                values[index(Param::modDelayRate)] = 3;
                values[index(Param::modDelayDepth)] = 100;
                delay.configure(values, 120, false);
            }
            const auto actual = delay.process({ 0.5f * source(frame / sampleRate, 0), 0.0f });
            expect(std::isfinite(actual[0]) && std::abs(actual[0]) < 0.41f
                   && std::abs(actual[0] - previous[0]) < 0.03f && actual[1] == 0.0f,
                   "Live modulation changes were unstable, discontinuous or leaked into the other channel");
            previous = actual;
        }
    }
}

void shimmerDelayDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::shimmerTime)] = 60;
    values[index(Param::shimmerFeedback)] = 0;
    values[index(Param::shimmerMix)] = 100;
    ShimmerDelay delay;
    constexpr std::array frequencies { 125.0, 187.5 };
    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        for (const auto amount : { 50.0f, 100.0f })
        {
            delay.prepare(rate);
            values[index(Param::shimmerAmount)] = amount;
            delay.configure(values, 120, true);
            std::array<std::complex<double>, 2> original {}, octave {}, crossed {};
            const auto frames = static_cast<int>(rate * 0.8);
            const auto warmup = static_cast<int>(rate * 0.2);
            for (int frame = 0; frame < warmup + frames; ++frame)
            {
                const auto angle = 2.0 * std::numbers::pi * frame / rate;
                const auto left = angle * frequencies[0];
                const auto right = angle * frequencies[1];
                const auto output = delay.process({ static_cast<float>(0.2 * std::sin(left)),
                                                    static_cast<float>(0.2 * std::sin(right)) });
                if (frame >= warmup)
                    for (std::size_t channel = 0; channel < output.size(); ++channel)
                    {
                        const auto sample = static_cast<double>(output[channel]);
                        original[channel] += sample * std::polar(1.0, -angle * frequencies[channel]);
                        octave[channel] += sample * std::polar(1.0, -2.0 * angle * frequencies[channel]);
                        crossed[channel] += sample * std::polar(1.0, -2.0 * angle * frequencies[1 - channel]);
                    }
            }
            for (std::size_t channel = 0; channel < octave.size(); ++channel)
            {
                const auto originalGain = 2.0 * std::abs(original[channel]) / frames;
                const auto expectedGain = 0.2 * (1.0 - 0.01 * amount);
                expect(std::abs(originalGain - expectedGain) < 0.005
                       && 2.0 * std::abs(octave[channel]) / frames > 0.0016 * amount
                       && 2.0 * std::abs(crossed[channel]) / frames < 0.005,
                       "Shimmer did not blend the octave-up voice independently for each stereo channel");
            }
        }

        delay.prepare(rate);
        values[index(Param::shimmerAmount)] = 100;
        values[index(Param::shimmerFeedback)] = 75;
        values[index(Param::shimmerTime)] = 60;
        delay.configure(values, 120, true);
        float previous = 0;
        const auto frames = static_cast<int>(rate * 0.4);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 2 || frame == frames / 2 + 32)
            {
                values[index(Param::shimmerTime)] = frame == frames / 2 ? 1500.0f : 90.0f;
                values[index(Param::shimmerAmount)] = frame == frames / 2 ? 50.0f : 100.0f;
                delay.configure(values, 120, false);
            }
            const auto input = static_cast<float>(0.10 * std::sin(2.0 * std::numbers::pi * 125.0 * frame / rate));
            const auto actual = delay.process({ input, 0.0f });
            expect(std::isfinite(actual[0]) && std::abs(actual[0]) < 0.41f && actual[1] == 0.0f
                   && std::abs(actual[0] - previous) < 0.032f, "Shimmer automation interrupted or destabilized the echoes");
            previous = actual[0];
        }
        values[index(Param::shimmerFeedback)] = 0;
        values[index(Param::shimmerTime)] = 60;
    }

    delay.prepare(48000);
    values[index(Param::shimmerAmount)] = 0;
    values[index(Param::shimmerSync)] = 1;
    delay.configure(values, 30, true);
    for (int frame = 0; frame <= 96000; ++frame)
    {
        const auto actual = delay.process(frame == 0 ? Stereo { 0.25f, 0.0f } : Stereo {});
        expect(actual == (frame == 96000 ? Stereo { 0.25f, 0.0f } : Stereo {}),
               "Zero shimmer did not preserve the unshifted, synced echo");
    }
}
} // namespace

void runSpecialDelayTests()
{
    multiTapDelayDsp();
    duckingDelayDsp();
    modulatedDelayDsp();
    shimmerDelayDsp();
}
} // namespace cyfrin::test
