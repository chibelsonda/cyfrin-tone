#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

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
void siliconFuzzDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::siliconFuzzLevel)] = 0.0f;
        const auto decay = [&](float bias)
        {
            SiliconFuzz pedal;
            pedal.prepare(rate);
            auto settings = values;
            settings[index(Param::siliconFuzzBias)] = bias;
            pedal.configure(settings, true);
            std::array<double, 2> energy {};
            for (unsigned i = 0; i < rate; ++i)
            {
                const auto time = static_cast<double>(i) / rate;
                const auto amplitude = 0.19 * std::exp(-time / 0.16);
                const auto input = amplitude * std::sin(2.0 * std::numbers::pi * 400.0 * time);
                const auto output = pedal.process({ static_cast<float>(input), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Quill leaked or produced non-finite audio");
                const auto square = static_cast<double>(output[0]) * output[0];
                if (time >= 0.05 && time < 0.13)
                    energy[0] += square;
                if (time >= 0.70 && time < 0.78)
                    energy[1] += square;
            }
            return std::array { std::sqrt(energy[0] / (0.08 * rate)), std::sqrt(energy[1] / (0.08 * rate)) };
        };
        const auto starved = decay(0.0f);
        const auto sustained = decay(100.0f);
        expect(starved[0] > 0.24 && sustained[0] > 0.35 && starved[1] < 1.0e-6 && sustained[1] > 0.045,
               "Quill's Bias did not turn the note decay from sustained fuzz into gated breakup");

        const auto measure = [&](double frequency, float amplitude)
        {
            SiliconFuzz pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::complex<double> fundamental {}, third {};
            for (unsigned i = 0; i < rate / 3; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f })[0];
                if (i >= rate / 5 && i < 3 * rate / 10)
                {
                    fundamental += static_cast<double>(output) * std::polar(1.0, -phase);
                    third += static_cast<double>(output) * std::polar(1.0, -3.0 * phase);
                }
            }
            return std::array { std::abs(fundamental), std::abs(third / fundamental) };
        };
        values[index(Param::siliconFuzzBias)] = 100.0f;
        values[index(Param::siliconFuzzDrive)] = 0.0f;
        const auto mild = measure(440.0, 0.032f);
        values[index(Param::siliconFuzzDrive)] = 100.0f;
        const auto heavy = measure(440.0, 0.032f);
        expect(mild[1] < 0.03 && heavy[1] > 0.28 && heavy[0] > 3.8 * mild[0],
               "Quill's Fuzz control did not increase the drive and harmonics");
        values[index(Param::siliconFuzzDrive)] = 30.0f;
        values[index(Param::siliconFuzzTone)] = 0.0f;
        const auto mellow = measure(5500.0, 0.002f);
        values[index(Param::siliconFuzzTone)] = 100.0f;
        expect(measure(5500.0, 0.002f)[0] > 2.7 * mellow[0],
               "Quill's Tone did not open the high end");

        const auto recovery = [&](bool priorNote)
        {
            SiliconFuzz pedal;
            pedal.prepare(rate);
            auto settings = defaults();
            settings[index(Param::siliconFuzzBias)] = 40.0f;
            settings[index(Param::siliconFuzzLevel)] = 0.0f;
            pedal.configure(settings, true);
            std::complex<double> weak {};
            for (unsigned i = 0; i < rate / 5; ++i)
            {
                const auto time = static_cast<double>(i) / rate;
                const auto amplitude = time < 0.08 ? (priorNote ? 0.16 : 0.0) : 0.012;
                const auto phase = 2.0 * std::numbers::pi * (time < 0.08 ? 400.0 : 600.0) * time;
                const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f })[0];
                if (time >= 0.09 && time < 0.11)
                    weak += static_cast<double>(output) * std::polar(1.0, -phase);
            }
            return std::abs(weak);
        };
        expect(recovery(true) < 0.22 * recovery(false),
               "Quill's bias circuit did not retain the preceding attack during the weak probe");

        SiliconFuzz pedal;
        pedal.prepare(rate);
        for (unsigned i = 0; i < rate / 15; ++i)
        {
            if (i % 503 == 0)
            {
                values[index(Param::siliconFuzzBias)] = (i / 503) % 2 == 0 ? 0.0f : 100.0f;
                pedal.configure(values, false);
            }
            expect(pedal.process({}) == Stereo {}, "Quill produced a click from a Bias sweep during silence");
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::siliconFuzzOn)] = 1.0f;
    first[index(Param::siliconFuzzLevel)] = -8.0f;
    auto second = first;
    second[index(Param::siliconFuzzLevel)] = -5.0f;
    second[index(Param::siliconFuzzBias)] = 92.0f;
    second[index(Param::siliconFuzzTone)] = 24.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::siliconFuzz) | slotBit(Slot::siliconFuzz2) };
    Engine engine;
    engine.prepare(48000);
    SiliconFuzz primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.13f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Quill's rack instances lost their independent settings, stereo separation or timing");
}

void germaniumFuzzDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double fundamental, second, third; };
        auto values = defaults();
        values[index(Param::germaniumFuzzLevel)] = 0.0f;
        const auto measure = [&](double frequency, double amplitude)
        {
            GermaniumFuzz pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, 3> harmonics {};
            for (unsigned i = 0; i < rate; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto result = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f });
                expect(result[1] == 0.0f && std::isfinite(result[0]), "Patina leaked or produced non-finite audio");
                if (i >= 9 * rate / 10)
                    for (std::size_t j = 0; j < harmonics.size(); ++j)
                        harmonics[j] += static_cast<double>(result[0]) * std::polar(1.0, -(j + 1.0) * phase);
            }
            return Response { std::abs(harmonics[0]) * 20.0 / rate,
                              std::abs(harmonics[1] / harmonics[0]), std::abs(harmonics[2] / harmonics[0]) };
        };
        const auto quiet = measure(440.0, 0.003);
        const auto loud = measure(440.0, 0.11);
        expect(quiet.fundamental > 0.023 && std::hypot(quiet.second, quiet.third) < 0.015
               && std::hypot(loud.second, loud.third) > 0.17,
               "Patina did not clean up without gating the lower input");
        values[index(Param::germaniumFuzzTemperature)] = 10.0f;
        const auto cold = measure(440.0, 0.11);
        values[index(Param::germaniumFuzzTemperature)] = 45.0f;
        const auto warm = measure(440.0, 0.11);
        expect(warm.second > 2.0 * cold.second && warm.third < 0.8 * cold.third,
               "Patina's temperature control did not shift the harmonic balance");

        values[index(Param::germaniumFuzzTemperature)] = 24.0f;
        values[index(Param::germaniumFuzzDrive)] = 0.0f;
        const auto clean = measure(440.0, 0.022);
        values[index(Param::germaniumFuzzDrive)] = 100.0f;
        const auto fuzzy = measure(440.0, 0.022);
        expect(clean.third < 0.01 && fuzzy.third > 0.14 && fuzzy.fundamental > 5.0 * clean.fundamental,
               "Patina's Fuzz did not drive the smooth clipping stage");
        values[index(Param::germaniumFuzzDrive)] = 58.0f;
        values[index(Param::germaniumFuzzTone)] = 0.0f;
        const auto dark = measure(5500.0, 0.001);
        values[index(Param::germaniumFuzzTone)] = 100.0f;
        expect(measure(5500.0, 0.001).fundamental > 2.8 * dark.fundamental,
               "Patina's Tone did not brighten the output");

        GermaniumFuzz pedal;
        pedal.prepare(rate);
        for (unsigned i = 0; i < rate / 15; ++i)
        {
            if (i % 503 == 0)
            {
                values[index(Param::germaniumFuzzTemperature)] = (i / 503) % 2 == 0 ? 10.0f : 45.0f;
                pedal.configure(values, false);
            }
            expect(pedal.process({}) == Stereo {}, "Patina produced a click from a temperature sweep during silence");
        }
    }

    const auto recovery = [](bool priorNote)
    {
        constexpr unsigned rate = 48000;
        GermaniumFuzz pedal;
        pedal.prepare(rate);
        auto values = defaults();
        values[index(Param::germaniumFuzzLevel)] = 0.0f;
        pedal.configure(values, true);
        std::array<std::complex<double>, 2> sum {};
        for (unsigned i = 0; i < 4 * rate; ++i)
        {
            const auto time = static_cast<double>(i) / rate;
            const auto amplitude = time < 1.0 ? (priorNote ? 0.19 : 0.0) : 0.002;
            const auto phase = 2.0 * std::numbers::pi * 400.0 * time;
            const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f })[0];
            if (time >= 1.08 && time < 1.18)
                sum[0] += static_cast<double>(output) * std::polar(1.0, -phase);
            if (time >= 3.80 && time < 3.90)
                sum[1] += static_cast<double>(output) * std::polar(1.0, -phase);
        }
        return std::array { std::abs(sum[0]), std::abs(sum[1]) };
    };
    const auto rested = recovery(false);
    const auto heated = recovery(true);
    expect(heated[0] < 0.93 * rested[0] && std::abs(heated[1] / rested[1] - 1.0) < 0.003,
           "Patina's bias did not shift under sustained playing and recover afterwards");

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::germaniumFuzzOn)] = 1.0f;
    first[index(Param::germaniumFuzzLevel)] = -8.0f;
    auto second = first;
    second[index(Param::germaniumFuzzLevel)] = -5.0f;
    second[index(Param::germaniumFuzzTemperature)] = 42.0f;
    second[index(Param::germaniumFuzzTone)] = 24.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::germaniumFuzz) | slotBit(Slot::germaniumFuzz2) };
    Engine engine;
    engine.prepare(48000);
    GermaniumFuzz primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.13f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Patina's rack instances lost their independent settings, stereo separation or timing");
}

void octaveFuzzDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::octaveFuzzLevel)] = 0.0f;
        const auto measure = [&]<std::size_t Size>(const std::array<double, Size>& frequencies, auto input)
        {
            OctaveFuzz pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, Size> sums {};
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * i / rate;
                const auto output = pedal.process({ static_cast<float>(input(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Halation leaked or produced non-finite audio");
                if (i >= 2 * rate / 5)
                    for (std::size_t j = 0; j < sums.size(); ++j)
                        sums[j] += static_cast<double>(output[0]) * std::polar(1.0, -phase * frequencies[j]);
            }
            std::array<double, Size> amplitudes {};
            for (std::size_t j = 0; j < amplitudes.size(); ++j)
                amplitudes[j] = std::abs(sums[j]) * 20.0 / rate;
            return amplitudes;
        };
        const auto singleNote = [&]
        {
            return measure(std::array { 440.0, 880.0, 1320.0 }, [](double phase) { return 0.12 * std::sin(440.0 * phase); });
        };
        values[index(Param::octaveFuzzMix)] = 0.0f;
        const auto base = singleNote();
        values[index(Param::octaveFuzzMix)] = 50.0f;
        const auto mixed = singleNote();
        values[index(Param::octaveFuzzMix)] = 100.0f;
        const auto octave = singleNote();
        expect(base[0] > 0.65 && base[1] < 1.0e-5 && base[2] > 0.12
               && octave[0] < 1.0e-5 && octave[1] > 0.53 && octave[2] < 1.0e-5,
               "Halation's octave blend did not switch between symmetric fuzz and full-wave doubling");
        expect(std::abs(2.0 * mixed[0] - base[0]) < 1.0e-5 && std::abs(2.0 * mixed[1] - octave[1]) < 1.0e-5,
               "Halation's midpoint was not an equal blend of the two paths");

        const auto intermodulation = [&]
        {
            return measure(std::array { 160.0, 780.0 }, [](double phase)
            {
                return 0.075 * std::sin(310.0 * phase) + 0.075 * std::sin(470.0 * phase);
            });
        };
        const auto octaveIntermodulation = intermodulation();
        values[index(Param::octaveFuzzMix)] = 0.0f;
        const auto baseIntermodulation = intermodulation();
        expect(octaveIntermodulation[0] > 0.35 && octaveIntermodulation[1] > 0.35
               && baseIntermodulation[0] < 1.0e-5 && baseIntermodulation[1] < 1.0e-5,
               "Halation's octave path did not produce the two-note rectifier products");
        const auto highNote = [&]
        {
            return measure(std::array { 5400.0 }, [](double phase) { return 0.005 * std::sin(5400.0 * phase); })[0];
        };
        values[index(Param::octaveFuzzTone)] = 0.0f;
        const auto dark = highNote();
        values[index(Param::octaveFuzzTone)] = 100.0f;
        expect(highNote() > 2.8 * dark, "Halation's Tone did not brighten the output");
        const auto fuzzHarmonic = [&]
        {
            const auto amplitudes = measure(std::array { 440.0, 1320.0 },
                [](double phase) { return 0.08 * std::sin(440.0 * phase); });
            return amplitudes[1] / amplitudes[0];
        };
        values[index(Param::octaveFuzzDrive)] = 0.0f;
        const auto mild = fuzzHarmonic();
        values[index(Param::octaveFuzzDrive)] = 100.0f;
        expect(mild < 0.01 && fuzzHarmonic() > 0.28, "Halation's Fuzz control did not increase the clipping");

        OctaveFuzz pedal;
        pedal.prepare(rate);
        float previous = 0.0f;
        for (unsigned i = 0; i < rate / 10; ++i)
        {
            if (i % 733 == 0)
            {
                const auto high = (i / 733) % 2 == 0;
                values[index(Param::octaveFuzzMix)] = high ? 100.0f : 0.0f;
                values[index(Param::octaveFuzzTone)] = high ? 100.0f : 0.0f;
                values[index(Param::octaveFuzzLevel)] = -12.0f;
                pedal.configure(values, false);
            }
            const auto tone = 0.13f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 250.0 * i / rate));
            const auto output = pedal.process({ tone, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.19f,
                   "Halation leaked or jumped during a live octave sweep");
            previous = output[0];
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::octaveFuzzOn)] = 1.0f;
    first[index(Param::octaveFuzzLevel)] = -8.0f;
    auto second = first;
    second[index(Param::octaveFuzzLevel)] = -5.0f;
    second[index(Param::octaveFuzzMix)] = 83.0f;
    second[index(Param::octaveFuzzTone)] = 24.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::octaveFuzz) | slotBit(Slot::octaveFuzz2) };
    Engine engine;
    engine.prepare(48000);
    OctaveFuzz primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.13f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Halation's rack instances lost their independent settings, stereo separation or timing");
}

void tubeSaturationDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, second, third; };
        auto values = defaults();
        values[index(Param::tubeSaturationLevel)] = 0.0f;
        const auto measure = [&](double frequency, double amplitude)
        {
            TubeSaturation pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, 3> harmonics {};
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Filament leaked or produced non-finite audio");
                if (i >= 2 * rate / 5)
                    for (std::size_t j = 0; j < harmonics.size(); ++j)
                        harmonics[j] += static_cast<double>(output[0]) * std::polar(1.0, -(j + 1.0) * phase);
            }
            return Response { 20.0 * std::log10(std::abs(harmonics[0]) * 20.0 / (rate * amplitude)),
                              std::abs(harmonics[1] / harmonics[0]), std::abs(harmonics[2] / harmonics[0]) };
        };
        const auto quiet = measure(440.0, 0.012);
        const auto loud = measure(440.0, 0.26);
        expect(quiet.second < 0.005 && loud.second > 0.055 && loud.third < 0.025
               && quiet.gainDb - loud.gainDb > 1.4,
               "Filament did not move from gentle gain into even-harmonic saturation");
        values[index(Param::tubeSaturationDrive)] = 60.0f;
        values[index(Param::tubeSaturationSag)] = 0.0f;
        values[index(Param::tubeSaturationBias)] = 0.0f;
        const auto cold = measure(440.0, 0.12);
        values[index(Param::tubeSaturationBias)] = 100.0f;
        const auto hot = measure(440.0, 0.12);
        expect(cold.second > 0.17 && hot.second < 0.065 && cold.third > 0.06,
               "Filament's Bias did not change asymmetry and cutoff");
        values[index(Param::tubeSaturationBias)] = 52.0f;
        values[index(Param::tubeSaturationDrive)] = 0.0f;
        const auto lowDrive = measure(440.0, 0.12);
        values[index(Param::tubeSaturationDrive)] = 100.0f;
        const auto highDrive = measure(440.0, 0.12);
        expect(highDrive.gainDb - lowDrive.gainDb > 17.0 && highDrive.third > 0.11,
               "Filament's Drive did not push the loaded triode into saturation");
        values[index(Param::tubeSaturationDrive)] = 40.0f;
        values[index(Param::tubeSaturationTone)] = 0.0f;
        const auto dark = measure(5500.0, 0.002);
        values[index(Param::tubeSaturationTone)] = 100.0f;
        expect(measure(5500.0, 0.002).gainDb - dark.gainDb > 7.0, "Filament's Tone did not brighten its output");

        TubeSaturation pedal;
        pedal.prepare(rate);
        for (unsigned i = 0; i < rate / 12; ++i)
        {
            if (i % 647 == 0)
            {
                const auto position = (i / 647) % 2 == 0 ? 0.0f : 100.0f;
                values[index(Param::tubeSaturationBias)] = position;
                values[index(Param::tubeSaturationSag)] = position;
                pedal.configure(values, false);
            }
            expect(pedal.process({}) == Stereo {}, "Filament's Bias or Sag sweep produced a click during silence");
        }
    }

    const auto supply = [](float sag, bool burst)
    {
        constexpr unsigned rate = 48000;
        TubeSaturation pedal;
        pedal.prepare(rate);
        auto values = defaults();
        values[index(Param::tubeSaturationDrive)] = 75.0f;
        values[index(Param::tubeSaturationSag)] = sag;
        values[index(Param::tubeSaturationLevel)] = 0.0f;
        pedal.configure(values, true);
        std::array<std::complex<double>, 3> peaks {};
        for (unsigned i = 0; i < rate; ++i)
        {
            const auto time = static_cast<double>(i) / rate;
            const auto amplitude = time < 0.24 ? (burst ? 0.27 : 0.0) : 0.02;
            const auto phase = 2.0 * std::numbers::pi * 400.0 * time;
            const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f })[0];
            const auto basis = std::polar(1.0, -phase);
            if (time >= 0.18 && time < 0.22)
                peaks[0] += static_cast<double>(output) * basis;
            if (time >= 0.27 && time < 0.31)
                peaks[1] += static_cast<double>(output) * basis;
            if (time >= 0.90 && time < 0.94)
                peaks[2] += static_cast<double>(output) * basis;
        }
        return std::array { std::abs(peaks[0]), std::abs(peaks[1]), std::abs(peaks[2]) };
    };
    const auto sagged = supply(100.0f, true);
    const auto rigid = supply(0.0f, true);
    const auto rested = supply(100.0f, false);
    expect(sagged[0] < 0.45 * rigid[0] && sagged[1] < 0.6 * rested[1]
           && std::abs(sagged[2] / rested[2] - 1.0) < 0.01,
           "Filament's compressed supply did not recover after the hard note");

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::tubeSaturationOn)] = 1.0f;
    first[index(Param::tubeSaturationLevel)] = -8.0f;
    auto second = first;
    second[index(Param::tubeSaturationLevel)] = -4.0f;
    second[index(Param::tubeSaturationBias)] = 79.0f;
    second[index(Param::tubeSaturationSag)] = 82.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::tubeSaturation) | slotBit(Slot::tubeSaturation2) };
    Engine engine;
    engine.prepare(48000);
    TubeSaturation primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.20f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Filament's rack instances lost their independent settings, stereo separation or timing");
}

void tapeSaturationDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, third; };
        auto values = defaults();
        values[index(Param::tapeSaturationLevel)] = 0.0f;
        const auto measure = [&](double frequency, double amplitude)
        {
            TapeSaturation pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::complex<double> fundamental {}, third {};
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Oxide leaked or produced non-finite audio");
                if (i >= 3 * rate / 10)
                {
                    fundamental += static_cast<double>(output[0]) * std::polar(1.0, -phase);
                    third += static_cast<double>(output[0]) * std::polar(1.0, -3.0 * phase);
                }
            }
            return Response { 20.0 * std::log10(std::abs(fundamental) * 10.0 / (rate * amplitude)),
                              std::abs(third / fundamental) };
        };
        const auto quiet = measure(440.0, 0.012);
        const auto loud = measure(440.0, 0.48);
        expect(quiet.third < 0.003 && loud.third > 0.09 && quiet.gainDb - loud.gainDb > 1.5,
               "Oxide did not compress louder signals and add odd harmonics");
        values[index(Param::tapeSaturationDrive)] = 0.0f;
        const auto lowDrive = measure(440.0, 0.12);
        values[index(Param::tapeSaturationDrive)] = 100.0f;
        const auto highDrive = measure(440.0, 0.12);
        expect(highDrive.gainDb - lowDrive.gainDb > 18.0 && highDrive.third > 0.10,
               "Oxide's Drive did not raise the recording level into saturation");
        values[index(Param::tapeSaturationDrive)] = 40.0f;
        values[index(Param::tapeSaturationBump)] = 0.0f;
        const auto flatBass = measure(95.0, 0.002).gainDb;
        const auto flatMid = measure(1000.0, 0.002).gainDb;
        values[index(Param::tapeSaturationBump)] = 8.0f;
        expect(std::abs(measure(95.0, 0.002).gainDb - flatBass - 8.0) < 0.1
               && std::abs(measure(1000.0, 0.002).gainDb - flatMid) < 0.2,
               "Oxide's Bump did not selectively boost the low end");
        values[index(Param::tapeSaturationWear)] = 0.0f;
        const auto freshHigh = measure(5500.0, 0.002).gainDb;
        const auto freshBass = measure(120.0, 0.002).gainDb;
        values[index(Param::tapeSaturationWear)] = 100.0f;
        expect(freshHigh - measure(5500.0, 0.002).gainDb > 6.5
               && std::abs(freshBass - measure(120.0, 0.002).gainDb) < 0.1,
               "Oxide's Wear did not soften the high end while preserving bass");

        TapeSaturation pedal;
        pedal.prepare(rate);
        auto historyValues = defaults();
        historyValues[index(Param::tapeSaturationLevel)] = 0.0f;
        pedal.configure(historyValues, true);
        for (unsigned i = 0; i < rate / 800; ++i)
            pedal.process({ 0.32f, -0.32f });
        Stereo idle {};
        for (unsigned i = 0; i < rate / 2; ++i)
            idle = pedal.process({});
        expect(std::abs(idle[0]) < 2.0e-6f && std::abs(idle[1]) < 2.0e-6f,
               "Oxide's output coupling did not remove the resting offset");
        auto historyDifference = 0.0f;
        for (unsigned i = 0; i < rate / 20; ++i)
        {
            const auto phase = 2.0 * std::numbers::pi * 95.0 * i / rate;
            const auto input = static_cast<float>(0.028 * std::sin(phase));
            const auto output = pedal.process({ input, input });
            historyDifference = std::max(historyDifference, std::abs(output[0] - output[1]));
        }
        expect(historyDifference > 0.003f, "Oxide's previous recording polarity did not affect the next quiet note");
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::tapeSaturationOn)] = 1.0f;
    first[index(Param::tapeSaturationDrive)] = 55.0f;
    first[index(Param::tapeSaturationLevel)] = -6.0f;
    auto second = first;
    second[index(Param::tapeSaturationBump)] = 7.0f;
    second[index(Param::tapeSaturationWear)] = 93.0f;
    second[index(Param::tapeSaturationLevel)] = -4.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::tapeSaturation) | slotBit(Slot::tapeSaturation2) };
    Engine engine;
    engine.prepare(48000);
    TapeSaturation primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.20f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Oxide's rack instances lost their independent settings, stereo separation or timing");
}

void cleanCrunchDriveDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, second, third; };
        auto values = defaults();
        values[index(Param::cleanCrunchLevel)] = 0.0f;
        const auto measure = [&](double frequency, double amplitude)
        {
            CleanCrunchDrive pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, 3> harmonics {};
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Daybreak leaked or produced non-finite audio");
                if (i >= 3 * rate / 10)
                    for (std::size_t j = 0; j < harmonics.size(); ++j)
                        harmonics[j] += static_cast<double>(output[0]) * std::polar(1.0, -(j + 1.0) * phase);
            }
            return Response { 20.0 * std::log10(std::abs(harmonics[0]) * 10.0 / (rate * amplitude)),
                              std::abs(harmonics[1] / harmonics[0]), std::abs(harmonics[2] / harmonics[0]) };
        };
        const auto soft = measure(440.0, 0.021);
        const auto hard = measure(440.0, 0.43);
        expect(soft.second < 0.001 && soft.third < 0.001 && hard.second > 0.02 && hard.third > 0.11
               && soft.gainDb - hard.gainDb > 2.3,
               "Daybreak did not keep quiet notes clean and compress harder attacks");

        values[index(Param::cleanCrunchHeadroom)] = 0.0f;
        const auto limited = measure(440.0, 0.23);
        const auto limitedSoft = measure(440.0, 0.021);
        values[index(Param::cleanCrunchHeadroom)] = 100.0f;
        const auto open = measure(440.0, 0.23);
        expect(limited.third > 0.11 && open.third < 0.001 && open.gainDb - limited.gainDb > 3.5
               && std::abs(measure(440.0, 0.021).gainDb - limitedSoft.gainDb) < 0.01,
               "Daybreak's Headroom did not shift the onset of clipping independently of clean gain");

        values[index(Param::cleanCrunchDrive)] = 0.0f;
        const auto lowDriveBass = measure(80.0, 0.002).gainDb;
        const auto lowDriveMid = measure(900.0, 0.002).gainDb;
        values[index(Param::cleanCrunchDrive)] = 100.0f;
        const auto bassBoost = measure(80.0, 0.002).gainDb - lowDriveBass;
        const auto midBoost = measure(900.0, 0.002).gainDb - lowDriveMid;
        expect(bassBoost > 14.0 && midBoost - bassBoost > 5.0,
               "Daybreak's Drive did not apply less feedback gain to bass than mids");

        values[index(Param::cleanCrunchTone)] = 0.0f;
        const auto darkHigh = measure(5200.0, 0.002).gainDb;
        const auto darkBass = measure(100.0, 0.002).gainDb;
        values[index(Param::cleanCrunchTone)] = 100.0f;
        expect(measure(5200.0, 0.002).gainDb - darkHigh > 9.0
               && std::abs(measure(100.0, 0.002).gainDb - darkBass) < 0.1,
               "Daybreak's Tone did not control treble independently of bass");
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::cleanCrunchOn)] = 1.0f;
    first[index(Param::cleanCrunchLevel)] = -6.0f;
    auto second = first;
    second[index(Param::cleanCrunchHeadroom)] = 19.0f;
    second[index(Param::cleanCrunchTone)] = 75.0f;
    second[index(Param::cleanCrunchLevel)] = -9.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::cleanCrunch) | slotBit(Slot::cleanCrunch2) };
    Engine engine;
    engine.prepare(48000);
    CleanCrunchDrive primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.36f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Daybreak's rack instances lost their independent settings, stereo separation or timing");
}
/// Check level, Hi Peak, and the series routing of the two Redvale drive circuits.
void redvaleDriveDsp()
{
    constexpr auto rate = 48000u;
    auto values = defaults();
    values[index(Param::output)] = 0.0f;
    values[index(Param::protection)] = 0.0f;
    values[index(Param::redvaleDriveTwoPeak)] = 1.0f;
    const auto energy = [](const Values& settings)
    {
        RedvaleDrive drive(RedvaleDrive::Voice::two);
        drive.prepare(rate);
        drive.configure(settings, true);
        double power = 0.0;
        for (unsigned i = 0; i < rate / 10; ++i)
        {
            const auto frame = static_cast<float>(0.02 * std::sin(2.0 * std::numbers::pi * 2400.0 * i / rate));
            const auto output = drive.process({ frame, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]), "Redvale Drive II leaked or produced nonfinite audio");
            power += static_cast<double>(output[0]) * output[0];
        }
        return power;
    };
    const auto bright = energy(values);
    values[index(Param::redvaleDriveTwoPeak)] = 0.0f;
    expect(bright > 2.0 * energy(values), "Hi Peak did not lift the Redvale Drive II presence range");
    values[index(Param::redvaleDriveTwoLevel)] = 0.0f;
    expect(energy(values) == 0.0, "Redvale Drive II Level did not mute its output at zero");
    values[index(Param::redvaleDriveTwoLevel)] = 65.0f;
    values[index(Param::redvaleDriveOneOn)] = 1.0f;
    values[index(Param::redvaleDriveTwoOn)] = 1.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::redvaleDriveOne) | slotBit(Slot::redvaleDriveTwo) };
    Engine engine;
    engine.prepare(rate);
    RedvaleDrive first(RedvaleDrive::Voice::one), second(RedvaleDrive::Voice::two);
    first.prepare(rate);
    second.prepare(rate);
    first.configure(values, true);
    second.configure(values, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.14f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = second.process(first.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(values), {}, chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.005f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Redvale drive routing changed the series signal, stereo isolation or timing");
}
} // namespace

void runFuzzAndSaturationTests()
{
    siliconFuzzDsp();
    germaniumFuzzDsp();
    octaveFuzzDsp();
    tubeSaturationDsp();
    tapeSaturationDsp();
    cleanCrunchDriveDsp();
    redvaleDriveDsp();
}
} // namespace cyfrin::test
