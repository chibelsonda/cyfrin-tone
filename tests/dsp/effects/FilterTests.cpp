#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>

namespace cyfrin::test
{
namespace
{
void parametricEqResponse()
{
    using namespace cyfrin;
    struct Settings { float frequency, gain, q; };
    constexpr std::array settings { Settings { 60.0f, 18.0f, 6.0f }, Settings { 1200.0f, -12.0f, 0.8f },
                                   Settings { 10000.0f, 10.0f, 0.3f } };
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        for (const auto [frequency, gain, q] : settings)
        {
            Equalizer equalizer;
            equalizer.prepare(rate);
            auto values = defaults();
            values[index(Param::eqFrequency)] = frequency;
            values[index(Param::eqGain)] = gain;
            values[index(Param::eqQ)] = q;
            equalizer.configure(values, true);
            const auto coefficients = PeakingFilter::design(rate, frequency, q, gain);
            const std::array probes { 0.75 * frequency, static_cast<double>(frequency),
                                      std::min(1.3 * frequency, 0.48 * rate) };
            std::array<std::complex<double>, probes.size()> turns {}, response {}, rotation {};
            rotation.fill(1.0);
            for (std::size_t i = 0; i < probes.size(); ++i)
                turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
            for (unsigned frame = 0; frame < rate; ++frame)
            {
                const auto sample = equalizer.process({ frame == 0 ? 1.0f : 0.0f, 0.0f });
                for (std::size_t i = 0; i < probes.size(); ++i)
                {
                    response[i] += rotation[i] * static_cast<double>(sample[0]);
                    rotation[i] *= turns[i];
                }
            }
            for (std::size_t i = 0; i < probes.size(); ++i)
            {
                const auto plotted = coefficients.magnitudeDb(rate, probes[i]);
                const auto measured = 20.0 * std::log10(std::abs(response[i]));
                expect(std::isfinite(plotted) && std::abs(plotted - measured) < 0.15,
                       "Vector's frequency response disagreed with its rendered audio");
            }
        }
    }
    constexpr double rate = 48000.0;
    constexpr float centre = 1200.0f, gain = 12.0f;
    const auto wide = PeakingFilter::design(rate, centre, 0.3f, gain);
    const auto narrow = PeakingFilter::design(rate, centre, 6.0f, gain);
    expect(std::abs(wide.magnitudeDb(rate, centre) - narrow.magnitudeDb(rate, centre)) < 0.02
           && wide.magnitudeDb(rate, 1800.0) > narrow.magnitudeDb(rate, 1800.0) + 6.0,
           "Vector's graph did not narrow its response as Q increased");
}

template<class Equalizer>
void graphicEqualizerDsp()
{
    using namespace cyfrin;
    Equalizer equalizer;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto values = defaults();
        equalizer.prepare(rate);
        equalizer.configure(values, true);
        const Stereo input { 0.23f, -0.13f };
        for (int frame = 0; frame < 256; ++frame)
            expect(equalizer.process(input) == input, "The flat graphic EQ changed the signal");

        for (const auto band : Equalizer::bands)
        {
            if (!PeakingStage::supports(rate, band.frequency))
            {
                equalizer.prepare(rate);
                values[index(band.parameter)] = 12.0f;
                equalizer.configure(values, true);
                for (int frame = 0; frame < 256; ++frame)
                    expect(equalizer.process(input) == input, "An out-of-range graphic EQ band changed the signal");
                values[index(band.parameter)] = 0.0f;
                continue;
            }
            const auto turn = std::polar(1.0, -2.0 * std::numbers::pi * band.frequency / rate);
            const auto warpedFrequency = prewarpFrequency(rate, band.frequency);
            for (const auto gain : { -12.0f, 12.0f })
            {
                equalizer.prepare(rate);
                values[index(band.parameter)] = gain;
                equalizer.configure(values, true);
                auto rotation = std::complex<double> { 1.0 };
                std::complex<double> response {};
                const auto length = band.frequency < 100.0f ? rate / 3 : rate / 8;
                for (unsigned frame = 0; frame < length; ++frame)
                {
                    const auto sample = equalizer.process({ frame == 0 ? 1.0f : 0.0f, 0.0f });
                    expect(sample[1] == 0.0f, "A graphic EQ band leaked into the opposite channel");
                    response += rotation * static_cast<double>(sample[0]);
                    rotation *= turn;
                }
                const auto measured = 20.0 * std::log10(std::abs(response));
                const auto plotted = PeakingStage::response(rate, band.frequency, Equalizer::q, gain).magnitudeDb(warpedFrequency);
                expect(std::abs(measured - gain) < 0.08 && std::abs(measured - plotted) < 0.02,
                       "Graphic EQ centre gain or plotted response differs from its measured response");
            }
            values[index(band.parameter)] = 0.0f;
        }

        equalizer.prepare(rate);
        equalizer.configure(values, true);
        float previous = 0.0f;
        for (unsigned frame = 0; frame < rate / 4; ++frame)
        {
            if (frame == rate / 16 || frame == rate / 8)
            {
                for (const auto band : Equalizer::bands)
                    values[index(band.parameter)] = frame == rate / 16 ? 12.0f : -12.0f;
                equalizer.configure(values, false);
            }
            const auto sample = 0.04f * std::sin(static_cast<float>(2.0 * std::numbers::pi * 93.0 * frame / rate));
            const auto output = equalizer.process({ sample, -sample });
            expect(std::isfinite(output[0]) && std::abs(output[0]) < 0.8f
                   && std::abs(output[0] - previous) < 0.04f && output[0] == -output[1],
                   "Graphic EQ gain changes broke stereo symmetry or produced a discontinuity");
            previous = output[0];
        }
    }
}

