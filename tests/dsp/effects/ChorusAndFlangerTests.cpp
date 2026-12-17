#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <vector>

namespace cyfrin::test
{
namespace
{
void chorusDsp()
{
    using namespace cyfrin;
    DelayLine line;
    line.prepare(8);
    for (auto i = 0; i < 21; ++i)
        line.push(static_cast<float>(i));
    expect(line.readCubic(2.25f) == 18.75f && line.readCubic(5.5f) == 15.5f,
           "Cubic delay interpolation did not preserve a linear ramp across the ring wrap");

    auto values = defaults();
    values[index(Param::chorusDepth)] = 0;
    values[index(Param::chorusMix)] = 100;
    StereoChorus fixed;
    fixed.prepare(48000);
    fixed.configure(values, true);
    for (auto i = 0; i < 1500; ++i)
    {
        const auto result = fixed.process({ i == 0 ? 0.5f : 0.0f, 0.0f });
        expect(result[1] == 0, "The chorus leaked left input into its right delay line");
        if (i < 672)
            expect(result[0] == 0, "A fixed chorus tap arrived before 14 ms");
        else if (i == 672)
            expect(result[0] > 0.2f, "The chorus did not produce its tap at 14 ms");
    }

    for (const auto rate : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        StereoChorus mono, stereo;
        mono.prepare(rate);
        stereo.prepare(rate);
        values[index(Param::chorusRate)] = 6;
        values[index(Param::chorusDepth)] = 100;
        values[index(Param::chorusWidth)] = 0;
        mono.configure(values, true);
        values[index(Param::chorusWidth)] = 100;
        stereo.configure(values, true);
        float difference = 0, prior = 0;
        for (auto i = 0; i < 8192; ++i)
        {
            if (i == 4096)
            {
                values[index(Param::chorusRate)] = 0.1f;
                values[index(Param::chorusWidth)] = 7;
                values[index(Param::chorusDepth)] = 25;
                stereo.configure(values, false);
            }
            const auto source = 0.35f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 257.0 * i / rate));
            const auto centred = mono.process({ source, source });
            const auto spread = stereo.process({ source, source });
            expect(centred[0] == centred[1], "Zero chorus Width did not align the two modulation phases");
            expect(std::isfinite(spread[0]) && std::isfinite(spread[1]) && std::abs(spread[0] - prior) < 0.15f,
                   "Modulation or automation produced a discontinuity");
            if (i < 4096)
                difference += std::abs(spread[0] - spread[1]);
            prior = spread[0];
        }
        expect(difference > 1.0f, "Full chorus Width did not create stereo motion");
    }
}

void analogChorusDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::analogChorusDepth)] = 0;
    values[index(Param::analogChorusMix)] = 100;
    AnalogChorus fixed;
    fixed.prepare(48000);
    fixed.configure(values, true);
    for (int sample = 0; sample < 900; ++sample)
    {
        const auto out = fixed.process({ sample == 0 ? 0.5f : 0.0f, 0.0f });
        expect(out[1] == 0, "Analog chorus leaked between its independent delay lines");
        if (sample < 384)
            expect(out[0] == 0, "The centered analog chorus tap arrived before 8 ms");
        else if (sample == 384)
            expect(out[0] > 0.03f, "The analog chorus did not produce its 8 ms tap");
    }

    const auto wetEnergy = [&](float frequency, float tone, float amplitude)
    {
        AnalogChorus chorus;
        auto settings = values;
        settings[index(Param::analogChorusTone)] = tone;
        chorus.prepare(48000);
        chorus.configure(settings, true);
        double energy = 0;
        for (int sample = 0; sample < 4800; ++sample)
        {
            const auto wave = amplitude * static_cast<float>(std::sin(2.0 * std::numbers::pi * frequency * sample / 48000.0));
            const auto out = chorus.process({ wave, 0.0f })[0];
            if (sample >= 2400)
                energy += static_cast<double>(out) * out;
        }
        return energy;
    };
    expect(wetEnergy(6000, 100, 0.1f) > 2.0 * wetEnergy(6000, 0, 0.1f)
           && wetEnergy(6000, 100, 0.1f) < 0.65 * wetEnergy(550, 100, 0.1f),
           "Tone did not control the band-limited wet response");
    expect(wetEnergy(550, 100, 1.0f) < 85.0 * wetEnergy(550, 100, 0.1f),
           "The delayed voice did not round off louder peaks");

    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
    {
        AnalogChorus moving, centered;
        moving.prepare(rate);
        centered.prepare(rate);
        auto settings = values;
        centered.configure(settings, true);
        settings[index(Param::analogChorusDepth)] = 100;
        settings[index(Param::analogChorusRate)] = 5;
        moving.configure(settings, true);
        double difference = 0;
        float previous = 0;
        const auto frames = static_cast<int>(rate / 5.0);
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 2)
            {
                settings[index(Param::analogChorusRate)] = 0.12f;
                settings[index(Param::analogChorusDepth)] = 24;
                settings[index(Param::analogChorusTone)] = 100;
                moving.configure(settings, false);
            }
            const auto input = static_cast<float>(0.25 * std::sin(2.0 * std::numbers::pi * 277.0 * frame / rate));
            const auto reference = centered.process({ input, input });
            const auto out = moving.process({ input, input });
            expect(std::isfinite(out[0]) && out[0] == out[1] && std::abs(out[0] - previous) < 0.12f,
                   "Analog chorus automation broke channel alignment or produced a discontinuity");
            if (frame < frames / 2)
                difference += std::abs(out[0] - reference[0]);
            previous = out[0];
        }
        expect(difference > 0.01 * frames, "The analog chorus sweep did not modulate the delayed signal");
        settings[index(Param::analogChorusMix)] = 0;
        moving.configure(settings, true);
        constexpr Stereo dry { 0.19f, -0.23f };
        expect(moving.process(dry) == dry, "Analog chorus Mix at zero colored the dry signal");
    }
}

void dimensionChorusDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::dimensionChorusDepth)] = 0;
    values[index(Param::dimensionChorusWidth)] = 100;
    values[index(Param::dimensionChorusMix)] = 100;
    DimensionChorus fixed;
    fixed.prepare(48000);
    fixed.configure(values, true);
    float firstTap = 0;
    for (int frame = 0; frame <= 540; ++frame)
    {
        const auto out = fixed.process({ frame == 0 ? 0.5f : 0.0f, 0.0f });
        expect(std::abs(out[1]) < 1.0e-7f, "Full dimension Width leaked between input channels");
        if (frame == 0)
            expect(std::abs(out[0] - 0.275f) < 1.0e-6f, "Full dimension Mix lost the retained dry signal");
        else if (frame < 324)
            expect(out[0] == 0, "Dimension chorus produced wet audio before the 6.75 ms tap");
        else if (frame == 324)
            firstTap = out[0];
        else if (frame == 540)
            expect(firstTap > out[0] && out[0] > 0.02f, "Dimension chorus did not produce both delayed voices");
    }

    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
    {
        DimensionChorus wide, centered;
        wide.prepare(rate);
        centered.prepare(rate);
        auto settings = values;
        settings[index(Param::dimensionChorusDepth)] = 100;
        wide.configure(settings, true);
        settings[index(Param::dimensionChorusWidth)] = 0;
        centered.configure(settings, true);
        const auto frames = static_cast<int>(rate / 2.0);
        double difference = 0;
        float previous = 0;
        for (int frame = 0; frame < frames; ++frame)
        {
            if (frame == frames / 2)
            {
                settings[index(Param::dimensionChorusWidth)] = 30;
                settings[index(Param::dimensionChorusDepth)] = 16;
                settings[index(Param::dimensionChorusMix)] = 21;
                wide.configure(settings, false);
            }
            const auto signal = static_cast<float>(0.25 * std::sin(2.0 * std::numbers::pi * 373.0 * frame / rate));
            const auto mono = centered.process({ signal, signal });
            const auto stereo = wide.process({ signal, signal });
            expect(mono[0] == mono[1], "Zero dimension Width did not center the wet signal");
            expect(std::isfinite(stereo[0]) && std::isfinite(stereo[1]) && std::abs(stereo[0] - previous) < 0.09f,
                   "Dimension chorus produced a discontinuity during automation");
            if (frame < frames / 2)
            {
                expect(std::abs((stereo[0] + stereo[1]) * 0.5f - mono[0]) < 1.0e-7f,
                       "Dimension Width changed the mono fold-down");
                difference += std::abs(stereo[0] - stereo[1]);
            }
            previous = stereo[0];
        }
        expect(difference > 0.01 * frames, "Opposing sweeps did not spread a mono source");
        settings[index(Param::dimensionChorusMix)] = 0;
        wide.configure(settings, true);
        constexpr Stereo dry { -0.35f, 0.27f };
        expect(wide.process(dry) == dry, "Dimension Mix at zero changed the stereo dry signal");
    }
}

