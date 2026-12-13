#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/effects/dynamics/Swell.h"

#include <cmath>
#include <numbers>

namespace cyfrin::test
{
namespace
{
void attackTiming(double rate)
{
    Swell pedal;
    pedal.prepare(rate);
    auto values = defaults();
    constexpr Stereo input { 0.20f, -0.11f };
    for (const auto attack : { 30.0f, 350.0f, 2000.0f })
    {
        pedal.reset();
        values[index(Param::swellAttack)] = attack;
        pedal.configure(values, true);
        const auto frames = static_cast<int>(std::lround(attack * rate / 1000.0));
        for (int sample = 0; sample <= frames; ++sample)
        {
            const auto wet = pedal.process(input, 1.0f);
            expect(std::abs(wet[0] * input[1] - wet[1] * input[0]) < 1.0e-7f,
                   "Swell did not use a single stereo-linked gain");
            if (sample == 0 || sample == frames / 4 || sample == frames / 2 || sample == frames)
            {
                const auto phase = static_cast<float>(sample) / static_cast<float>(frames);
                const auto shape = phase * phase * (3.0f - 2.0f * phase);
                expect(std::abs(wet[0] / input[0] - shape) < 0.003f,
                       "Swell's opening curve did not match the attack time");
            }
        }
    }
}

void heldChord(double rate)
{
    Swell pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::swellAttack)] = 180.0f;
    pedal.configure(values, true);
    constexpr auto turn = 2.0 * std::numbers::pi;
    const auto frames = static_cast<int>(0.85 * rate);
    for (int sample = 0; sample < frames; ++sample)
    {
        const auto phase = turn * sample / rate;
        const auto chord = static_cast<float>(0.08 * std::sin(phase * 82.4069)
            + 0.05 * std::sin(phase * 123.4708) + 0.035 * std::sin(phase * 164.8138));
        const Stereo input { chord, -0.5f * chord };
        const auto wet = pedal.process(input, 1.0f);
        if (sample > 0.23 * rate)
            expect(wet == input, "The swell retriggered on the steady vibration of a held guitar chord");
    }
}

void retriggersOnPlayingChanges()
{
    constexpr double rate = 48000.0;
    Swell pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::swellAttack)] = 180.0f;
    pedal.configure(values, true);
    const auto play = [&](int frames, float amplitude)
    {
        Stereo last {};
        for (int i = 0; i < frames; ++i)
            last = pedal.process({ amplitude, -0.5f * amplitude }, 1.0f);
        return last[0];
    };
    expect(play(11000, 0.075f) == 0.075f, "The first picked note did not reach full level");
    expect(play(1, 0.23f) > 0.22f, "The second pick dropped the previous gain without a short fade");
    expect(play(500, 0.23f) < 0.018f, "A stronger pick on a sustained note did not start a new swell");
    expect(play(9700, 0.23f) == 0.23f, "The retriggered note did not return to full level");

    play(1000, 0.0f);
    expect(play(36, 0.038f) < 0.001f, "A softer note after a short gap inherited the previous swell");
    expect(play(10000, 0.038f) == 0.038f, "The quieter note after the gap did not open cleanly");
}

void thresholdMixAndRackTiming()
{
    constexpr double rate = 48000.0;
    Swell pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::swellAttack)] = 40.0f;
    values[index(Param::swellThreshold)] = -35.0f;
    constexpr Stereo quiet { 0.007f, -0.005f };
    pedal.configure(values, true);
    for (int sample = 0; sample < 4000; ++sample)
        expect(pedal.process(quiet, 1.0f) == Stereo {}, "Sub-threshold noise opened the swell");
    values[index(Param::swellThreshold)] = -55.0f;
    pedal.configure(values, true);
    Stereo sound {};
    for (int sample = 0; sample < 4000; ++sample)
        sound = pedal.process(quiet, 1.0f);
    expect(sound == quiet, "Lowering Threshold failed to pick up a quiet signal");
    pedal.reset();
    values[index(Param::swellMix)] = 0.0f;
    pedal.configure(values, true);
    expect(pedal.process(quiet, 1.0f) == quiet, "Mix at zero delayed or changed the dry attack");
    values[index(Param::swellMix)] = 100.0f;
    pedal.configure(values, true);
    expect(pedal.process(quiet, 0.0f) == quiet, "Swell bypass changed the dry transient");

    constexpr auto mode = CabinetConvolution::standard;
    constexpr auto members = slotBit(Slot::swell) | slotBit(Slot::swell2);
    const auto latency = Engine::latencyFor(mode, members, rate);
    expect(latency == Engine::latencyFor(mode), "Swell added plug-in latency to the rack");
    auto engine = std::make_unique<Engine>();
    engine->prepareRig(rate, {}, mode);
    RackPlayback playback { RackChain { defaultRackOrder, members, { 0, 1, 1 } } };
    values[index(Param::input)] = values[index(Param::output)] = 0.0f;
    values[index(Param::swellOn)] = 1.0f;
    values[index(Param::swellMix)] = 0.0f;
    std::vector<float> impulse(latency + 16), expected(impulse.size());
    impulse[0] = expected[latency] = 0.3f;
    engine->processRack(impulse.data(), nullptr, impulse.size(), values, values, playback, 120, false);
    expect(impulse == expected, "Swell shifted a dry transient in the parallel rack");
}
} // namespace

void runSwellTests()
{
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
    {
        attackTiming(rate);
        heldChord(rate);
    }
    retriggersOnPlayingChanges();
    thresholdMixAndRackTiming();
}
} // namespace cyfrin::test