void tenBandSampleRateChange()
{
    using namespace cyfrin;
    auto controls = defaults();
    controls[index(Param::tenBandEq16k)] = 12.0f;
    TenBandEqualizer equalizer;
    equalizer.prepare(32000.0);
    equalizer.configure(controls, true);
    const Stereo input { 1.0f, -0.5f };
    expect(equalizer.process(input) == input, "Ridgeline processed the 16 kHz band at Nyquist");
    equalizer.prepare(44100.0);
    equalizer.configure(controls, true);
    const auto output = equalizer.process(input);
    expect(output[0] > 1.2f && output[1] == -0.5f * output[0],
           "Ridgeline did not reapply the saved 16 kHz gain after a sample-rate change");
}

template<cyfrin::PassBand Pass, class Filter>
void passFilterDsp(cyfrin::Param cutoffParam, cyfrin::Param slopeParam)
{
    using namespace cyfrin;
    Filter filter;
    constexpr bool high = Pass == PassBand::high;
    const auto cutoffs = high ? std::array { 20.0f, 160.0f, 2000.0f } : std::array { 120.0f, 800.0f, 10000.0f };
    const std::array ratios = high ? std::array { 0.25, 0.5, 1.0, 4.0 } : std::array { 4.0, 2.0, 1.0, 0.25 };
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto values = defaults();
        for (const auto cutoff : cutoffs)
        {
            values[index(cutoffParam)] = cutoff;
            // Probe octaves on the prewarped axis so the stopband remains below Nyquist.
            std::array<double, ratios.size()> probes {};
            for (std::size_t i = 0; i < probes.size(); ++i)
                probes[i] = std::atan(ratios[i] * prewarpFrequency(rate, cutoff)) * rate / std::numbers::pi;
            std::array<std::complex<double>, probes.size()> turns {};
            for (std::size_t i = 0; i < probes.size(); ++i)
                turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
            for (const auto steep : { false, true })
            {
                filter.prepare(rate);
                values[index(slopeParam)] = steep ? 1.0f : 0.0f;
                filter.configure(values, true);
                const auto plot = ButterworthResponse::design(rate, cutoff, steep, Pass);
                std::array<std::complex<double>, probes.size()> rotation {}, sums {};
                rotation.fill(1.0);
                for (unsigned frame = 0; frame < rate / 3; ++frame)
                {
                    const auto output = filter.process({ frame == 0 ? 1.0f : 0.0f, 0.0f });
                    expect(output[1] == 0.0f, "The pass filter leaked into the opposite channel");
                    for (std::size_t i = 0; i < probes.size(); ++i)
                    {
                        sums[i] += rotation[i] * static_cast<double>(output[0]);
                        rotation[i] *= turns[i];
                    }
                }
                std::array<double, probes.size()> measured {};
                for (std::size_t i = 0; i < probes.size(); ++i)
                {
                    measured[i] = 20.0 * std::log10(std::abs(sums[i]));
                    const auto plotted = plot.magnitudeDb(prewarpFrequency(rate, probes[i]));
                    expect(std::abs(plotted - measured[i]) < 0.08, "The filter's plotted response differed from its impulse");
                }
                expect(std::abs(measured[2] + 3.0103) < 0.02 && std::abs(measured[3]) < 0.03,
                       "The filter did not reach its specified cutoff or unity passband");
                expect(std::abs((measured[1] - measured[0]) - ButterworthResponse::slopeDbPerOctave(steep)) < 0.32,
                       "The filter's measured stopband slope differed from its setting");
            }
        }

        values[index(cutoffParam)] = cutoffs.front();
        values[index(slopeParam)] = 0;
        filter.prepare(rate);
        filter.configure(values, true);
        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 2; ++frame)
        {
            if (frame == rate / 8 || frame == rate / 4)
            {
                values[index(cutoffParam)] = frame == rate / 8 ? cutoffs.back() : cutoffs.front();
                values[index(slopeParam)] = frame == rate / 8 ? 1.0f : 0.0f;
                filter.configure(values, false);
            }
            const auto sample = 0.13f * std::sin(static_cast<float>(2.0 * std::numbers::pi * 190.0 * frame / rate));
            const auto output = filter.process({ sample, -sample });
            expect(std::abs(output[0]) < 0.35f && std::abs(output[0] - previous[0]) < 0.03f
                   && output[0] == -output[1], "A filter cutoff or slope change was unstable or discontinuous");
            previous = output;
        }
        Stereo dc {};
        for (unsigned frame = 0; frame < rate / 3; ++frame)
            dc = filter.process({ 0.3f, -0.15f });
        const Stereo expected = high ? Stereo {} : Stereo { 0.3f, -0.15f };
        expect(std::abs(dc[0] - expected[0]) < 1.0e-6f && std::abs(dc[1] - expected[1]) < 1.0e-6f,
               "The filter's DC response differed from its passband");
    }
}

