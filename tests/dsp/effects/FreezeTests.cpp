#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/effects/pitch/Freeze.h"

#include <cmath>
#include <numbers>

namespace cyfrin::test
{
namespace
{
constexpr std::array chord { 110.0, 164.8138, 277.1826 };
constexpr auto turn = 2.0 * std::numbers::pi;

double measureTone(std::span<const float> samples, double rate, double frequency)
{
    std::complex<double> sum {};
    const auto length = static_cast<double>(samples.size());
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const auto seconds = static_cast<double>(i) / rate;
        const auto window = 0.5 - 0.5 * std::cos(turn * static_cast<double>(i) / length);
        sum += window * samples[i] * std::polar(1.0, -turn * frequency * seconds);
    }
    return 4.0 * std::abs(sum) / length;
}

void sustainedChord(double rate)
{
    Freeze pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::freezeMix)] = 100.0f;
    values[index(Param::freezeHold)] = 1.0f;
    pedal.configure(values, true);
    const auto frames = [&](double seconds) { return static_cast<std::size_t>(seconds * rate); };
    for (std::size_t i = 0; i < frames(0.25); ++i)
        expect(pedal.process({}, 1.0f) == Stereo {}, "An armed Freeze pedal made sound on silent input");
    expect(pedal.state() == Freeze::State::waiting, "A silent Freeze pedal did not stay armed");

    for (std::size_t i = 0; i < frames(0.28); ++i)
    {
        const auto phase = turn * static_cast<double>(i) / rate;
        float source = 0.0f;
        for (const auto hz : chord)
            source += static_cast<float>(0.09 * std::sin(phase * hz));
        pedal.process({ source, -0.5f * source }, 1.0f);
    }
    expect(pedal.state() == Freeze::State::holding, "An armed Freeze pedal did not capture a chord");

    std::vector<float> first(frames(0.40)), later(first.size());
    for (std::size_t i = 0; i < frames(3.2); ++i)
    {
        const auto unrelated = static_cast<float>(0.12 * std::sin(turn * 392.0 * static_cast<double>(i) / rate));
        const auto held = pedal.process({ unrelated, unrelated }, 1.0f);
        expect(std::isfinite(held[0]) && std::abs(held[1] + 0.5f * held[0]) < 2.0e-5f,
               "The held chord lost its stereo balance or phase");
        if (i < first.size())
            first[i] = held[0];
        if (i >= frames(2.6) && i - frames(2.6) < later.size())
            later[i - frames(2.6)] = held[0];
    }
    for (const auto hz : chord)
    {
        const auto start = measureTone(first, rate, hz);
        const auto end = measureTone(later, rate, hz);
        expect(start > 0.04 && std::abs(start - end) < 0.008,
               "A note in the held chord was missing or faded over time");
    }
    expect(measureTone(later, rate, 392.0) < 0.008, "Later input leaked into the latched capture at full Mix");
}

void instantDryAndRelease()
{
    constexpr double rate = 48000.0;
    constexpr float releaseMs = 200.0f;
    Freeze pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::freezeMix)] = 65.0f;
    values[index(Param::freezeRelease)] = releaseMs;
    pedal.configure(values, true);
    constexpr Stereo dry { 0.12f, -0.19f };
    expect(pedal.process(dry, 1.0f) == dry, "Dry input was delayed with an idle Freeze pedal");

    const auto feed = [&](double hz)
    {
        for (int i = 0; i < 12000; ++i)
        {
            const auto note = static_cast<float>(0.23 * std::sin(turn * hz * i / rate));
            pedal.process({ note, 0.0f }, 1.0f);
        }
    };
    feed(220.0);
    values[index(Param::freezeHold)] = 1.0f;
    pedal.configure(values, false);
    feed(220.0);
    expect(pedal.state() == Freeze::State::holding, "Freeze did not latch while a note was playing");
    expect(pedal.process(dry, 0.0f) == dry, "Bypass did not preserve immediate stereo dry input");
    values[index(Param::freezeHold)] = 0.0f;
    pedal.configure(values, false);

    double early = 0.0, late = 0.0;
    for (int i = 0; i < 12000; ++i)
    {
        const auto sample = pedal.process({}, 1.0f)[0];
        if (i < 2400)
            early += static_cast<double>(sample) * sample;
        if (i >= 9600)
            late += static_cast<double>(sample) * sample;
    }
    expect(early > 0.1 && late < 0.00001 && pedal.process(dry, 1.0f) == dry,
           "Freeze did not fade its held signal over the configured Release time");

    values[index(Param::freezeHold)] = 1.0f;
    pedal.configure(values, false);
    feed(329.6276);
    std::array<float, 12000> output {};
    for (auto& sample : output)
        sample = pedal.process({}, 1.0f)[0];
    expect(measureTone(output, rate, 329.6276) > 0.08 && measureTone(output, rate, 220.0) < 0.01,
           "Rearming Freeze did not replace its previous captured note");
}

void rackLatency()
{
    constexpr double rate = 48000.0;
    constexpr auto mode = CabinetConvolution::standard;
    constexpr auto members = slotBit(Slot::freeze) | slotBit(Slot::freeze2);
    const auto latency = Engine::latencyFor(mode, members, rate);
    expect(latency == Engine::latencyFor(mode), "Adding Freeze changed the rack's reported latency");
    auto engine = std::make_unique<Engine>();
    engine->prepareRig(rate, {}, mode);
    RackPlayback playback { RackChain { defaultRackOrder, members, { 0, 1, 1 } } };
    auto values = defaults();
    values[index(Param::input)] = values[index(Param::output)] = 0.0f;
    values[index(Param::freezeOn)] = 1.0f;
    std::vector<float> impulse(latency + 16), expected(impulse.size());
    impulse[0] = expected[latency] = 0.3f;
    engine->processRack(impulse.data(), nullptr, impulse.size(), values, values, playback, 120, false);
    expect(impulse == expected, "Idle Freeze moved a dry transient in parallel routing");
}
} // namespace

void runFreezeTests()
{
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
        sustainedChord(rate);
    instantDryAndRelease();
    rackLatency();
}
} // namespace cyfrin::test