void throughZeroFlangerDsp()
{
    using namespace cyfrin;
    auto settings = defaults();
    settings[index(Param::throughZeroFlangerRate)] = 0.05f;
    settings[index(Param::throughZeroFlangerWidth)] = 100;
    settings[index(Param::throughZeroFlangerDepth)] = 100;
    settings[index(Param::throughZeroFlangerMix)] = 50;
    for (const auto rate : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto reference = ThroughZeroFlanger::referenceDelay(rate);
        ThroughZeroFlanger sweep;
        sweep.prepare(rate);
        sweep.configure(settings, true);
        std::vector<float> left(2 * reference), right(left.size());
        for (std::size_t i = 0; i < left.size(); ++i)
        {
            const auto input = i == 0 ? 0.5f : 0.0f;
            const auto sample = sweep.process({ input, input });
            left[i] = sample[0];
            right[i] = sample[1];
        }
        const auto first = std::ranges::min_element(left);
        const auto last = std::ranges::min_element(right);
        expect(*first < -0.12f && *last < -0.12f
               && std::abs(static_cast<double>(first - left.begin()) - (static_cast<double>(reference) - rate * 0.0016)) <= 1.0
               && std::abs(static_cast<double>(last - right.begin()) - (static_cast<double>(reference) + rate * 0.0016)) <= 1.0
               && left[reference] == 0.25f && right[reference] == 0.25f,
               "The flanger sweep did not produce taps on both sides of its dry reference");

        auto centered = settings;
        centered[index(Param::throughZeroFlangerDepth)] = 0;
        sweep.reset();
        sweep.configure(centered, true);
        for (std::size_t i = 0; i < 2 * reference; ++i)
            expect(sweep.process({ 0.5f, -0.3f }) == Stereo{}, "Equal taps did not cancel at their crossing");
        sweep.reset();
        for (std::size_t i = 0; i <= reference; ++i)
        {
            constexpr Stereo note { 0.5f, -0.3f };
            const auto sample = sweep.process(i == 0 ? note : Stereo{}, 0.0f);
            expect(sample == (i == reference ? note : Stereo{}), "The flanger bypass changed the dry reference");
        }
        sweep.configure(settings, true);
        float previous = 0;
        for (int i = 0; i < 5000; ++i)
        {
            if (i == 1900)
            {
                centered[index(Param::throughZeroFlangerRate)] = 3;
                centered[index(Param::throughZeroFlangerWidth)] = 10;
                centered[index(Param::throughZeroFlangerMix)] = 80;
                sweep.configure(centered, false);
            }
            const auto input = static_cast<float>(0.25 * std::sin(2.0 * std::numbers::pi * 371.0 * i / rate));
            const auto out = sweep.process({ input, 0.0f });
            if (i > 2 * static_cast<int>(reference))
                expect(std::isfinite(out[0]) && std::abs(out[0] - previous) < 0.10f && out[1] == 0.0f,
                       "Through-zero automation broke continuity or stereo isolation");
            previous = out[0];
        }
    }
}