void wahDsp()
{
    using namespace cyfrin;
    Wah pedal;
    auto settings = defaults();
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        for (const auto position : { 0.0f, 50.0f, 100.0f })
        {
            pedal.prepare(rate);
            settings[index(Param::wahPosition)] = position;
            pedal.configure(settings, true);
            const auto response = WahResponse::design(rate, position);
            const auto expectedCentre = std::array { 350.0, std::sqrt(350.0 * 2200.0), 2200.0 }
                [static_cast<std::size_t>(position / 50.0f)];
            expect(std::abs(response.centreHz - expectedCentre) < 0.01, "Cinder's sweep endpoints or midpoint shifted");
            const std::array probes { expectedCentre * 0.5, expectedCentre, expectedCentre * 2.0 };
            std::array<std::complex<double>, probes.size()> turns {}, rotation {}, sums {};
            rotation.fill(1.0);
            for (std::size_t i = 0; i < probes.size(); ++i)
                turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
            for (unsigned frame = 0; frame < rate / 8; ++frame)
            {
                const auto sample = pedal.process({ 0.0f, frame == 0 ? 1.0f : 0.0f });
                expect(sample[0] == 0.0f, "Cinder leaked into the opposite channel");
                for (std::size_t i = 0; i < probes.size(); ++i)
                {
                    sums[i] += rotation[i] * static_cast<double>(sample[1]);
                    rotation[i] *= turns[i];
                }
            }
            for (std::size_t i = 0; i < probes.size(); ++i)
            {
                const auto gain = 20.0 * std::log10(std::abs(sums[i]));
                expect(std::abs(gain - response.magnitudeDb(rate, probes[i])) < 0.03,
                       "Cinder's plotted response differed from its measured impulse response");
            }
            expect(std::abs(std::abs(sums[1]) - 1.25) < 0.001 && std::abs(sums[0]) < 0.26 && std::abs(sums[2]) < 0.26,
                   "Cinder's resonance or out-of-band rejection changed");
        }

        pedal.prepare(rate);
        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 2; ++frame)
        {
            if (frame % (rate / 40) == 0)
            {
                settings[index(Param::wahPosition)] = 100.0f - settings[index(Param::wahPosition)];
                pedal.configure(settings, false);
            }
            const auto sample = 0.1f * std::sin(static_cast<float>(2.0 * std::numbers::pi * 800.0 * frame / rate));
            const auto output = pedal.process({ sample, -sample });
            expect(std::abs(output[0]) < 0.22f && std::abs(output[0] - previous[0]) < 0.035f && output[0] == -output[1],
                   "Cinder's fast automation produced a discontinuity or unstable response");
            previous = output;
        }
        for (unsigned frame = 0; frame < rate / 8; ++frame)
            previous = pedal.process({ 0.3f, -0.15f });
        expect(std::abs(previous[0]) < 1.0e-6f && std::abs(previous[1]) < 1.0e-6f, "Cinder passed DC");
    }
}

