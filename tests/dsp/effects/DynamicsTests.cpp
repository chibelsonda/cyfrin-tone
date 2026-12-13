#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <array>
#include <cmath>
#include <memory>
#include <numbers>

namespace cyfrin::test
{
namespace
{
void opticalCompressorDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::optoMix)] = 100.0f;
        values[index(Param::optoMakeup)] = 0.0f;
        const auto probe = [&](double burst, float attack, float threshold)
        {
            OpticalCompressor pedal;
            pedal.prepare(rate);
            values[index(Param::optoAttack)] = attack;
            values[index(Param::optoThreshold)] = threshold;
            pedal.configure(values, true);
            auto frame = 0u;
            const auto hold = [&](double seconds, float peak)
            {
                const auto count = static_cast<unsigned>(std::round(seconds * rate));
                for (unsigned i = 0; i < count; ++i, ++frame)
                {
                    const auto phase = 2.0 * std::numbers::pi * 500.0 * frame / rate;
                    const auto input = static_cast<float>(peak * std::sin(phase));
                    const auto output = pedal.process({ input, -0.25f * input });
                    expect(std::isfinite(output[0]) && output[1] == -0.25f * output[0],
                           "Phosphor did not share gain between stereo channels");
                }
                return pedal.gainReduction();
            };
            return std::array { hold(0.12, 0.015f), hold(0.02, 0.42f), hold(burst - 0.02, 0.42f),
                                hold(0.08, 0.015f), hold(0.20, 0.015f), hold(3.4, 0.015f) };
        };
        const auto brief = probe(0.035, 10.0f, -22.0f);
        const auto sustained = probe(2.0, 10.0f, -22.0f);
        const auto fast = probe(0.02, 3.0f, -22.0f);
        const auto slow = probe(0.02, 40.0f, -22.0f);
        const auto raised = probe(2.0, 10.0f, -13.0f);
        expect(sustained[0] == 0.0f && sustained[2] > 10.0f && raised[2] < 4.0f,
               "Phosphor's Threshold did not separate quiet and loud notes");
        expect(fast[1] > 6.5f && slow[1] < 3.0f, "Phosphor's Attack did not change early gain reduction");
        expect(sustained[2] - sustained[3] > 4.0f && sustained[4] > 2.9f
               && brief[4] < 0.7f && sustained[5] < 0.2f,
               "Phosphor did not recover quickly at first and hold a longer tail after sustained reduction");

        OpticalCompressor wet, blend, dry;
        for (auto* pedal : { &wet, &blend, &dry })
            pedal->prepare(rate);
        values[index(Param::optoThreshold)] = -30.0f;
        wet.configure(values, true);
        values[index(Param::optoMix)] = 0.0f;
        dry.configure(values, true);
        values[index(Param::optoMix)] = 30.0f;
        values[index(Param::optoMakeup)] = 6.0f;
        blend.configure(values, true);
        for (unsigned i = 0; i < rate / 20; ++i)
        {
            constexpr Stereo input { 0.25f, -0.45f };
            const auto compressed = wet.process(input);
            const auto parallel = blend.process(input);
            const auto unprocessed = dry.process(input);
            const auto output = std::lerp(input[1], compressed[1], 0.3f) * dbToGain(6.0f);
            expect(unprocessed == input && compressed[1] <= 0.0f && std::abs(parallel[1] - output) < 1.0e-6f,
                   "Phosphor's Mix or Makeup did not preserve the parallel signal levels");
        }
    }

    Engine engine;
    engine.prepare(48000);
    auto first = defaults();
    first[index(Param::optoOn)] = 1.0f;
    first[index(Param::optoThreshold)] = -31.0f;
    auto second = first;
    second[index(Param::optoThreshold)] = -16.0f;
    second[index(Param::optoMix)] = 0.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::opticalCompressor) | slotBit(Slot::opticalCompressor2) };
    std::array<float, 512> left {}, right {};
    const auto render = [&](bool hostBypass = false)
    {
        left.fill(0.42f);
        right.fill(-0.11f);
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                           chain.renderValues(second, true), chain.order, 120.0, hostBypass);
    };
    for (int block = 0; block < 180; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::opticalCompressor) > 17.0f
           && engine.dynamicsMeterDb(Slot::opticalCompressor2) < 4.0f,
           "Phosphor's two meter readings did not reflect independent rack settings");
    first[index(Param::optoOn)] = 0.0f;
    for (int block = 0; block < 120; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::opticalCompressor) == 0.0f
           && engine.dynamicsMeterDb(Slot::opticalCompressor2) > 5.0f,
           "Phosphor's footswitch did not clear only its own meter");
    render(true);
    expect(engine.dynamicsMeterDb(Slot::opticalCompressor2) == 0.0f,
           "Host bypass did not clear Phosphor's meter");
}

void fetCompressorDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        struct Reading { float reduction, output; };
        auto values = defaults();
        values[index(Param::fetMix)] = 100.0f;
        values[index(Param::fetMakeup)] = 0.0f;
        values[index(Param::fetThreshold)] = -25.0f;
        const auto probe = [&](float ratio, float attack, float release, float loud)
        {
            FetCompressor pedal;
            pedal.prepare(rate);
            values[index(Param::fetRatio)] = ratio;
            values[index(Param::fetAttack)] = attack;
            values[index(Param::fetRelease)] = release;
            pedal.configure(values, true);
            const auto hold = [&](double duration, float level)
            {
                Stereo output {};
                const auto count = static_cast<unsigned>(std::round(rate * duration));
                for (unsigned i = 0; i < count; ++i)
                {
                    output = pedal.process({ level, -level });
                    expect(std::isfinite(output[0]) && output[1] == -output[0],
                           "Latch did not apply linked stereo gain");
                }
                return Reading { pedal.gainReduction(), output[0] };
            };
            return std::array { hold(0.15, 0.015f), hold(0.0005, loud), hold(0.20, loud), hold(0.05, 0.015f) };
        };
        const auto fast = probe(20.0f, 0.05f, 35.0f, 0.5f);
        const auto slowAttack = probe(20.0f, 3.0f, 35.0f, 0.5f);
        const auto slowRelease = probe(20.0f, 0.05f, 750.0f, 0.5f);
        expect(fast[0].reduction == 0.0f && fast[1].reduction > 17.0f && slowAttack[1].reduction < 3.0f
               && std::abs(fast[2].reduction - slowAttack[2].reduction) < 0.05f,
               "Latch's Attack did not catch transients independently of settled gain");
        expect(fast[3].reduction < 4.6f && slowRelease[3].reduction > 16.5f,
               "Latch's Release did not change gain recovery");
        const auto outputIncrease = [&](float ratio)
        {
            const auto low = probe(ratio, 0.35f, 95.0f, 0.20f)[2].output;
            const auto high = probe(ratio, 0.35f, 95.0f, 0.70f)[2].output;
            return 20.0f * std::log10(high / low);
        };
        expect(std::abs(outputIncrease(2.0f) - 5.44f) < 0.2f && std::abs(outputIncrease(8.0f) - 1.36f) < 0.1f,
               "Latch's feedback loop did not settle to the selected compression ratio");
        const auto unity = probe(1.0f, 0.35f, 95.0f, 0.5f);
        expect(unity[2].reduction == 0.0f && unity[2].output == 0.5f,
               "Latch's unity ratio did not pass the input unchanged");

        FetCompressor wet, blend, dry;
        for (auto* pedal : { &wet, &blend, &dry })
            pedal->prepare(rate);
        values = defaults();
        values[index(Param::fetThreshold)] = -30.0f;
        values[index(Param::fetMakeup)] = 0.0f;
        values[index(Param::fetMix)] = 100.0f;
        wet.configure(values, true);
        values[index(Param::fetMix)] = 0.0f;
        dry.configure(values, true);
        values[index(Param::fetMix)] = 30.0f;
        values[index(Param::fetMakeup)] = 6.0f;
        blend.configure(values, true);
        const auto makeup = dbToGain(6.0f);
        for (unsigned i = 0; i < rate / 20; ++i)
        {
            constexpr Stereo input { 0.25f, -0.45f };
            const auto compressed = wet.process(input);
            const auto parallel = blend.process(input);
            const auto unprocessed = dry.process(input);
            const auto expected = std::lerp(input[1], compressed[1], 0.3f) * makeup;
            expect(unprocessed == input && std::abs(parallel[1] - expected) < 1.0e-6f,
                   "Latch's Mix or Makeup did not preserve the parallel signal levels");
        }
    }

    Engine engine;
    engine.prepare(48000);
    auto first = defaults();
    first[index(Param::optoOn)] = 1.0f;
    first[index(Param::optoThreshold)] = -25.0f;
    first[index(Param::optoMix)] = 0.0f;
    first[index(Param::optoMakeup)] = 0.0f;
    first[index(Param::fetOn)] = 1.0f;
    first[index(Param::fetThreshold)] = -31.0f;
    auto second = first;
    second[index(Param::fetThreshold)] = -15.0f;
    const RackChain chain { defaultRackOrder,
                            slotBit(Slot::opticalCompressor) | slotBit(Slot::fetCompressor) | slotBit(Slot::fetCompressor2) };
    std::array<float, 512> left {}, right {};
    const auto render = [&](bool hostBypass = false)
    {
        left.fill(0.42f);
        right.fill(-0.11f);
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                           chain.renderValues(second, true), chain.order, 120.0, hostBypass);
    };
    for (int block = 0; block < 180; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::opticalCompressor) > 12.0f
           && engine.dynamicsMeterDb(Slot::fetCompressor) > 17.0f
           && engine.dynamicsMeterDb(Slot::fetCompressor2) < 2.0f,
           "Latch's per-slot meter readings interfered with another compressor");
    first[index(Param::fetOn)] = 0.0f;
    for (int block = 0; block < 75; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::fetCompressor) == 0.0f && engine.dynamicsMeterDb(Slot::fetCompressor2) > 5.0f,
           "Latch's footswitch did not clear only its own meter");
    render(true);
    expect(engine.dynamicsMeterDb(Slot::opticalCompressor) == 0.0f && engine.dynamicsMeterDb(Slot::fetCompressor2) == 0.0f,
           "Host bypass did not clear both compressor meters");
}

