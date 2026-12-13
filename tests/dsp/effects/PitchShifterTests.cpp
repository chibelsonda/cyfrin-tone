#include "TestSuites.h"
#include "TestSupport.h"
#include "features/effects/pitch/PitchShifter.h"

#include <array>
#include <cmath>
#include <numbers>

namespace cyfrin::test
{
namespace
{
void transpositionAndStereo()
{
    constexpr double note = 293.665;
    constexpr std::array shifts {
        std::array { -12.0f, -50.0f }, std::array { -7.0f, 0.0f }, std::array { 0.0f, 37.0f },
        std::array { 7.0f, 0.0f }, std::array { 12.0f, 50.0f }
    };
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
        for (const auto [semitones, cents] : shifts)
        {
            PitchShifter shifter;
            shifter.prepare(rate);
            auto values = defaults();
            values[index(Param::pitchShiftSemitones)] = semitones;
            values[index(Param::pitchShiftFine)] = cents;
            values[index(Param::pitchShiftMix)] = 100;
            shifter.configure(values, true);
            const auto expected = note * std::exp2((semitones + 0.01 * cents) / 12.0);
            const auto count = static_cast<int>(rate * 0.42);
            float previous = 0;
            double first = -1.0, last = -1.0, energy = 0.0;
            int crossings = 0;
            for (int i = 0; i < count; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * note * i / rate;
                const auto input = static_cast<float>(0.23 * std::sin(phase));
                const auto output = shifter.process({ input, -0.5f * input });
                expect(std::abs(output[1] + 0.5f * output[0]) < 1.0e-6f,
                       "Pitch alignment changed the stereo image or mixed the channels");
                if (i >= count / 4)
                {
                    energy += output[0] * output[0];
                    if (previous <= 0 && output[0] > 0)
                    {
                        const auto crossing = static_cast<double>(i - 1) - previous / (output[0] - previous);
                        if (first < 0)
                            first = crossing;
                        last = crossing;
                        ++crossings;
                    }
                }
                previous = output[0];
            }
            expect(crossings > 2 && energy > 0.01 * count, "The shifted voice was missing or lost too much level");
            const auto measured = rate * (crossings - 1) / (last - first);
            expect(std::abs(measured - expected) < 0.012 * expected,
                   "The pitched output did not follow the semitone and cent settings");
        }
}

void dryAndAutomation()
{
    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        PitchShifter shifter;
        shifter.prepare(rate);
        auto values = defaults();
        constexpr Stereo direct { -0.16f, 0.25f };
        values[index(Param::pitchShiftSemitones)] = 0;
        values[index(Param::pitchShiftMix)] = 100;
        shifter.configure(values, true);
        expect(shifter.process(direct) == direct, "Neutral pitch shift changed or delayed the dry signal");
        values[index(Param::pitchShiftSemitones)] = 12;
        values[index(Param::pitchShiftMix)] = 0;
        shifter.configure(values, true);
        expect(shifter.process(direct) == direct, "Zero Pitch Shifter Mix changed the stereo dry path");

        shifter.prepare(rate);
        values[index(Param::pitchShiftMix)] = 65;
        shifter.configure(values, true);
        const auto duration = static_cast<int>(rate / 4);
        float previous = 0;
        for (int i = 0; i < duration; ++i)
        {
            if (i % (duration / 12) == 0)
            {
                auto& shift = values[index(Param::pitchShiftSemitones)];
                shift = shift > 0.0f ? -12.0f : shift < 0.0f ? 0.0f : 12.0f;
                shifter.configure(values, false);
            }
            const auto input = static_cast<float>(0.17 * std::sin(2.0 * std::numbers::pi * 277.0 * i / rate));
            const auto output = shifter.process({ input, 0.0f });
            expect(std::isfinite(output[0]) && output[1] == 0.0f && std::abs(output[0] - previous) < 0.095f,
                   "Pitch shift automation produced a click or leaked to an idle channel");
            previous = output[0];
        }
    }
}

void aliasFiltering()
{
    constexpr double rate = 48000;
    auto values = defaults();
    values[index(Param::pitchShiftSemitones)] = 12;
    values[index(Param::pitchShiftMix)] = 100;
    const auto energy = [&](double frequency)
    {
        PitchShifter shifter;
        shifter.prepare(rate);
        shifter.configure(values, true);
        double sum = 0;
        for (int i = 0; i < 9600; ++i)
        {
            const auto input = static_cast<float>(0.3 * std::sin(2.0 * std::numbers::pi * frequency * i / rate));
            const auto output = shifter.process({ input, 0.0f })[0];
            if (i >= 4800)
                sum += static_cast<double>(output) * output;
        }
        return sum;
    };
    expect(energy(14400) < 0.001 * energy(440), "The wet anti-alias filter did not suppress out-of-band input");
}
} // namespace

void runPitchShifterTests()
{
    transpositionAndStereo();
    dryAndAutomation();
    aliasFiltering();
}
} // namespace cyfrin::test