void autoWahDsp()
{
    using namespace cyfrin;
    AutoWah pedal;
    AutoWah slower;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto settings = defaults();
        pedal.prepare(rate);
        const auto hold = [rate](AutoWah& effect, Stereo input, unsigned milliseconds)
        {
            Stereo output {};
            for (unsigned frame = 0; frame < rate * milliseconds / 1000; ++frame)
                output = effect.process(input);
            return output;
        };
        hold(pedal, {}, 50);
        expect(pedal.position() == 0.0f, "Glint opened in silence");
        hold(pedal, { 0.02f, 0.0f }, 300);
        const auto quiet = pedal.position();
        expect(quiet > 28.0f && quiet < 35.0f, "Glint sensitivity did not reflect a quiet pick");
        hold(pedal, { 0.3f, 0.0f }, 100);
        expect(pedal.position() > 99.0f, "Glint did not open for a strong pick");
        hold(pedal, {}, 1200);
        expect(pedal.position() < 0.2f, "Glint did not return to its heel after a note");

        pedal.prepare(rate);
        slower.prepare(rate);
        settings[index(Param::autoWahSensitivity)] = 50.0f;
        settings[index(Param::autoWahRange)] = 60.0f;
        settings[index(Param::autoWahAttack)] = 2.0f;
        settings[index(Param::autoWahRelease)] = 45.0f;
        pedal.configure(settings, true);
        settings[index(Param::autoWahAttack)] = 45.0f;
        settings[index(Param::autoWahRelease)] = 550.0f;
        slower.configure(settings, true);
        hold(pedal, { 0.1f, 0.0f }, 12);
        hold(slower, { 0.0f, 0.1f }, 12);
        expect(pedal.position() > slower.position() + 20.0f, "Glint attack did not change how fast the sweep opened");
        hold(pedal, { 0.1f, 0.0f }, 350);
        hold(slower, { 0.0f, 0.1f }, 350);
        expect(std::abs(pedal.position() - 60.0f) < 0.01f && std::abs(slower.position() - 60.0f) < 0.01f,
               "Glint exceeded Range or detected the left and right channels differently");
        hold(pedal, {}, 220);
        hold(slower, {}, 220);
        expect(pedal.position() < 3.0f && slower.position() > 50.0f,
               "Glint release did not change how fast the sweep closed");

        pedal.prepare(rate);
        slower.prepare(rate);
        settings = defaults();
        settings[index(Param::autoWahSensitivity)] = 0.0f;
        pedal.configure(settings, true);
        settings[index(Param::autoWahSensitivity)] = 100.0f;
        slower.configure(settings, true);
        hold(pedal, { 0.02f, 0.0f }, 300);
        hold(slower, { 0.02f, 0.0f }, 300);
        expect(pedal.position() < 5.0f && slower.position() > 99.0f, "Glint sensitivity did not change its opening level");

        pedal.prepare(rate);
        settings = defaults();
        settings[index(Param::autoWahRange)] = 50.0f;
        pedal.configure(settings, true);
        hold(pedal, { 0.3f, 0.0f }, 250);
        const auto response = WahResponse::design(rate, pedal.position());
        expect(std::abs(pedal.position() - 50.0f) < 0.01f, "Glint did not report the resonator position");
        double inSquare = 0.0, outSquare = 0.0;
        for (unsigned frame = 0; frame < rate / 4; ++frame)
        {
            const auto tone = 0.004f * static_cast<float>(std::sin(2.0 * std::numbers::pi * response.centreHz * frame / rate));
            const auto output = pedal.process({ 0.3f, tone });
            if (frame >= rate / 8)
            {
                inSquare += tone * tone;
                outSquare += output[1] * output[1];
            }
            expect(std::abs(output[0]) < 1.0e-6f, "Glint leaked audio between channels");
        }
        const auto gain = 10.0 * std::log10(outSquare / inSquare);
        expect(std::abs(gain - response.magnitudeDb(rate, response.centreHz)) < 0.03,
               "Glint filtered at a different frequency from its plot");

        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 4; ++frame)
        {
            if (frame == rate / 8)
            {
                settings[index(Param::autoWahRange)] = 100.0f;
                settings[index(Param::autoWahAttack)] = 2.0f;
                pedal.configure(settings, false);
            }
            const auto tone = 0.08f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 600.0 * frame / rate));
            const auto output = pedal.process({ tone, -tone });
            if (frame > rate / 16)
                expect(std::abs(output[0] - previous[0]) < 0.03f && output[0] == -output[1],
                       "Glint automation introduced a discontinuity or changed stereo balance");
            previous = output;
        }
    }
}