void guitarSustainerDsp()
{
    using namespace cyfrin;
    for (const auto rate : { 22050u, 44100u, 48000u, 96000u, 192000u })
    {
        auto values = defaults();
        values[index(Param::sustainAmount)] = 100.0f;
        const auto measure = [&](float floor, float bloom, float input, double seconds)
        {
            GuitarSustainer pedal;
            pedal.prepare(rate);
            values[index(Param::sustainFloor)] = floor;
            values[index(Param::sustainBloom)] = bloom;
            pedal.configure(values, true);
            const auto frames = static_cast<unsigned>(std::round(rate * seconds));
            for (unsigned i = 0; i < frames; ++i)
                pedal.process({ input, -0.25f * input });
            const auto boost = pedal.gainBoost();
            constexpr Stereo pick { 0.45f, -0.21f };
            expect(pedal.process(pick) == pick && pedal.gainBoost() == 0.0f,
                   "Longleaf carried the previous note's gain boost into a hard pick");
            return boost;
        };
        const auto below = measure(-48.0f, 95.0f, 0.0012f, 0.8);
        const auto near = measure(-66.0f, 95.0f, 0.0012f, 0.8);
        const auto above = measure(-80.0f, 95.0f, 0.0012f, 0.8);
        expect(below == 0.0f && near > 8.0f && near < 9.0f && above > 21.5f && above <= 22.0f,
               "Longleaf's Floor did not taper boost smoothly between quiet input and a dying note");
        expect(measure(-66.0f, 20.0f, 0.008f, 0.05) > 19.0f
               && measure(-66.0f, 420.0f, 0.008f, 0.05) < 3.0f,
               "Longleaf's Bloom did not change how quickly the tail gained level");

        GuitarSustainer pedal, zero;
        pedal.prepare(rate);
        zero.prepare(rate);
        auto neutral = defaults();
        neutral[index(Param::sustainAmount)] = 0.0f;
        zero.configure(neutral, true);
        unsigned lastDry = 0, lastWet = 0;
        for (unsigned i = 0; i < rate * 3; ++i)
        {
            const auto time = static_cast<double>(i) / rate;
            const auto phase = 2.0 * std::numbers::pi * 220.0 * time;
            const auto sample = static_cast<float>(0.42 * std::exp(-time / 0.28) * std::sin(phase));
            const Stereo input { sample, -0.25f * sample };
            const auto output = pedal.process(input);
            expect(std::isfinite(output[0]) && output[1] == -0.25f * output[0]
                   && std::abs(output[0]) >= std::abs(sample) && zero.process(input) == input,
                   "Longleaf cut a fading note, changed stereo balance, or altered the zero-Sustain path");
            if (std::abs(sample) > 0.01f)
                lastDry = i;
            if (std::abs(output[0]) > 0.01f)
                lastWet = i;
        }
        expect(lastWet > lastDry + static_cast<unsigned>(0.34 * rate) && pedal.gainBoost() < 0.01f,
               "Longleaf did not extend a note and then return to unity when it ended");

        neutral[index(Param::sustainLevel)] = -6.0f;
        zero.configure(neutral, true);
        expect(std::abs(zero.process({ 0.5f, 0.0f })[0] - 0.5f * dbToGain(-6.0f)) < 1.0e-6f,
               "Longleaf's Level was coupled to its Sustain control");
    }

    Engine engine;
    engine.prepare(48000);
    auto first = defaults();
    first[index(Param::sustainOn)] = 1.0f;
    first[index(Param::sustainAmount)] = 80.0f;
    first[index(Param::sustainBloom)] = 20.0f;
    auto second = first;
    second[index(Param::sustainFloor)] = -32.0f;
    const RackChain chain { defaultRackOrder, slotBit(Slot::guitarSustainer) | slotBit(Slot::guitarSustainer2) };
    std::array<float, 512> left {}, right {};
    const auto render = [&](bool hostBypass = false)
    {
        left.fill(0.012f);
        right.fill(-0.003f);
        engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(first),
                           chain.renderValues(second, true), chain.order, 120.0, hostBypass);
    };
    for (int block = 0; block < 80; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::guitarSustainer) > 14.0f
           && engine.dynamicsMeterDb(Slot::guitarSustainer2) < 2.0f,
           "Longleaf's duplicate did not publish its own boost");
    first[index(Param::sustainOn)] = 0.0f;
    second[index(Param::sustainFloor)] = -75.0f;
    for (int block = 0; block < 80; ++block)
        render();
    expect(engine.dynamicsMeterDb(Slot::guitarSustainer) == 0.0f && engine.dynamicsMeterDb(Slot::guitarSustainer2) > 14.0f,
           "Longleaf's footswitch did not clear only its own meter");
    render(true);
    expect(engine.dynamicsMeterDb(Slot::guitarSustainer2) == 0.0f, "Host bypass did not clear Longleaf's meter");
}

void expanderDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::expanderThreshold)] = -30;
    values[index(Param::expanderRatio)] = 2;
    values[index(Param::expanderRange)] = 15;
    values[index(Param::expanderRelease)] = 60;
    Expander pedal;
    for (const auto rate : { 22050u, 48000u, 96000u, 192000u })
    {
        pedal.prepare(rate);
        pedal.configure(values, true);
        const auto hold = [&](float decibels)
        {
            const Stereo input { dbToGain(decibels), -0.25f * dbToGain(decibels) };
            Stereo output {};
            for (unsigned i = 0; i < rate; ++i)
                output = pedal.process(input);
            expect(output[1] == -0.25f * output[0], "The expander changed stereo balance");
            return 20.0f * std::log10(output[0] / input[0]);
        };
        expect(std::abs(hold(-18)) < 0.02f, "The expander attenuated a note above threshold");
        expect(std::abs(hold(-30) + 0.75f) < 0.03f, "The expander midpoint did not follow the soft knee");
        expect(std::abs(hold(-36) + 6.0f) < 0.04f, "The expander did not apply the selected ratio below threshold");
        expect(std::abs(hold(-68) + 15.0f) < 0.04f, "The expander did not respect its attenuation range");
        auto unity = values;
        unity[index(Param::expanderRatio)] = 1;
        pedal.configure(unity, false);
        expect(std::abs(hold(-68)) < 0.02f, "The expander 1:1 setting was not unity gain");
        unity = values;
        unity[index(Param::expanderRange)] = 0;
        pedal.configure(unity, false);
        expect(std::abs(hold(-68)) < 0.02f, "Zero range did not disable attenuation");
    }

    constexpr auto rate = 48000u;
    const auto timing = [&](float attackMs, float releaseMs)
    {
        values[index(Param::expanderAttack)] = attackMs;
        values[index(Param::expanderRelease)] = releaseMs;
        pedal.prepare(rate);
        pedal.configure(values, true);
        for (unsigned i = 0; i < 4 * rate; ++i)
            pedal.process({ 0.0001f, 0.0f });
        for (unsigned i = 0; i < rate / 200; ++i)
            pedal.process({ 0.25f, 0.01f });
        const auto onset = pedal.gainReduction();
        for (unsigned i = 0; i < rate / 2; ++i)
            pedal.process({ 0.25f, 0.01f });
        for (unsigned i = 0; i < rate / 10; ++i)
            pedal.process({ 0.0001f, 0.0f });
        return std::array { onset, pedal.gainReduction() };
    };
    const auto fast = timing(0.5f, 25.0f);
    const auto slow = timing(25.0f, 600.0f);
    expect(fast[0] < 0.1f && slow[0] > 8.0f, "Attack did not control how quickly a picked note opens the expander");
    expect(fast[1] > 12.0f && slow[1] < 3.0f, "Release did not control the attenuation trajectory after a note");

    SignalRouting routing;
    routing.restore({ defaultRackOrder, slotBit(Slot::expander) | slotBit(Slot::expander2) });
    auto engine = std::make_unique<Engine>();
    engine->prepare(rate);
    values[index(Param::output)] = values[index(Param::protection)] = 0;
    values[index(Param::expanderOn)] = 1;
    values[index(Param::expanderRelease)] = 25;
    values[index(Param::expanderRange)] = 6;
    auto duplicates = values;
    duplicates[index(Param::expanderRange)] = 14;
    std::array<float, 512> left, right;
    for (int i = 0; i < 40; ++i)
    {
        left.fill(0.001f);
        right.fill(-0.0005f);
        engine->processRack(left.data(), right.data(), left.size(), values, duplicates, routing.audioPlayback(), 120.0, false);
    }
    expect(std::abs(engine->dynamicsMeterDb(Slot::expander) - 6) < 0.04f
           && std::abs(engine->dynamicsMeterDb(Slot::expander2) - 14) < 0.04f,
           "Expander instances did not publish independent gain reduction");
    engine->processRack(left.data(), right.data(), left.size(), values, duplicates, routing.audioPlayback(), 120.0, true);
    expect(engine->dynamicsMeterDb(Slot::expander) == 0 && engine->dynamicsMeterDb(Slot::expander2) == 0,
           "Rig bypass did not clear the expander meters");
}

void limiterDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    values[index(Param::limiterCeiling)] = -9.0f;
    for (const auto rate : { 44100, 48000, 96000 })
    {
        Limiter pedal;
        pedal.prepare(rate);
        pedal.configure(values, true);
        constexpr Stereo quiet { -0.125f, 0.0625f };
        expect(pedal.process(quiet) == quiet && pedal.gainReduction() == 0,
               "The limiter changed audio below its ceiling before an overload");
        const auto ceiling = dbToGain(-9.0f);
        const Stereo peaks { -1.0f, 2.0f };
        const auto firstPeak = pedal.process(peaks);
        expect(std::abs(firstPeak[1] - ceiling) < 1.0e-6f && firstPeak[0] == -0.5f * firstPeak[1],
               "The limiter missed the first transient or changed stereo balance");
        const auto oppositePeak = pedal.process({ -3.0f, 1.5f });
        expect(std::abs(oppositePeak[0] + ceiling) < 1.0e-6f && oppositePeak[1] == -0.5f * oppositePeak[0],
               "The limiter did not follow the larger peak in the other channel");

        const auto recovery = [&](float milliseconds)
        {
            auto driven = values;
            driven[index(Param::limiterDrive)] = 6.0f;
            driven[index(Param::limiterRelease)] = milliseconds;
            pedal.prepare(rate);
            pedal.configure(driven, true);
            const auto output = pedal.process(quiet);
            expect(std::abs(output[0] - quiet[0] * dbToGain(6.0f)) < 1.0e-6f,
                   "The limiter drive did not amplify below the ceiling");
            const auto transient = pedal.process({ 1.0f, -0.5f });
            expect(std::abs(transient[0] - ceiling) < 1.0e-6f
                   && std::abs(pedal.gainReduction() - 15.0f) < 1.0e-5f,
                   "The driven limiter did not hold its ceiling or report gain reduction");
            for (int i = 0; i < rate / 20; ++i)
                pedal.process({ 0.0f, 0.0f });
            return pedal.gainReduction();
        };
        expect(recovery(10.0f) < 0.1f && recovery(500.0f) > 10.0f,
               "The limiter release time did not control gain recovery after a peak");
    }

    SignalRouting routing;
    routing.restore({ defaultRackOrder, slotBit(Slot::limiter) | slotBit(Slot::limiter2) });
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    values[index(Param::output)] = values[index(Param::protection)] = 0;
    values[index(Param::limiterOn)] = 1;
    auto duplicates = values;
    duplicates[index(Param::limiterCeiling)] = -15.0f;
    std::array<float, 512> left, right;
    for (int i = 0; i < 24; ++i)
    {
        left.fill(0.5f);
        right.fill(-0.25f);
        engine->processRack(left.data(), right.data(), left.size(), values, duplicates, routing.audioPlayback(), 120.0, false);
    }
    expect(std::abs(engine->dynamicsMeterDb(Slot::limiter) - (9.0f + 20.0f * std::log10(0.5f))) < 0.01f
           && std::abs(engine->dynamicsMeterDb(Slot::limiter2) - 6.0f) < 0.01f
           && std::abs(left.back() - dbToGain(-15.0f)) < 1.0e-5f
           && std::abs(right.back() + 0.5f * left.back()) < 1.0e-5f,
           "Limiter instances did not apply their independent settings or report their own gain reduction");
    engine->processRack(left.data(), right.data(), left.size(), values, duplicates, routing.audioPlayback(), 120.0, true);
    expect(engine->dynamicsMeterDb(Slot::limiter) == 0 && engine->dynamicsMeterDb(Slot::limiter2) == 0,
           "Rig bypass did not clear the limiter meters");
}

