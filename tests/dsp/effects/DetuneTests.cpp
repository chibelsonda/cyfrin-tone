#include "TestSuites.h"
#include "TestSupport.h"
#include "features/effects/pitch/Detune.h"

#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace cyfrin::test
{
namespace
{
void pitchAndStereoSpread()
{
    constexpr double frequency = 440.0;
    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
        for (const auto cents : { 9.0f, 30.0f })
        {
            auto values = defaults();
            values[index(Param::detuneMix)] = 100;
            values[index(Param::detuneCents)] = cents;
            values[index(Param::detuneWidth)] = 100;
            Detune wide, centered;
            wide.prepare(rate);
            wide.configure(values, true);
            centered.prepare(rate);
            values[index(Param::detuneWidth)] = 0;
            centered.configure(values, true);

            const auto ratio = std::exp2(cents / 1200.0);
            const std::array frequencies { frequency / ratio, frequency * ratio };
            const auto duration = static_cast<int>(rate * 2);
            const auto warmup = static_cast<int>(rate * 0.1);
            std::array<std::array<std::complex<double>, 2>, 2> analysis {};
            for (int frame = 0; frame < duration + warmup; ++frame)
            {
                const auto phase = 2.0 * std::numbers::pi * frame / rate;
                const auto sine = static_cast<float>(0.24 * std::sin(phase * frequency));
                const auto out = wide.process({ sine, sine });
                const auto mono = centered.process({ sine, sine });
                expect(mono[0] == mono[1] && std::abs(mono[0] - (out[0] + out[1]) * 0.5f) < 1.0e-6f,
                       "Detune Width moved the mono wet balance");
                if (frame < warmup)
                    continue;
                const auto weight = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * (frame - warmup) / duration);
                for (std::size_t voice = 0; voice < frequencies.size(); ++voice)
                {
                    const auto projection = weight * std::polar(1.0, -phase * frequencies[voice]);
                    for (std::size_t channel = 0; channel < out.size(); ++channel)
                        analysis[channel][voice] += static_cast<double>(out[channel]) * projection;
                }
            }
            for (std::size_t channel = 0; channel < analysis.size(); ++channel)
            {
                const auto main = std::abs(analysis[channel][channel]) * 4.0 / duration;
                const auto opposite = std::abs(analysis[channel][1 - channel]) * 4.0 / duration;
                expect(main > 0.17 && opposite < 0.025, "Detune did not produce the expected pitch on each side");
            }
        }
}

void dryAndLiveChanges()
{
    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        Detune detune;
        detune.prepare(rate);
        auto values = defaults();
        constexpr Stereo dry { -0.23f, 0.41f };
        values[index(Param::detuneMix)] = 0;
        detune.configure(values, true);
        expect(detune.process(dry) == dry, "Zero Detune Mix changed the dry input");
        values[index(Param::detuneMix)] = 100;
        values[index(Param::detuneCents)] = 0;
        detune.configure(values, true);
        expect(detune.process(dry) == dry, "Neutral detune changed or delayed the input");

        detune.prepare(rate);
        const auto frames = static_cast<int>(rate * 0.22);
        float previous = 0;
        for (int i = 0; i < frames; ++i)
        {
            if (i % (frames / 6) == 0)
            {
                auto& cents = values[index(Param::detuneCents)];
                cents = cents > 0 ? 0.0f : 30.0f;
                values[index(Param::detuneWidth)] = cents > 0 ? 100.0f : 0.0f;
                values[index(Param::detuneMix)] = cents > 0 ? 80.0f : 20.0f;
                detune.configure(values, false);
            }
            const auto phase = 2.0 * std::numbers::pi * 311.0 * i / rate;
            const auto out = detune.process({ static_cast<float>(0.2 * std::sin(phase)), 0.0f });
            expect(std::isfinite(out[0]) && out[1] == 0 && std::abs(out[0] - previous) < 0.1f,
                   "Detune automation caused a discontinuity or mixed channels");
            previous = out[0];
        }
    }
}

void fineTuningOnLowNotes()
{
    constexpr double rate = 48000.0;
    for (const auto note : { 82.4069, 110.0 })
    {
        Detune detune;
        detune.prepare(rate);
        auto values = defaults();
        values[index(Param::detuneCents)] = 1;
        values[index(Param::detuneWidth)] = values[index(Param::detuneMix)] = 100;
        detune.configure(values, true);
        Stereo previous {};
        std::array<double, 2> first {}, last {};
        std::array<int, 2> crossings {};
        const auto frames = static_cast<int>(rate * 7);
        for (int i = 0; i < frames; ++i)
        {
            const auto sine = static_cast<float>(0.24 * std::sin(2.0 * std::numbers::pi * note * i / rate));
            const auto out = detune.process({ sine, sine });
            for (std::size_t channel = 0; channel < out.size(); ++channel)
                if (i >= 5000 && previous[channel] <= 0.0f && out[channel] > 0.0f)
                {
                    const auto crossing = static_cast<double>(i - 1) - previous[channel] / (out[channel] - previous[channel]);
                    if (crossings[channel]++ == 0)
                        first[channel] = crossing;
                    last[channel] = crossing;
                }
            previous = out;
        }
        for (std::size_t channel = 0; channel < first.size(); ++channel)
        {
            expect(crossings[channel] > 1, "The one-cent detune voice was missing");
            const auto measured = rate * (crossings[channel] - 1) / (last[channel] - first[channel]);
            const auto cents = 1200.0 * std::log2(measured / note);
            const auto target = channel == 0 ? -1.0 : 1.0;
            expect(std::abs(cents - target) < 0.05, "The one-cent detune drifted on a sustained low note");
        }
    }
}
} // namespace

void runDetuneTests()
{
    pitchAndStereoSpread();
    dryAndLiveChanges();
    fineTuningOnLowNotes();
}
} // namespace cyfrin::test