void envelopeFilterDsp()
{
    using namespace cyfrin;
    EnvelopeFilter filter;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto settings = defaults();
        settings[index(Param::envelopeFilterDepth)] = 0.0f;
        settings[index(Param::envelopeFilterCutoff)] = 1000.0f;
        settings[index(Param::envelopeFilterResonance)] = 2.0f;
        constexpr std::array probes { 90.0, 1000.0, 8000.0 };
        std::array<std::complex<double>, probes.size()> turns {};
        for (std::size_t i = 0; i < probes.size(); ++i)
            turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
        for (const auto mode : { ResonantMode::lowPass, ResonantMode::bandPass, ResonantMode::highPass })
        {
            filter.prepare(rate);
            settings[index(Param::envelopeFilterMode)] = static_cast<float>(index(mode));
            filter.configure(settings, true);
            const auto plot = ResonantResponse::design(rate, 1000.0f, 2.0f, mode);
            std::array<std::complex<double>, probes.size()> rotation {}, sums {};
            rotation.fill(1.0);
            for (unsigned frame = 0; frame < rate / 8; ++frame)
            {
                const auto output = filter.process({ frame == 0 ? 1.0f : 0.0f, 0.0f });
                expect(output[1] == 0.0f, "Kestrel leaked into the opposite channel");
                for (std::size_t i = 0; i < probes.size(); ++i)
                {
                    sums[i] += rotation[i] * static_cast<double>(output[0]);
                    rotation[i] *= turns[i];
                }
            }
            for (std::size_t i = 0; i < probes.size(); ++i)
                expect(std::abs(20.0 * std::log10(std::abs(sums[i])) - plot.magnitudeDb(rate, probes[i])) < 0.04,
                       "Kestrel's plotted response differed from its measured impulse response");
            const auto passesBass = std::abs(sums.front()) > 0.98;
            const auto passesTreble = std::abs(sums.back()) > 0.98;
            expect(passesBass == (mode == ResonantMode::lowPass)
                   && passesTreble == (mode == ResonantMode::highPass),
                   "Kestrel passed the wrong frequency range");
            const auto peak = mode == ResonantMode::bandPass ? 1.0 : 2.0;
            expect(std::abs(std::abs(sums[1]) - peak) < 0.005, "Kestrel lost its expected gain at cutoff");
        }

        const auto hold = [rate, &filter](Stereo inputs, unsigned milliseconds)
        {
            for (unsigned frame = 0; frame < rate * milliseconds / 1000; ++frame)
                filter.process(inputs);
        };
        settings = defaults();
        settings[index(Param::envelopeFilterCutoff)] = 400.0f;
        for (const auto depth : { -100.0f, 100.0f })
        {
            filter.prepare(rate);
            settings[index(Param::envelopeFilterDepth)] = depth;
            filter.configure(settings, true);
            hold({}, 30);
            expect(std::abs(filter.cutoff() - 400.0f) < 0.01f, "Kestrel swept in silence");
            hold({ 0.0f, 0.35f }, 300);
            const auto endpoint = depth > 0 ? 3200.0f : 50.0f;
            expect(std::abs(filter.cutoff() / endpoint - 1.0f) < 0.0002f,
                   "Kestrel did not reach its signed sweep endpoint");
            hold({}, 1800);
            expect(std::abs(filter.cutoff() - 400.0f) < 0.35f, "Kestrel did not release to its base cutoff");
        }

        settings[index(Param::envelopeFilterCutoff)] = 4000.0f;
        filter.configure(settings, true);
        hold({ 0.35f, 0.0f }, 300);
        expect(std::abs(filter.cutoff() - 8000.0f) < 0.1f, "Kestrel exceeded its upper cutoff limit");
        settings[index(Param::envelopeFilterCutoff)] = 80.0f;
        settings[index(Param::envelopeFilterDepth)] = -100.0f;
        filter.configure(settings, true);
        hold({ 0.35f, 0.0f }, 300);
        expect(std::abs(filter.cutoff() - 31.25f) < 0.01f, "Kestrel exceeded its lower cutoff limit");

        filter.prepare(rate);
        settings[index(Param::envelopeFilterMode)] = 0.0f;
        settings[index(Param::envelopeFilterDepth)] = 0.0f;
        settings[index(Param::envelopeFilterCutoff)] = 480.0f;
        settings[index(Param::envelopeFilterResonance)] = 4.0f;
        filter.configure(settings, true);
        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 3; ++frame)
        {
            if (frame == rate / 12 || frame == rate / 6)
            {
                settings[index(Param::envelopeFilterMode)] = frame == rate / 12 ? 2.0f : 1.0f;
                settings[index(Param::envelopeFilterResonance)] = 1.4f;
                filter.configure(settings, false);
            }
            const auto tone = 0.08f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 440.0 * frame / rate));
            const auto output = filter.process({ tone, -tone });
            expect(std::abs(output[0]) < 0.4f && std::abs(output[0] - previous[0]) < 0.06f && output[0] == -output[1],
                   "Kestrel mode or resonance automation produced an unstable or discontinuous response");
            previous = output;
        }
    }
}