void cleanBoostDsp()
{
    using namespace cyfrin;
    constexpr Stereo input { 0.125f, -0.03125f };
    auto values = defaults();
    for (const auto rate : { 44100, 48000, 96000 })
    {
        CleanBoost boost;
        boost.prepare(rate);
        values[index(Param::cleanBoostGain)] = 0.0f;
        boost.configure(values, true);
        expect(boost.process(input) == input, "A zero dB clean boost did not pass unity gain");

        values[index(Param::cleanBoostGain)] = 24.0f;
        boost.configure(values, false);
        const auto target = input[0] * dbToGain(24.0f);
        auto output = boost.process(input);
        expect(output[0] > input[0] && output[0] < target, "The boost gain jumped during automation");
        for (int frame = 0; frame < rate / 5; ++frame)
        {
            const auto next = boost.process(input);
            expect(next[0] >= output[0] && next[0] <= target && next[1] == -0.25f * next[0],
                   "The boost ramp overshot or changed the channel balance");
            output = next;
        }
        expect(std::abs(output[0] - target) < 0.001f && output[0] > 1.0f,
               "The clean boost did not reach its linear 24 dB gain");
    }

    SignalRouting routing;
    routing.restore({ defaultRackOrder, slotBit(Slot::cleanBoost) | slotBit(Slot::cleanBoost2) });
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    values[index(Param::output)] = values[index(Param::protection)] = 0;
    values[index(Param::cleanBoostOn)] = 1;
    values[index(Param::cleanBoostGain)] = 6;
    auto duplicates = values;
    duplicates[index(Param::cleanBoostGain)] = 12;
    std::array<float, 512> left, right;
    const auto render = [&]
    {
        for (int block = 0; block < 16; ++block)
        {
            left.fill(input[0]);
            right.fill(input[1]);
            engine->processRack(left.data(), right.data(), left.size(), values, duplicates,
                                routing.audioPlayback(), 120.0, false);
        }
        expect(right.back() == left.back() * -0.25f, "The clean boost rack changed stereo balance");
        return left.back();
    };
    expect(std::abs(render() - input[0] * dbToGain(18)) < 1.0e-4f,
           "The two boosts did not use independent settings in the engine");
    duplicates[index(Param::cleanBoostOn)] = 0;
    expect(std::abs(render() - input[0] * dbToGain(6)) < 1.0e-4f,
           "Bypassing the second boost changed the first boost's gain");
}

