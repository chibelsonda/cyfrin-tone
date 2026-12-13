#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/effects/pitch/FeedbackSimulator.h"

#include <cmath>
#include <complex>
#include <cstdint>
#include <numbers>

namespace cyfrin::test
{
namespace
{
constexpr double turn = 2.0 * std::numbers::pi;

double amplitude(std::span<const float> signal, double rate, double frequency)
{
    std::complex<double> projection {};
    const auto count = static_cast<double>(signal.size());
    for (std::size_t i = 0; i < signal.size(); ++i)
    {
        const auto sample = static_cast<double>(i);
        const auto window = 0.5 - 0.5 * std::cos(turn * sample / count);
        projection += window * signal[i] * std::polar(1.0, -turn * frequency * sample / rate);
    }
    return 4.0 * std::abs(projection) / count;
}

float guitarTone(double phase)
{
    return static_cast<float>(0.22 * std::sin(phase) + 0.065 * std::sin(2.0 * phase) + 0.025 * std::sin(3.0 * phase));
}

void harmonicAndRise(double rate)
{
    constexpr double note = 146.8324;
    FeedbackSimulator pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::feedbackRise)] = 220;
    values[index(Param::feedbackLevel)] = 100;
    for (int mode = 0; mode < static_cast<int>(feedbackHarmonics.size()); ++mode)
    {
        pedal.reset();
        values[index(Param::feedbackHarmonic)] = static_cast<float>(mode);
        pedal.configure(values, true);
        const auto settle = static_cast<int>(rate * 0.37);
        std::vector<float> sustained(static_cast<std::size_t>(rate * 0.25));
        double beforeBloom = 0.0;
        for (int i = 0; i < settle + static_cast<int>(sustained.size()); ++i)
        {
            const auto dry = guitarTone(turn * note * i / rate);
            const auto signal = pedal.process({ dry, 0.0f }, 1.0f);
            const auto wet = signal[0] - dry;
            expect(std::isfinite(wet) && signal[1] == 0.0f, "Feedback leaked to a silent channel or produced invalid audio");
            if (i < static_cast<int>(0.06 * rate))
                beforeBloom = std::max(beforeBloom, static_cast<double>(std::abs(wet)));
            if (i >= settle)
                sustained[static_cast<std::size_t>(i - settle)] = wet;
        }
        const auto expected = note * (mode + 1);
        const auto peak = amplitude(sustained, rate, expected);
        expect(peak > 0.08 && beforeBloom < 0.05 * peak,
               "Feedback did not bloom gradually at the selected harmonic");
        const auto alternate = note * (mode == 0 ? 2 : 1);
        expect(amplitude(sustained, rate, alternate) < 0.07 * peak, "Feedback sustained the wrong harmonic");
    }
}

void respondsToPlaying()
{
    constexpr double rate = 48000.0;
    FeedbackSimulator pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::feedbackRise)] = 100;
    values[index(Param::feedbackHarmonic)] = 0;
    values[index(Param::feedbackLevel)] = 100;
    pedal.configure(values, true);
    constexpr Stereo direct { 0.16f, -0.05f };
    expect(pedal.process(direct, 0.0f) == direct, "Feedback bypass was not immediate");
    double phase = 0.0;
    const auto play = [&](double pitch)
    {
        phase += turn * pitch / rate;
        const auto dry = guitarTone(phase);
        return pedal.process({ dry, dry }, 1.0f)[0] - dry;
    };
    for (int i = 0; i < 15000; ++i)
        play(220.0);
    for (int i = 0; i < 4800; ++i)
        play(220.0 + 26.94165 * i / 4800);
    std::array<float, 12000> bent {};
    for (auto& sample : bent)
        sample = play(246.94165);
    expect(amplitude(std::span(bent).last(7200), rate, 246.94165) > 0.10,
           "Feedback did not follow a bend to a higher pitch");

    for (int i = 0; i < 12000; ++i)
        play(329.62755);
    for (auto& sample : bent)
        sample = play(329.62755);
    expect(amplitude(bent, rate, 329.62755) > 0.10 && amplitude(bent, rate, 246.94165) < 0.01,
           "Picking another note did not replace the earlier feedback pitch");

    double releaseEnergy = 0.0;
    for (int i = 0; i < 9000; ++i)
    {
        const auto wet = pedal.process({}, 1.0f);
        if (i < 4800)
            releaseEnergy += static_cast<double>(wet[0]) * wet[0];
        if (i >= 7800)
            expect(wet == Stereo {}, "Muting a note did not fully release the feedback");
    }
    expect(releaseEnergy > 1.0, "Feedback stopped abruptly when the input note was muted");
}

void boundsAndDryLatency()
{
    constexpr double rate = 48000.0;
    FeedbackSimulator pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::feedbackRise)] = 60;
    values[index(Param::feedbackLevel)] = 100;
    pedal.configure(values, true);
    std::uint32_t seed = 0x9a17u;
    for (int i = 0; i < 24000; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        const auto noise = 0.16f * (static_cast<float>(seed >> 16) / 32768.0f - 1.0f);
        const Stereo dry { noise, 0.0f };
        expect(pedal.process(dry, 1.0f) == dry, "Broadband noise latched the feedback oscillator");
    }
    pedal.reset();
    double peak = 0.0;
    for (int i = 0; i < 14400; ++i)
    {
        const auto dry = static_cast<float>(1.45 * std::sin(turn * 440.0 * i / rate));
        const auto wet = pedal.process({ dry, 0.0f }, 1.0f)[0] - dry;
        peak = std::max(peak, static_cast<double>(std::abs(wet)));
    }
    expect(peak > 0.26 && peak < 0.301, "The added feedback level exceeded its ceiling or failed to bloom");
    values[index(Param::feedbackLevel)] = 0;
    pedal.configure(values, true);
    constexpr Stereo dry { -0.12f, 0.38f };
    expect(pedal.process(dry, 1.0f) == dry, "Zero Level changed the dry signal");

    constexpr auto mode = CabinetConvolution::standard;
    constexpr auto members = slotBit(Slot::feedbackSimulator) | slotBit(Slot::feedbackSimulator2);
    const auto latency = Engine::latencyFor(mode, members, rate);
    expect(latency == Engine::latencyFor(mode), "Adding feedback stages changed host latency");
    auto engine = std::make_unique<Engine>();
    engine->prepareRig(rate, {}, mode);
    RackPlayback playback { RackChain { defaultRackOrder, members, { 0, 1, 1 } } };
    values[index(Param::input)] = values[index(Param::output)] = 0.0f;
    values[index(Param::feedbackOn)] = 1.0f;
    std::vector<float> impulse(latency + 32), expected(impulse.size());
    impulse[0] = expected[latency] = 0.3f;
    engine->processRack(impulse.data(), nullptr, impulse.size(), values, values, playback, 120, false);
    expect(impulse == expected, "Feedback moved the dry transient in a parallel rig");
}
} // namespace

void runFeedbackSimulatorTests()
{
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
        harmonicAndRise(rate);
    respondsToPlaying();
    boundsAndDryLatency();
}
} // namespace cyfrin::test