void resonantFilterDsp()
{
    using namespace cyfrin;
    ResonantFilter filter;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto settings = defaults();
        settings[index(Param::resonantFilterFrequency)] = 1000.0f;
        settings[index(Param::resonantFilterResonance)] = 3.0f;
        constexpr std::array probes { 80.0, 1000.0, 7000.0 };
        std::array<std::complex<double>, probes.size()> turns {};
        for (std::size_t i = 0; i < probes.size(); ++i)
            turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
        for (const auto mode : { ResonantMode::lowPass, ResonantMode::bandPass, ResonantMode::highPass, ResonantMode::notch })
        {
            settings[index(Param::resonantFilterMode)] = static_cast<float>(index(mode));
            for (const auto mix : { 0.0f, 50.0f, 100.0f })
            {
                filter.prepare(rate);
                settings[index(Param::resonantFilterMix)] = mix;
                filter.configure(settings, true);
                const auto plot = ResonantResponse::design(rate, 1000.0f, 3.0f, mode, mix);
                std::array<std::complex<double>, probes.size()> rotation {}, sums {};
                rotation.fill(1.0);
                for (unsigned frame = 0; frame < rate / 8; ++frame)
                {
                    const auto impulse = frame == 0 ? 1.0f : 0.0f;
                    const auto output = filter.process({ 0.0f, impulse });
                    expect(output[0] == 0.0f, "Aperture leaked across channels");
                    if (mix == 0.0f)
                        expect(output[1] == impulse, "Aperture's dry blend altered the input");
                    for (std::size_t i = 0; i < probes.size(); ++i)
                    {
                        sums[i] += rotation[i] * static_cast<double>(output[1]);
                        rotation[i] *= turns[i];
                    }
                }
                for (std::size_t i = 0; i < probes.size(); ++i)
                {
                    const auto plotted = plot.magnitudeDb(rate, probes[i]);
                    const auto measured = std::abs(sums[i]);
                    if (plotted < -100.0)
                        expect(measured < 4.0e-6, "Aperture failed to reject the notch frequency");
                    else
                        expect(std::abs(20.0 * std::log10(measured) - plotted) < 0.035,
                               "Aperture's plotted dry/wet response differed from the measured impulse");
                }
                if (mode == ResonantMode::notch)
                    expect(std::abs(std::abs(sums[1]) - (1.0 - mix / 100.0)) < 4.0e-6,
                           "Aperture's notch depth did not follow its dry/wet mix");
            }
        }

        filter.prepare(rate);
        settings[index(Param::resonantFilterFrequency)] = 50.0f;
        settings[index(Param::resonantFilterResonance)] = 6.0f;
        settings[index(Param::resonantFilterMode)] = 0.0f;
        filter.configure(settings, true);
        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 2; ++frame)
        {
            if (frame == rate / 8 || frame == rate / 4)
            {
                const auto first = frame == rate / 8;
                settings[index(Param::resonantFilterFrequency)] = first ? 8000.0f : 50.0f;
                settings[index(Param::resonantFilterMode)] = first ? 3.0f : 2.0f;
                settings[index(Param::resonantFilterMix)] = first ? 30.0f : 100.0f;
                filter.configure(settings, false);
            }
            const auto tone = 0.045f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 680.0 * frame / rate));
            const auto output = filter.process({ tone, -tone });
            expect(std::abs(output[0]) < 0.35f && std::abs(output[0] - previous[0]) < 0.07f && output[0] == -output[1],
                   "Aperture automation produced an unstable or discontinuous response");
            previous = output;
        }
    }
}

