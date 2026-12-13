#include "TestSuites.h"
#include "TestSupport.h"
#include "features/effects/pitch/DiatonicHarmony.h"
#include "features/effects/pitch/Harmonizer.h"

#include <cmath>
#include <complex>
#include <numbers>

namespace cyfrin::test
{
namespace
{
double frequency(int note)
{
    return 440.0 * std::exp2((note - 69) / 12.0);
}

void diatonicIntervals()
{
    expect(harmonySemitones(60, 0, 0, 0) == 4 && harmonySemitones(62, 0, 0, 0) == 3
           && harmonySemitones(64, 0, 0, 0) == 3, "Major thirds did not vary with the scale degree");
    expect(harmonySemitones(71, 0, 0, 1) == 6 && harmonySemitones(60, 0, 0, 2) == -3
           && harmonySemitones(60, 0, 0, 3) == -7, "Diatonic intervals did not wrap across octaves");
    expect(harmonySemitones(69, 9, 1, 0) == 3 && harmonySemitones(60, 9, 1, 0) == 4
           && !harmonySemitones(61, 9, 1, 0), "Natural minor returned an incorrect or chromatic harmony");
    expect(harmonySemitones(62, 2, 0, 0) == 4 && !harmonySemitones(66, 0, 0, 0),
           "Changing the chosen key did not transpose the scale");
}

double measure(Harmonizer& harmonizer, double rate, int source, int target, std::size_t channel)
{
    const auto frames = static_cast<int>(rate * 0.35);
    const auto warmup = static_cast<int>(rate * 0.12);
    const auto inputHz = frequency(source);
    const auto outputHz = frequency(target);
    std::complex<double> sum {};
    for (int i = 0; i < frames; ++i)
    {
        const auto phase = 2.0 * std::numbers::pi * i / rate;
        const auto in = static_cast<float>(0.18 * std::sin(phase * inputHz));
        Stereo signal {};
        signal[channel] = in;
        const auto out = harmonizer.process(signal);
        expect(std::isfinite(out[channel]), "Harmony produced invalid samples");
        if (i >= warmup)
        {
            expect(out[1 - channel] == 0.0f, "Harmony leaked into an idle channel");
            const auto window = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * (i - warmup) / (frames - warmup));
            sum += static_cast<double>(out[channel]) * window * std::polar(1.0, -phase * outputHz);
        }
    }
    return 4.0 * std::abs(sum) / (frames - warmup);
}

void tracksNotesAndKeyChanges()
{
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
    {
        Harmonizer harmonizer;
        harmonizer.prepare(rate);
        auto values = defaults();
        values[index(Param::harmonyMix)] = 100;
        harmonizer.configure(values, true);
        expect(measure(harmonizer, rate, 60, 64, 0) > 0.12
               && measure(harmonizer, rate, 62, 65, 0) > 0.12,
               "The harmonizer did not follow changing intervals within C major");

        values[index(Param::harmonyKey)] = 2;
        harmonizer.configure(values, false);
        expect(measure(harmonizer, rate, 62, 66, 0) > 0.12,
               "Changing the key did not retune the sustained note's harmony");

        values[index(Param::harmonyKey)] = 9;
        values[index(Param::harmonyScale)] = 1;
        harmonizer.configure(values, false);
        expect(measure(harmonizer, rate, 69, 72, 1) > 0.12,
               "The harmonizer did not follow a right-only source in natural minor");
    }
}

void dryAndChromaticHandling()
{
    constexpr double rate = 48000.0;
    Harmonizer harmonizer;
    harmonizer.prepare(rate);
    auto values = defaults();
    constexpr Stereo dry { 0.23f, -0.35f };
    values[index(Param::harmonyMix)] = 0;
    harmonizer.configure(values, true);
    expect(harmonizer.process(dry) == dry, "Zero Harmony Mix changed the dry input");
    values[index(Param::harmonyMix)] = 100;
    harmonizer.configure(values, true);
    expect(measure(harmonizer, rate, 60, 64, 0) > 0.12, "The chromatic handling test never acquired a harmony");
    for (int frame = 0; frame < 14000; ++frame)
    {
        const auto phase = 2.0 * std::numbers::pi * frame * frequency(66) / rate;
        const Stereo input { static_cast<float>(0.18 * std::sin(phase)), 0.0f };
        const auto output = harmonizer.process(input);
        if (frame > 10000)
            expect(output == input, "A chromatic note was harmonized or attenuated");
    }
}
} // namespace

void runHarmonizerTests()
{
    diatonicIntervals();
    tracksNotesAndKeyChanges();
    dryAndChromaticHandling();
}
} // namespace cyfrin::test