void noiseSuppressorDsp()
{
    using namespace cyfrin;
    NoiseSuppressor pedal;
    auto values = defaults();
    constexpr auto rate = 48000u;
    const auto toneGain = [&](float frequency, float amplitude)
    {
        pedal.prepare(rate);
        pedal.configure(values, true);
        double inputEnergy = 0, outputEnergy = 0;
        for (unsigned i = 0; i < 2 * rate; ++i)
        {
            const auto input = amplitude * static_cast<float>(std::sin(2.0 * std::numbers::pi * frequency * i / rate));
            const auto output = pedal.process({ input, -0.5f * input });
            expect(std::abs(output[0] * -0.5f - output[1]) < 1.0e-6f, "Stillwire changed stereo balance");
            if (i >= rate)
            {
                inputEnergy += input * input;
                outputEnergy += output[0] * output[0];
            }
        }
        return 10.0 * std::log10(outputEnergy / inputEnergy);
    };
    values[index(Param::suppressHiss)] = 0;
    for (const auto mode : { 1, 2 })
    {
        values[index(Param::suppressHum)] = static_cast<float>(mode);
        const auto mains = mode == 1 ? 50.0f : 60.0f;
        for (const auto harmonic : { 1.0f, 2.0f, 3.0f })
            expect(toneGain(harmonic * mains, 0.1f) < -30.0, "The selected hum bank did not notch a mains harmonic");
        const auto other = mode == 1 ? 60.0f : 50.0f;
        expect(std::abs(toneGain(other, 0.1f)) < 0.35 && std::abs(toneGain(220, 0.1f)) < 0.1,
               "A narrow mains notch removed the deselected fundamental or a guitar note");
    }
    values[index(Param::suppressHum)] = 0;
    values[index(Param::suppressHiss)] = 15;
    expect(toneGain(10000, 0.0001f) < -10.0 && pedal.hissReduction() > 14.0f,
           "Stillwire did not reduce quiet hiss by the selected shelf depth");
    expect(std::abs(toneGain(10000, 0.2f)) < 0.2 && pedal.hissReduction() < 0.1f,
           "Stillwire's shelf did not open for strong attacks");
    expect(std::abs(toneGain(220, 0.0001f)) < 0.2, "The hiss shelf muted a quiet guitar fundamental");
}

void volumePedalDsp()
{
    using namespace cyfrin;
    auto values = defaults();
    VolumePedal pedal;
    constexpr Stereo input { 0.4f, -0.65f };
    for (const auto rate : { 44100u, 96000u })
    {
        pedal.prepare(rate);
        expect(pedal.process(input) == input, "A new volume pedal did not pass stereo at unity");
        values[index(Param::volumePosition)] = 50;
        pedal.configure(values, true);
        expect(pedal.process(input) == Stereo { input[0] * 0.125f, input[1] * 0.125f },
               "Volume pedal halfway gain or stereo tracking was incorrect");
        values[index(Param::volumePosition)] = 0;
        pedal.configure(values, false);
        const auto first = pedal.process(input);
        expect(first[0] > 0.04f && first[0] < input[0] * 0.125f, "Volume pedal did not smooth a sudden heel movement");
        for (unsigned frame = 0; frame < rate / 5; ++frame)
            pedal.process(input);
        expect(pedal.process(input) == Stereo {}, "Volume pedal heel did not settle to exact mute");
        values[index(Param::volumePosition)] = 100;
        pedal.configure(values, false);
        expect(pedal.process(input)[0] < 0.01f, "Volume pedal jumped directly from mute to unity");
        for (unsigned frame = 0; frame < rate / 5; ++frame)
            pedal.process(input);
        expect(pedal.process(input) == input, "Volume pedal toe did not settle back to unity");
    }

    SignalRouting routing;
    routing.restore({ defaultRackOrder, {} });
    expect(routing.insert(Slot::volumePedal) && routing.insert(Slot::volumePedal2), "Could not install two volume pedals");
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    values[index(Param::output)] = values[index(Param::protection)] = 0;
    values[index(Param::volumePedalOn)] = 1;
    values[index(Param::volumePosition)] = 50;
    auto duplicates = values;
    duplicates[index(Param::volumePosition)] = 80;
    std::array<float, 2048> left, right;
    left.fill(input[0]);
    right.fill(input[1]);
    engine->processRack(left.data(), right.data(), left.size(), values, duplicates, routing.audioPlayback(), 120.0, false);
    constexpr auto expectedGain = 0.125f * 0.512f;
    expect(std::abs(left.back() - input[0] * expectedGain) < 1.0e-6f
           && std::abs(right.back() - input[1] * expectedGain) < 1.0e-6f,
           "Serial routing did not apply both independent volume pedal settings");
}
} // namespace

void runDynamicsTests()
{
    opticalCompressorDsp();
    fetCompressorDsp();
    guitarSustainerDsp();
    noiseSuppressorDsp();
    volumePedalDsp();
    expanderDsp();
    limiterDsp();
    cleanBoostDsp();
}
} // namespace cyfrin::test
