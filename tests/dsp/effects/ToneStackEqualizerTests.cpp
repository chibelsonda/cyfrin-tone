#include "TestSuites.h"
#include "TestSupport.h"
#include "features/effects/filters/ToneStackEqualizer.h"

#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace cyfrin::test
{
namespace
{
void bandsAndPlot()
{
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto bass = ToneStackEqualizer::response(rate, { 12, 0, 0 });
        const auto middle = ToneStackEqualizer::response(rate, { 0, 12, 0 });
        const auto treble = ToneStackEqualizer::response(rate, { 0, 0, 12 });
        expect(bass.magnitudeDb(rate, 30) > 11.9 && std::abs(bass.magnitudeDb(rate, 155) - 6.0) < 0.01
               && std::abs(bass.magnitudeDb(rate, 2700)) < 0.05,
               "The Bass control did not produce a low shelf at 155 Hz");
        expect(std::abs(middle.magnitudeDb(rate, 750) - 12.0) < 0.01 && middle.magnitudeDb(rate, 350) > 4.0
               && middle.magnitudeDb(rate, 1600) > 4.0, "The Middle control did not produce a broad bell at 750 Hz");
        expect(treble.magnitudeDb(rate, 10000) > 11.8 && std::abs(treble.magnitudeDb(rate, 2700) - 6.0) < 0.01
               && std::abs(treble.magnitudeDb(rate, 155)) < 0.05,
               "The Treble control did not produce a high shelf at 2.7 kHz");

        constexpr ToneStackEqualizer::Controls mixed { 9, -7, 4 };
        const auto plotted = ToneStackEqualizer::response(rate, mixed);
        const auto inverted = ToneStackEqualizer::response(rate, { -mixed.bass, -mixed.middle, -mixed.treble });
        auto values = defaults();
        values[index(Param::toneStackBass)] = mixed.bass;
        values[index(Param::toneStackMiddle)] = mixed.middle;
        values[index(Param::toneStackTreble)] = mixed.treble;
        ToneStackEqualizer effect;
        effect.prepare(rate);
        effect.configure(values, true);
        std::array<float, 8192> impulse {};
        for (std::size_t frame = 0; frame < impulse.size(); ++frame)
        {
            const auto out = effect.process({ frame == 0 ? 1.0f : 0.0f, 0.0f });
            expect(out[1] == 0.0f, "The tone stack leaked into the idle channel");
            impulse[frame] = out[0];
        }
        for (const auto frequency : { 30.0, 155.0, 380.0, 750.0, 1700.0, 2700.0, 10000.0 })
        {
            const auto rotation = std::polar(1.0, -2.0 * std::numbers::pi * frequency / rate);
            auto phase = std::complex<double> { 1.0 };
            auto measured = std::complex<double> {};
            for (const auto tap : impulse)
            {
                measured += static_cast<double>(tap) * phase;
                phase *= rotation;
            }
            const auto gain = plotted.magnitudeDb(rate, frequency);
            expect(std::abs(20.0 * std::log10(std::abs(measured)) - gain) < 0.02,
                   "Crestline's plotted curve differed from its measured response");
            expect(std::abs(gain + inverted.magnitudeDb(rate, frequency)) < 0.01,
                   "Crestline's boost and cut curves were not reciprocal");
        }
    }
}

void smoothAutomation()
{
    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        ToneStackEqualizer effect;
        effect.prepare(rate);
        auto values = defaults();
        float previous = 0;
        const auto length = static_cast<int>(rate / 4.0);
        for (int frame = 0; frame < length; ++frame)
        {
            if (frame % (length / 4) == 0)
            {
                const auto gain = values[index(Param::toneStackBass)] > 0 ? -12.0f : 12.0f;
                values[index(Param::toneStackBass)] = values[index(Param::toneStackTreble)] = gain;
                values[index(Param::toneStackMiddle)] = -gain;
                effect.configure(values, false);
            }
            const auto input = static_cast<float>(0.1 * std::sin(2.0 * std::numbers::pi * 164.0 * frame / rate));
            const auto out = effect.process({ input, 0.0f });
            expect(std::isfinite(out[0]) && out[1] == 0 && std::abs(out[0] - previous) < 0.09f,
                   "Tone stack automation caused a discontinuity or channel leak");
            previous = out[0];
        }
        effect.configure(defaults(), true);
        constexpr Stereo dry { 0.23f, -0.41f };
        expect(effect.process(dry) == dry, "Neutral tone stack controls changed the signal");
    }
}
} // namespace

void runToneStackEqualizerTests()
{
    bandsAndPlot();
    smoothAutomation();
}
} // namespace cyfrin::test