void throughZeroFlangerRouting()
{
    using namespace cyfrin;
    constexpr auto rate = 48000.0;
    constexpr auto mode = CabinetConvolution::lowLatency;
    const auto reference = ThroughZeroFlanger::referenceDelay(rate);
    constexpr auto flanger = slotBit(Slot::throughZeroFlanger);
    constexpr auto both = flanger | slotBit(Slot::throughZeroFlanger2);
    auto settings = defaults();
    settings[index(Param::input)] = settings[index(Param::output)] = 0;
    settings[index(Param::branchBlend)] = 50;
    settings[index(Param::throughZeroFlangerOn)] = 1;
    settings[index(Param::throughZeroFlangerDepth)] = 0;
    settings[index(Param::throughZeroFlangerMix)] = 25;

    const auto impulse = [&](SlotMask members, bool bypass, float peak)
    {
        auto engine = std::make_unique<Engine>();
        engine->prepareRig(rate, {}, mode);
        RackPlayback playback { RackChain { defaultRackOrder, members, { 0, 1, 1 } } };
        const auto latency = Engine::latencyFor(mode, members, rate);
        std::vector<float> buffer(latency + 100), expected(buffer.size());
        buffer[0] = 0.5f;
        expected[latency] = peak;
        engine->processRack(buffer.data(), nullptr, buffer.size(), settings, defaults(), playback, 120, bypass);
        expect(buffer == expected, "Parallel or host bypass paths did not align with the through-zero reference");
    };
    expect(Engine::latencyFor(mode, both, rate) == Engine::latencyFor(mode) + 2 * reference
           && Engine::latencyFor(mode, {}, rate) == Engine::latencyFor(mode),
           "Reported rig latency did not follow through-zero rack membership");
    impulse(flanger | slotBit(Slot::gate), false, 0.375f);
    impulse(both, false, 0.375f);
    impulse(both, true, 0.5f);

    auto engine = std::make_unique<Engine>();
    engine->prepareRig(rate, {}, mode);
    RackPlayback playback { RackChain { defaultRackOrder, {} } };
    settings[index(Param::throughZeroFlangerMix)] = 0;
    constexpr std::size_t frames = 2048;
    std::array<float, frames> buffer {};
    const auto render = [&](SlotMask members, std::size_t onset)
    {
        playback.chain.included = members;
        buffer = {};
        buffer[1200] = -0.25f;
        engine->processRack(buffer.data(), nullptr, buffer.size(), settings, defaults(), playback, 120, false);
        expect(std::ranges::min_element(buffer) == buffer.begin() + 1200 + onset && buffer[1200 + onset] == -0.25f,
               "Editing through-zero rack membership failed to settle at the new latency");
    };
    render({}, Engine::latencyFor(mode));
    render(flanger, Engine::latencyFor(mode) + reference);
    render({}, Engine::latencyFor(mode));
}

void flangerDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::flangerDepth)] = 0;
    values[index(Param::flangerMix)] = 100;
    const auto atFeedback = [&](float feedback)
    {
        StereoFlanger flanger;
        flanger.prepare(48000);
        values[index(Param::flangerFeedback)] = feedback;
        flanger.configure(values, true);
        std::array<float, 400> impulse {};
        for (std::size_t i = 0; i < impulse.size(); ++i)
        {
            const auto output = flanger.process({ i == 0 ? 0.5f : 0.0f, 0.0f });
            expect(output[1] == 0.0f, "Flanger feedback leaked into the other channel");
            impulse[i] = output[0];
        }
        return impulse;
    };
    const auto noFeedback = atFeedback(0);
    const auto positive = atFeedback(70);
    const auto negative = atFeedback(-70);
    expect(std::all_of(noFeedback.begin(), noFeedback.begin() + 144, [](float sample) { return sample == 0.0f; })
           && noFeedback[144] > 0.2f, "The fixed flanger tap did not arrive at 3 ms");
    expect(positive[288] > noFeedback[288] + 0.08f && negative[288] < noFeedback[288] - 0.08f,
           "Flanger regeneration did not follow the feedback sign");

    values[index(Param::flangerMix)] = 50;
    values[index(Param::flangerFeedback)] = 0;
    const auto response = [&](double hertz)
    {
        StereoFlanger flanger;
        flanger.prepare(48000);
        flanger.configure(values, true);
        double energy = 0;
        for (int i = 0; i < 12000; ++i)
        {
            const auto source = static_cast<float>(0.2 * std::sin(2.0 * std::numbers::pi * hertz * i / 48000.0));
            const auto output = flanger.process({ source, source })[0];
            if (i >= 6000)
                energy += static_cast<double>(output) * output;
        }
        return energy;
    };
    expect(response(500.0 / 3.0) < response(1000.0 / 3.0) * 0.16,
           "Equal wet and dry levels did not form the expected comb-filter notch");

    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
    {
        StereoFlanger flanger;
        flanger.prepare(rate);
        values[index(Param::flangerRate)] = 4;
        values[index(Param::flangerDepth)] = 100;
        values[index(Param::flangerWidth)] = 100;
        values[index(Param::flangerFeedback)] = 70;
        flanger.configure(values, true);
        const auto frames = static_cast<int>(rate * 0.25);
        float stereoEnergy = 0;
        for (int i = 0; i < 3 * frames; ++i)
        {
            if (i == frames / 2)
            {
                values[index(Param::flangerFeedback)] = -70;
                flanger.configure(values, false);
            }
            const auto source = i < frames ? static_cast<float>(0.2 * std::sin(0.024 * i)) : 0.0f;
            const auto output = flanger.process({ source, source });
            expect(std::isfinite(output[0]) && std::isfinite(output[1])
                   && std::abs(output[0]) < 1.2f && std::abs(output[1]) < 1.2f,
                   "Modulated flanger feedback became unstable during automation");
            if (i < frames)
                stereoEnergy += std::abs(output[0] - output[1]);
            if (i >= 2 * frames)
                expect(std::abs(output[0]) < 0.001f && std::abs(output[1]) < 0.001f,
                       "Flanger feedback did not decay when the input stopped");
        }
        expect(stereoEnergy > 1.0f, "The flanger did not create stereo motion");
    }
}
/// Check the two Redvale chorus tap times, unity dry gain, and independent audio channels.
void redvaleChorusDsp()
{
    for (const auto rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        RedvaleChorus chorus;
        chorus.prepare(rate);
        auto values = defaults();
        values[index(Param::redvaleChorusRate)] = 0.1f;
        values[index(Param::redvaleChorusDelay)] = 10.0f;
        values[index(Param::redvaleChorusDepth)] = 2.0f;
        chorus.configure(values, true);
        expect(chorus.process({ 0.2f, 0.0f }) == Stereo { 0.2f, 0.0f },
               "Redvale Chorus changed the simultaneous dry sample");
        std::array<float, 2> tapPeaks {};
        for (auto frame = 1; frame < static_cast<int>(rate * 0.016); ++frame)
        {
            const auto output = chorus.process({});
            const auto milliseconds = 1000.0 * frame / rate;
            expect(output[1] == 0.0f && std::isfinite(output[0]), "Redvale Chorus leaked across channels");
            if (milliseconds < 7.9)
                expect(output[0] == 0.0f, "Redvale Chorus produced a tap before the selected excursion");
            if (milliseconds >= 7.9 && milliseconds < 8.15)
                tapPeaks[0] = std::max(tapPeaks[0], std::abs(output[0]));
            if (milliseconds >= 11.9 && milliseconds < 12.15)
                tapPeaks[1] = std::max(tapPeaks[1], std::abs(output[0]));
        }
        expect(tapPeaks[0] > 0.02f && tapPeaks[1] > 0.02f,
               "The Redvale chorus tap pair missed the two opposite excursions");

        chorus.prepare(rate);
        values[index(Param::redvaleChorusDelay)] = 17.04f;
        values[index(Param::redvaleChorusDepth)] = 3.0f;
        values[index(Param::redvaleChorusWide)] = 1.0f;
        chorus.configure(values, true);
        chorus.process({ 0.2f, 0.0f });
        tapPeaks = {};
        for (auto frame = 1; frame < static_cast<int>(rate * 0.026); ++frame)
        {
            const auto output = chorus.process({});
            const auto ms = 1000.0 * frame / rate;
            if (std::abs(ms - 9.74) < 0.15)
                tapPeaks[0] = std::max(tapPeaks[0], std::abs(output[0]));
            if (std::abs(ms - 24.34) < 0.15)
                tapPeaks[1] = std::max(tapPeaks[1], std::abs(output[0]));
        }
        expect(tapPeaks[0] > 0.02f && tapPeaks[1] > 0.02f, "Wide chorus missed the measured 7.3 ms excursion");

        values[index(Param::redvaleChorusMix)] = 0.0f;
        chorus.configure(values, true);
        expect(chorus.process({ 0.13f, -0.11f }) == Stereo { 0.13f, -0.11f },
               "Redvale Chorus Mix failed to preserve both dry channels");
    }
}
} // namespace

void runChorusAndFlangerTests()
{
    chorusDsp();
    analogChorusDsp();
    dimensionChorusDsp();
    redvaleChorusDsp();
    throughZeroFlangerDsp();
    throughZeroFlangerRouting();
    flangerDsp();
}
} // namespace cyfrin::test