void acousticSimulatorDsp()
{
    using namespace cyfrin;
    AcousticSimulator pedal;
    for (const auto rate : { 22050u, 48000u, 192000u })
    {
        auto settings = defaults();
        constexpr std::array probes { 24.0, 91.0, 109.0, 166.0, 212.0, 690.0, 2350.0, 5100.0, 9700.0 };
        std::array<std::complex<double>, probes.size()> turns {};
        for (std::size_t i = 0; i < probes.size(); ++i)
            turns[i] = std::polar(1.0, -2.0 * std::numbers::pi * probes[i] / rate);
        for (const auto voice : { AcousticVoice::concert, AcousticVoice::jumbo })
        {
            for (const auto mix : { 0.0f, 59.0f, 100.0f })
            {
                const auto air = voice == AcousticVoice::concert ? 15.0f : 85.0f;
                settings[index(Param::acousticSimulatorBody)] = 92.0f;
                settings[index(Param::acousticSimulatorAir)] = air;
                settings[index(Param::acousticSimulatorMix)] = mix;
                settings[index(Param::acousticSimulatorVoice)] = static_cast<float>(index(voice));
                pedal.prepare(rate);
                pedal.configure(settings, true);
                const auto response = AcousticSimulator::response(rate, { 92.0f, air, mix, voice });
                std::array<std::complex<double>, probes.size()> rotation {}, sums {};
                rotation.fill(1.0);
                for (unsigned frame = 0; frame < rate / 4; ++frame)
                {
                    const auto impulse = frame == 0 ? 1.0f : 0.0f;
                    const auto output = pedal.process({ impulse, 0.0f });
                    expect(output[1] == 0.0f, "Larkspur leaked audio into the opposite channel");
                    if (mix == 0.0f)
                        expect(output[0] == impulse, "Larkspur's dry signal was coloured");
                    for (std::size_t i = 0; i < probes.size(); ++i)
                    {
                        sums[i] += rotation[i] * static_cast<double>(output[0]);
                        rotation[i] *= turns[i];
                    }
                }
                for (std::size_t i = 0; i < probes.size(); ++i)
                    expect(std::abs(20.0 * std::log10(std::abs(sums[i])) - response.magnitudeDb(rate, probes[i])) < 0.03,
                           "Larkspur's model response did not match its impulse");
            }
        }

        const auto concert = AcousticSimulator::response(rate, { 100.0f, 0.0f, 100.0f, AcousticVoice::concert });
        const auto jumbo = AcousticSimulator::response(rate, { 100.0f, 0.0f, 100.0f, AcousticVoice::jumbo });
        const auto noBody = AcousticSimulator::response(rate, { 0.0f, 0.0f, 100.0f, AcousticVoice::jumbo });
        const auto bright = AcousticSimulator::response(rate, { 100.0f, 100.0f, 100.0f, AcousticVoice::jumbo });
        expect(jumbo.magnitudeDb(rate, 91.0) - concert.magnitudeDb(rate, 91.0) > 1.2,
               "Larkspur's voices did not have distinct low body resonances");
        expect(jumbo.magnitudeDb(rate, 91.0) - noBody.magnitudeDb(rate, 91.0) > 3.5,
               "Larkspur's Body control did not scale the resonances");
        expect(bright.magnitudeDb(rate, 5100.0) - jumbo.magnitudeDb(rate, 5100.0) > 10.9,
               "Larkspur's Air control did not reach its target gain");
        expect(std::abs(bright.magnitudeDb(rate, 91.0) - jumbo.magnitudeDb(rate, 91.0)) < 0.02,
               "Larkspur's Air control altered the low body resonance");

        pedal.prepare(rate);
        Stereo previous {};
        for (unsigned frame = 0; frame < rate / 2; ++frame)
        {
            if (frame == rate / 8 || frame == rate / 4)
            {
                const auto first = frame == rate / 8;
                settings[index(Param::acousticSimulatorVoice)] = first ? 1.0f : 0.0f;
                settings[index(Param::acousticSimulatorBody)] = first ? 100.0f : 0.0f;
                settings[index(Param::acousticSimulatorAir)] = first ? 0.0f : 100.0f;
                settings[index(Param::acousticSimulatorMix)] = first ? 100.0f : 30.0f;
                pedal.configure(settings, false);
            }
            const auto tone = 0.06f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 180.0 * frame / rate));
            const auto output = pedal.process({ tone, -tone });
            expect(std::abs(output[0]) < 0.15f && std::abs(output[0] - previous[0]) < 0.02f && output[0] == -output[1],
                   "Larkspur automation produced a discontinuity or changed stereo balance");
            previous = output;
        }
    }
}
} // namespace

void runFilterTests()
{
    wahDsp();
    autoWahDsp();
    envelopeFilterDsp();
    resonantFilterDsp();
    acousticSimulatorDsp();
    graphicEqualizerDsp<cyfrin::GraphicEqualizer>();
    graphicEqualizerDsp<cyfrin::TenBandEqualizer>();
    parametricEqResponse();
    passFilterDsp<cyfrin::PassBand::high, cyfrin::HighPassFilter>(cyfrin::Param::highPassCutoff,
                                                              cyfrin::Param::highPassSlope);
    passFilterDsp<cyfrin::PassBand::low, cyfrin::LowPassFilter>(cyfrin::Param::lowPassCutoff,
                                                            cyfrin::Param::lowPassSlope);
    tenBandSampleRateChange();
}
} // namespace cyfrin::test
