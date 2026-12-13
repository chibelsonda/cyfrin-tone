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
void transparentOverdriveDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::transparentGain)] = 18.0f;
        values[index(Param::transparentBlend)] = 100.0f;
        TransparentOverdrive pedal;
        pedal.prepare(rate);
        pedal.configure(values, true);
        expect(pedal.process({ 0.025f, -0.025f }) == Stereo { 0.025f, -0.025f } && pedal.process({}) == Stereo {},
               "Lucent coloured or delayed a transient below its clipping threshold");

        double harmonics = 0.0;
        std::complex<double> third {};
        for (unsigned i = 0; i < rate / 5; ++i)
        {
            const auto phase = 2.0 * std::numbers::pi * 400.0 * i / rate;
            const auto tone = static_cast<float>(0.32 * std::sin(phase));
            const auto wet = pedal.process({ tone, 0.0f });
            expect(wet[1] == 0.0f && std::isfinite(wet[0]), "Lucent leaked or produced non-finite audio");
            if (i >= rate / 10)
            {
                harmonics += std::abs(wet[0] - tone);
                third += static_cast<double>(wet[0]) * std::polar(1.0, -3.0 * phase);
            }
        }
        expect(harmonics / (rate / 10) > 0.09 && 2.0 * std::abs(third) / (rate / 10) > 0.014,
               "Lucent did not compress strong notes and produce measurable harmonics");

        values[index(Param::transparentBlend)] = 0.0f;
        pedal.configure(values, true);
        expect(pedal.process({ 0.7f, -0.8f }) == Stereo { 0.7f, -0.8f },
               "Lucent's zero Blend setting passed part of the clipping signal");
        values[index(Param::transparentTone)] = 6.0f;
        values[index(Param::transparentLevel)] = -6.0f;
        pedal.prepare(rate);
        pedal.configure(values, true);
        double bass = 0.0, treble = 0.0;
        for (unsigned i = 0; i < rate / 5; ++i)
        {
            const auto phase = 2.0 * std::numbers::pi * i / rate;
            const auto output = pedal.process({ 0.02f * static_cast<float>(std::sin(100.0 * phase)),
                                                0.02f * static_cast<float>(std::sin(6000.0 * phase)) });
            if (i >= rate / 10)
            {
                bass += static_cast<double>(output[0]) * output[0];
                treble += static_cast<double>(output[1]) * output[1];
            }
        }
        const auto inputEnergy = (rate / 10) * 0.02 * 0.02 / 2.0;
        expect(std::abs(std::sqrt(bass / inputEnergy) - dbToGain(-6.0f)) < 0.01
               && std::sqrt(treble / bass) > 1.45, "Lucent's Treble shelf or output Level was incorrect");
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::transparentOn)] = 1.0f;
    first[index(Param::transparentLevel)] = -6.0f;
    auto second = first;
    second[index(Param::transparentLevel)] = 6.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::transparentOverdrive) | slotBit(Slot::transparentOverdrive2) };
    Engine engine;
    engine.prepare(48000);
    std::array<float, 1024> input {};
    input[0] = 0.02f;
    engine.processRack(input.data(), nullptr, input.size(), chain.renderValues(first), chain.renderValues(second, 1),
                       chain.order, 120.0, false);
    expect(std::abs(input[Engine::latency] - 0.02f) < 1.0e-6f
           && std::count_if(input.begin(), input.end(), [](float sample) { return sample != 0.0f; }) == 1,
           "Lucent's two rack slots failed to apply independent levels at the existing rack latency");
}

void bluesOverdriveDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 48000u, 96000u, 192000u })
    {
        struct Response
        {
            std::array<std::complex<double>, 3> harmonics {};
            float onset = 0.0f, sustain = 0.0f;
        };
        auto values = defaults();
        values[index(Param::bluesLevel)] = 0.0f;
        const auto response = [&](double frequency, float amplitude)
        {
            BluesOverdrive pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            Response result;
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Briar leaked or produced non-finite audio");
                if (i < rate * 0.003)
                    result.onset = std::max(result.onset, std::abs(output[0]));
                if (i >= 2 * rate / 5)
                {
                    result.sustain = std::max(result.sustain, std::abs(output[0]));
                    for (std::size_t harmonic = 0; harmonic < result.harmonics.size(); ++harmonic)
                        result.harmonics[harmonic] += static_cast<double>(output[0]) * std::polar(1.0, -(harmonic + 1.0) * phase);
                }
            }
            return result;
        };

        const auto quiet = response(400.0, 0.015f);
        const auto loud = response(400.0, 0.25f);
        expect(std::abs(loud.harmonics[0] / quiet.harmonics[0]) < 10.0
               && std::abs(quiet.harmonics[1] / quiet.harmonics[0]) < 0.02
               && std::abs(loud.harmonics[1] / loud.harmonics[0]) > 0.06,
               "Briar failed to respond to strong notes with asymmetric saturation");
        expect(loud.onset > 1.45f * loud.sustain && quiet.onset < 1.2f * quiet.sustain,
               "Briar did not preserve the attack of stronger notes as compression built up");

        values[index(Param::bluesGain)] = 100.0f;
        const auto moreDrive = response(400.0, 0.25f);
        expect(std::abs(moreDrive.harmonics[2] / moreDrive.harmonics[0]) > 0.055,
               "Briar's Drive control failed to add higher harmonics");
        values[index(Param::bluesGain)] = 38.0f;
        values[index(Param::bluesBody)] = 0.0f;
        const auto thin = response(100.0, 0.006f);
        values[index(Param::bluesBody)] = 100.0f;
        const auto full = response(100.0, 0.006f);
        expect(std::abs(full.harmonics[0] / thin.harmonics[0]) > 3.5,
               "Briar's Body control did not drive more low end into clipping");
        values[index(Param::bluesTone)] = 0.0f;
        const auto dark = response(5000.0, 0.006f);
        values[index(Param::bluesTone)] = 100.0f;
        const auto bright = response(5000.0, 0.006f);
        expect(std::abs(bright.harmonics[0] / dark.harmonics[0]) > 2.5,
               "Briar's Tone control did not open the high end");
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::bluesOn)] = 1.0f;
    first[index(Param::bluesLevel)] = -12.0f;
    auto second = first;
    second[index(Param::bluesBody)] = 85.0f;
    second[index(Param::bluesGain)] = 68.0f;
    second[index(Param::bluesLevel)] = -6.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::bluesOverdrive) | slotBit(Slot::bluesOverdrive2) };
    Engine engine;
    engine.prepare(48000);
    BluesOverdrive primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.11f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(left[Engine::latency] > 0.0f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Briar's rack slots did not preserve their individual settings, stereo isolation or rack latency");
}

void midBoostOverdriveDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::midBoostDrive)] = 20.0f;
        values[index(Param::midBoostMids)] = 12.0f;
        values[index(Param::midBoostLevel)] = 0.0f;
        const auto measure = [&](double frequency, float amplitude)
        {
            MidBoostOverdrive pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::complex<double> fundamental {}, third {};
            for (unsigned i = 0; i < rate / 5; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Keystone leaked or produced non-finite audio");
                if (i >= rate / 10)
                {
                    fundamental += static_cast<double>(output[0]) * std::polar(1.0, -phase);
                    third += static_cast<double>(output[0]) * std::polar(1.0, -3.0 * phase);
                }
            }
            return std::array { 20.0 * std::log10(std::abs(fundamental) * 20.0 / (rate * amplitude)),
                                std::abs(third / fundamental) };
        };

        for (const auto centre : { 450.0f, 1600.0f })
        {
            values[index(Param::midBoostFocus)] = centre;
            const auto other = centre == 450.0f ? 1600.0f : 450.0f;
            expect(std::abs(measure(centre, 0.002f)[0] - 12.0) < 0.3
                   && measure(other, 0.002f)[0] < 2.4
                   && std::abs(measure(90, 0.002f)[0]) < 1.0
                   && std::abs(measure(7000, 0.002f)[0]) < 1.3,
                   "Keystone's Focus or Mids changed the full band instead of emphasizing the selected mids");
        }

        values[index(Param::midBoostFocus)] = 800.0f;
        values[index(Param::midBoostDrive)] = 0.0f;
        const auto lowDrive = measure(800, 0.25f);
        values[index(Param::midBoostDrive)] = 100.0f;
        const auto highDrive = measure(800, 0.25f);
        expect(highDrive[0] < lowDrive[0] - 7.0 && highDrive[1] > 4.0 * lowDrive[1]
               && measure(90, 0.25f)[1] < 0.018,
               "Keystone's Drive did not compress and saturate the selected band independently");

        MidBoostOverdrive pedal;
        pedal.prepare(rate);
        values[index(Param::midBoostMids)] = 0.0f;
        pedal.configure(values, true);
        expect(pedal.process({ 0.5f, -0.3f }) == Stereo { 0.5f, -0.3f } && pedal.process({}) == Stereo {},
               "Keystone's zero Mids setting altered the dry path");
        auto previous = 0.0f;
        for (unsigned i = 0; i < rate / 6; ++i)
        {
            if (i % 701 == 0)
            {
                const auto high = (i / 701) % 2 == 0;
                values[index(Param::midBoostFocus)] = high ? 1600.0f : 450.0f;
                values[index(Param::midBoostMids)] = high ? 16.0f : 0.0f;
                values[index(Param::midBoostDrive)] = high ? 100.0f : 0.0f;
                pedal.configure(values, false);
            }
            const auto tone = 0.03f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 550.0 * i / rate));
            const auto output = pedal.process({ tone, 0.0f })[0];
            expect(std::isfinite(output) && std::abs(output - previous) < 0.06f,
                   "Keystone jumped or went unstable during live automation");
            previous = output;
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::midBoostOn)] = 1.0f;
    first[index(Param::midBoostFocus)] = 470.0f;
    first[index(Param::midBoostLevel)] = -7.0f;
    auto second = first;
    second[index(Param::midBoostFocus)] = 1280.0f;
    second[index(Param::midBoostMids)] = 13.0f;
    second[index(Param::midBoostLevel)] = -2.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::midBoostOverdrive) | slotBit(Slot::midBoostOverdrive2) };
    Engine engine;
    engine.prepare(48000);
    MidBoostOverdrive primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.08f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(left[Engine::latency] > 0.0f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Keystone's rack instances lost their independent settings, stereo isolation or timing");
}

void britishDistortionDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, second, third; };
        auto values = defaults();
        values[index(Param::britishLevel)] = 0.0f;
        const auto measure = [&](double frequency, float amplitude)
        {
            BritishDistortion pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, 3> harmonics {};
            for (unsigned i = 0; i < rate / 4; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Redcrest leaked or produced non-finite audio");
                if (i >= 3 * rate / 20)
                    for (std::size_t j = 0; j < harmonics.size(); ++j)
                        harmonics[j] += static_cast<double>(output[0]) * std::polar(1.0, -(j + 1.0) * phase);
            }
            return Response { 20.0 * std::log10(std::abs(harmonics[0]) * 20.0 / (rate * amplitude)),
                              std::abs(harmonics[1] / harmonics[0]), std::abs(harmonics[2] / harmonics[0]) };
        };

        values[index(Param::britishDrive)] = 20.0f;
        values[index(Param::britishTight)] = 0.0f;
        const auto looseBass = measure(80.0, 0.004f);
        const auto looseMid = measure(900.0, 0.004f);
        values[index(Param::britishTight)] = 100.0f;
        expect(looseBass.gainDb - measure(80.0, 0.004f).gainDb > 12.0
               && std::abs(looseMid.gainDb - measure(900.0, 0.004f).gainDb) < 1.3,
               "Redcrest's Tight control did not selectively reduce the low end");
        values[index(Param::britishTone)] = 0.0f;
        const auto dark = measure(5000.0, 0.004f);
        values[index(Param::britishTone)] = 100.0f;
        expect(measure(5000.0, 0.004f).gainDb - dark.gainDb > 10.0,
               "Redcrest's Tone control did not change the treble after clipping");

        values = defaults();
        values[index(Param::britishLevel)] = 0.0f;
        values[index(Param::britishDrive)] = 0.0f;
        const auto lowDrive = measure(550.0, 0.13f);
        values[index(Param::britishDrive)] = 55.0f;
        const auto crunch = measure(550.0, 0.13f);
        expect(crunch.gainDb > lowDrive.gainDb + 7.0 && crunch.second > 0.035 && crunch.third > 0.24
               && lowDrive.third < 0.01, "Redcrest did not respond to Drive with the expected cascaded clipping");

        BritishDistortion pedal;
        pedal.prepare(rate);
        float previous = 0.0f;
        for (unsigned i = 0; i < rate / 8; ++i)
        {
            if (i % 797 == 0)
            {
                const auto position = (i / 797) % 2 == 0 ? 100.0f : 0.0f;
                values[index(Param::britishDrive)] = position;
                values[index(Param::britishTight)] = position;
                values[index(Param::britishTone)] = position;
                pedal.configure(values, false);
            }
            const auto tone = 0.13f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 230.0 * i / rate));
            const auto output = pedal.process({ tone, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.35f,
                   "Redcrest leaked audio or jumped during live parameter changes");
            previous = output[0];
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::britishOn)] = 1.0f;
    first[index(Param::britishLevel)] = -9.0f;
    auto second = first;
    second[index(Param::britishLevel)] = -12.0f;
    second[index(Param::britishTight)] = 86.0f;
    second[index(Param::britishDrive)] = 35.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::britishDistortion) | slotBit(Slot::britishDistortion2) };
    Engine engine;
    engine.prepare(48000);
    BritishDistortion primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.11f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Redcrest's rack instances lost their independent settings, stereo isolation or timing");
}

void hardClipDistortionDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, second, third, mean; };
        auto values = defaults();
        values[index(Param::hardClipLevel)] = 0.0f;
        values[index(Param::hardClipFilter)] = 30.0f;
        const auto measure = [&](double frequency, float amplitude)
        {
            HardClipDistortion pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, 3> harmonics {};
            double sum = 0.0;
            for (unsigned i = 0; i < rate / 2; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ amplitude * static_cast<float>(std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Rivet leaked or produced non-finite audio");
                if (i >= 2 * rate / 5)
                {
                    sum += output[0];
                    for (std::size_t j = 0; j < harmonics.size(); ++j)
                        harmonics[j] += static_cast<double>(output[0]) * std::polar(1.0, -(j + 1.0) * phase);
                }
            }
            return Response { 20.0 * std::log10(std::abs(harmonics[0]) * 20.0 / (rate * amplitude)),
                              std::abs(harmonics[1] / harmonics[0]), std::abs(harmonics[2] / harmonics[0]),
                              sum * 10.0 / rate };
        };

        values[index(Param::hardClipDrive)] = 0.0f;
        const auto clean = measure(450.0, 0.16f);
        values[index(Param::hardClipDrive)] = 75.0f;
        const auto clipped = measure(450.0, 0.16f);
        expect(clean.third < 1.0e-5 && clipped.gainDb > clean.gainDb + 8.0
               && clipped.third > 0.30 && clipped.second < 1.0e-5,
               "Rivet did not preserve the linear region or produce symmetric hard clipping");
        values[index(Param::hardClipAsymmetry)] = 100.0f;
        const auto asymmetric = measure(450.0, 0.16f);
        expect(asymmetric.second > 0.025 && std::abs(asymmetric.mean) < 2.0e-6,
               "Rivet's Asymmetry did not add even harmonics or failed to block DC");

        values[index(Param::hardClipDrive)] = 30.0f;
        values[index(Param::hardClipAsymmetry)] = 0.0f;
        values[index(Param::hardClipFilter)] = 0.0f;
        const auto open = measure(4000.0, 0.003f);
        values[index(Param::hardClipFilter)] = 100.0f;
        expect(open.gainDb - measure(4000.0, 0.003f).gainDb > 39.0,
               "Rivet's Filter did not close the high end");

        HardClipDistortion pedal;
        pedal.prepare(rate);
        float previous = 0.0f;
        for (unsigned i = 0; i < rate / 8; ++i)
        {
            if (i % 839 == 0)
            {
                const auto position = (i / 839) % 2 == 0 ? 0.0f : 100.0f;
                values[index(Param::hardClipDrive)] = 85.0f;
                values[index(Param::hardClipAsymmetry)] = position;
                values[index(Param::hardClipFilter)] = position;
                values[index(Param::hardClipLevel)] = -12.0f;
                pedal.configure(values, false);
            }
            const auto input = 0.16f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 230.0 * i / rate));
            const auto output = pedal.process({ input, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.2f,
                   "Rivet jumped or leaked audio during a Filter and Asymmetry sweep");
            previous = output[0];
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::hardClipOn)] = 1.0f;
    first[index(Param::hardClipLevel)] = -9.0f;
    auto second = first;
    second[index(Param::hardClipLevel)] = -5.0f;
    second[index(Param::hardClipAsymmetry)] = 71.0f;
    second[index(Param::hardClipFilter)] = 18.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::hardClipDistortion) | slotBit(Slot::hardClipDistortion2) };
    Engine engine;
    engine.prepare(48000);
    HardClipDistortion primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.19f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Rivet's rack instances lost their independent settings, stereo separation or timing");
}

void modernDistortionDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::modernLevel)] = 0.0f;
        values[index(Param::modernContour)] = 0.0f;
        values[index(Param::modernPresence)] = 0.0f;
        const auto spectrum = [&]<std::size_t Size>(const std::array<double, Size>& frequencies, auto input)
        {
            ModernDistortion pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::array<std::complex<double>, Size> sums {};
            for (unsigned i = 0; i < rate / 4; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * i / rate;
                const auto output = pedal.process({ static_cast<float>(input(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Gravemark leaked or produced non-finite audio");
                if (i >= 3 * rate / 20)
                    for (std::size_t j = 0; j < sums.size(); ++j)
                        sums[j] += static_cast<double>(output[0]) * std::polar(1.0, -phase * frequencies[j]);
            }
            return sums;
        };
        const auto response = [&](double frequency, double amplitude)
        {
            return spectrum(std::array { frequency, 2.0 * frequency, 3.0 * frequency },
                            [=](double phase) { return amplitude * std::sin(frequency * phase); });
        };
        const auto gain = [&](double frequency, double amplitude)
        {
            return 20.0 * std::log10(std::abs(response(frequency, amplitude)[0]) * 20.0 / (rate * amplitude));
        };

        values[index(Param::modernDrive)] = 35.0f;
        values[index(Param::modernTight)] = 0.0f;
        const auto looseBass = gain(80.0, 0.006);
        const auto looseTreble = gain(1600.0, 0.006);
        values[index(Param::modernTight)] = 100.0f;
        expect(looseBass - gain(80.0, 0.006) > 19.0
               && std::abs(looseTreble - gain(1600.0, 0.006)) < 0.3,
               "Gravemark's Tight control changed the treble instead of the bass voicing");
        values[index(Param::modernDrive)] = 62.0f;
        const auto sidebands = [&]
        {
            const auto sums = spectrum(std::array { 1200.0, 1040.0, 1120.0, 1280.0, 1360.0 },
                [](double phase) { return 0.16 * std::sin(80.0 * phase) + 0.07 * std::sin(1200.0 * phase); });
            double energy = 0.0;
            for (std::size_t i = 1; i < sums.size(); ++i)
                energy += std::norm(sums[i]);
            return 10.0 * std::log10(energy / std::norm(sums[0]));
        };
        const auto tightIntermodulation = sidebands();
        values[index(Param::modernTight)] = 0.0f;
        expect(tightIntermodulation < sidebands() - 30.0,
               "Gravemark's crossover did not reduce bass intermodulation at high Tight");

        values[index(Param::modernTight)] = 58.0f;
        values[index(Param::modernContour)] = -10.0f;
        const auto scooped = gain(820.0, 0.07);
        values[index(Param::modernContour)] = 6.0f;
        expect(std::abs(gain(820.0, 0.07) - scooped - 16.0) < 0.08,
               "Gravemark's Contour did not reach both midrange gain targets");
        values[index(Param::modernContour)] = 0.0f;
        values[index(Param::modernPresence)] = -6.0f;
        const auto dark = gain(4500.0, 0.01);
        const auto darkMid = gain(500.0, 0.01);
        values[index(Param::modernPresence)] = 6.0f;
        expect(gain(4500.0, 0.01) - dark > 5.0 && std::abs(gain(500.0, 0.01) - darkMid) < 0.6,
               "Gravemark's Presence did not adjust the top end independently");
        values[index(Param::modernPresence)] = 0.0f;
        values[index(Param::modernDrive)] = 0.0f;
        const auto lowDrive = response(600.0, 0.12);
        values[index(Param::modernDrive)] = 100.0f;
        const auto highDrive = response(600.0, 0.12);
        expect(std::abs(lowDrive[2] / lowDrive[0]) < 0.14 && std::abs(highDrive[2] / highDrive[0]) > 0.37,
               "Gravemark's Drive did not intensify the upper-band clipping");

        ModernDistortion pedal;
        pedal.prepare(rate);
        auto previous = 0.0f;
        for (unsigned i = 0; i < rate / 10; ++i)
        {
            if (i % 743 == 0)
            {
                const auto high = (i / 743) % 2 == 0;
                values[index(Param::modernTight)] = high ? 100.0f : 0.0f;
                values[index(Param::modernContour)] = high ? 6.0f : -10.0f;
                values[index(Param::modernPresence)] = high ? 6.0f : -6.0f;
                values[index(Param::modernLevel)] = -14.0f;
                pedal.configure(values, false);
            }
            const auto sample = 0.1f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 190.0 * i / rate));
            const auto output = pedal.process({ sample, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.22f,
                   "Gravemark leaked or jumped during a Tight, Contour and Presence sweep");
            previous = output[0];
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::modernOn)] = 1.0f;
    first[index(Param::modernLevel)] = -6.0f;
    auto second = first;
    second[index(Param::modernTight)] = 95.0f;
    second[index(Param::modernContour)] = 4.0f;
    second[index(Param::modernLevel)] = -10.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::modernDistortion) | slotBit(Slot::modernDistortion2) };
    Engine engine;
    engine.prepare(48000);
    ModernDistortion primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.18f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Gravemark's rack instances lost their independent settings, stereo separation or timing");
}

void metalDistortionDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Response { double gainDb, third; };
        auto values = defaults();
        values[index(Param::metalLevel)] = 0.0f;
        values[index(Param::metalScoop)] = 0.0f;
        values[index(Param::metalDrive)] = 20.0f;
        const auto measure = [&](double frequency, double amplitude)
        {
            MetalDistortion pedal;
            pedal.prepare(rate);
            pedal.configure(values, true);
            std::complex<double> fundamental {}, third {};
            for (unsigned i = 0; i < rate / 4; ++i)
            {
                const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
                const auto output = pedal.process({ static_cast<float>(amplitude * std::sin(phase)), 0.0f });
                expect(output[1] == 0.0f && std::isfinite(output[0]), "Slagline leaked or produced non-finite audio");
                if (i >= 3 * rate / 20)
                {
                    fundamental += static_cast<double>(output[0]) * std::polar(1.0, -phase);
                    third += static_cast<double>(output[0]) * std::polar(1.0, -3.0 * phase);
                }
            }
            return Response { 20.0 * std::log10(std::abs(fundamental) * 20.0 / (rate * amplitude)),
                              std::abs(third / fundamental) };
        };
        values[index(Param::metalTight)] = 0.0f;
        const auto looseBass = measure(80.0, 0.0025);
        const auto looseMid = measure(1500.0, 0.0025);
        values[index(Param::metalTight)] = 100.0f;
        expect(looseBass.gainDb - measure(80.0, 0.0025).gainDb > 25.0
               && std::abs(looseMid.gainDb - measure(1500.0, 0.0025).gainDb) < 0.1,
               "Slagline's Tight control did not selectively cut bass before clipping");

        values[index(Param::metalTight)] = 52.0f;
        const auto atLow = measure(300.0, 0.06).gainDb;
        const auto atHigh = measure(1800.0, 0.06).gainDb;
        values[index(Param::metalScoop)] = 18.0f;
        for (const auto centre : { 300.0f, 1800.0f })
        {
            const auto low = centre == 300.0f;
            values[index(Param::metalScoopFrequency)] = centre;
            expect(std::abs(measure(centre, 0.06).gainDb - (low ? atLow : atHigh) + 18.0) < 0.08
                   && std::abs(measure(low ? 1800.0 : 300.0, 0.06).gainDb - (low ? atHigh : atLow)) < 0.7,
                   "Slagline's Mid Frequency and Scoop did not move a selective 18 dB mid cut");
        }
        values[index(Param::metalScoop)] = 0.0f;
        values[index(Param::metalEdge)] = 0.0f;
        const auto dark = measure(5500.0, 0.003);
        const auto darkMid = measure(500.0, 0.003);
        values[index(Param::metalEdge)] = 100.0f;
        expect(measure(5500.0, 0.003).gainDb - dark.gainDb > 8.5
               && std::abs(measure(500.0, 0.003).gainDb - darkMid.gainDb) < 0.5,
               "Slagline's Edge did not open the treble independently");

        values[index(Param::metalDrive)] = 0.0f;
        const auto lowDrive = measure(550.0, 0.08);
        values[index(Param::metalDrive)] = 100.0f;
        const auto highDrive = measure(550.0, 0.08);
        expect(lowDrive.third < 0.03 && highDrive.third > 0.30,
               "Slagline's Drive did not add strong clipping harmonics");

        MetalDistortion pedal;
        pedal.prepare(rate);
        float previous = 0.0f;
        for (unsigned i = 0; i < rate / 10; ++i)
        {
            if (i % 727 == 0)
            {
                const auto high = (i / 727) % 2 == 0;
                values[index(Param::metalTight)] = high ? 100.0f : 0.0f;
                values[index(Param::metalScoopFrequency)] = high ? 1800.0f : 300.0f;
                values[index(Param::metalScoop)] = high ? 18.0f : 0.0f;
                values[index(Param::metalEdge)] = high ? 100.0f : 0.0f;
                values[index(Param::metalLevel)] = -12.0f;
                pedal.configure(values, false);
            }
            const auto input = 0.13f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 230.0 * i / rate));
            const auto output = pedal.process({ input, 0.0f });
            expect(output[1] == 0.0f && std::isfinite(output[0]) && std::abs(output[0] - previous) < 0.22f,
                   "Slagline leaked or jumped during live filter and scoop sweeps");
            previous = output[0];
        }
    }

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::protection)] = 0.0f;
    first[index(Param::metalOn)] = 1.0f;
    first[index(Param::metalLevel)] = -8.0f;
    auto second = first;
    second[index(Param::metalLevel)] = -5.0f;
    second[index(Param::metalScoopFrequency)] = 1310.0f;
    second[index(Param::metalScoop)] = 4.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::metalDistortion) | slotBit(Slot::metalDistortion2) };
    Engine engine;
    engine.prepare(48000);
    MetalDistortion primary, duplicate;
    primary.prepare(48000);
    primary.configure(first, true);
    duplicate.prepare(48000);
    duplicate.configure(second, true);
    std::array<float, 1024> left {}, right {}, expected {};
    left[0] = 0.16f;
    for (std::size_t i = 0; i < left.size() - Engine::latency; ++i)
        expected[Engine::latency + i] = duplicate.process(primary.process({ left[i], 0.0f }))[0];
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                       chain.renderValues(second, true), chain.order, 120.0, false);
    expect(*std::ranges::max_element(left) > 0.02f
           && std::ranges::equal(left, expected, [](float a, float b) { return std::abs(a - b) < 2.0e-6f; })
           && std::ranges::all_of(right, [](float value) { return value == 0.0f; }),
           "Slagline's rack instances lost their independent settings, stereo separation or timing");
}
} // namespace

void runDriveTests()
{
    transparentOverdriveDsp();
    bluesOverdriveDsp();
    midBoostOverdriveDsp();
    britishDistortionDsp();
    hardClipDistortionDsp();
    modernDistortionDsp();
    metalDistortionDsp();
}
} // namespace cyfrin::test
