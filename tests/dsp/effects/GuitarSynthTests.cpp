#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/effects/pitch/GuitarSynth.h"

#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace cyfrin::test
{
namespace
{
constexpr double turn = 2.0 * std::numbers::pi;

float pickedTone(double phase, float velocity = 1.0f)
{
    return velocity * static_cast<float>(0.17 * std::sin(phase) + 0.045 * std::sin(2.0 * phase)
                                        + 0.022 * std::sin(3.0 * phase));
}

double amplitude(std::span<const float> signal, double rate, double frequency)
{
    double real = 0.0, imaginary = 0.0;
    const auto count = static_cast<double>(signal.size());
    for (std::size_t i = 0; i < signal.size(); ++i)
    {
        const auto t = static_cast<double>(i);
        const auto window = 0.5 - 0.5 * std::cos(turn * t / count);
        const auto rotation = turn * frequency * t / rate;
        real += signal[i] * window * std::cos(rotation);
        imaginary += signal[i] * window * std::sin(rotation);
    }
    return 4.0 * std::hypot(real, imaginary) / count;
}

double rms(std::span<const float> signal)
{
    double energy = 0;
    for (const auto value : signal)
        energy += value * value;
    return std::sqrt(energy / static_cast<double>(signal.size()));
}

void waveforms(double rate)
{
    constexpr auto pitch = 82.4069;
    GuitarSynth pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::guitarSynthMix)] = 100;
    values[index(Param::guitarSynthCutoff)] = 8000;
    for (int wave = 0; wave < static_cast<int>(guitarSynthWaveforms.size()); ++wave)
    {
        values[index(Param::guitarSynthWave)] = static_cast<float>(wave);
        pedal.configure(values, true);
        pedal.reset();
        const auto settle = static_cast<int>(rate * 0.15);
        std::vector<float> sustained(static_cast<std::size_t>(rate * 0.22));
        int onset = -1;
        for (int i = 0; i < settle + static_cast<int>(sustained.size()); ++i)
        {
            const auto output = pedal.process({ pickedTone(turn * pitch * i / rate), 0.0f }, 1.0f);
            expect(output[1] == 0.0f && std::isfinite(output[0]), "Guitar synth leaked to the other channel or produced invalid audio");
            if (onset < 0 && std::abs(output[0]) > 0.01f)
                onset = i;
            if (i >= settle)
                sustained[static_cast<std::size_t>(i - settle)] = output[0];
        }
        const auto fundamental = amplitude(sustained, rate, pitch);
        const auto second = amplitude(sustained, rate, 2 * pitch) / fundamental;
        const auto third = amplitude(sustained, rate, 3 * pitch) / fundamental;
        expect(fundamental > 0.09 && onset >= 0 && onset < 0.05 * rate, "Guitar synth failed to acquire a low E promptly");
        expect(wave == 1 ? second > 0.4 : second < 0.045, "Guitar synth waveforms have the wrong second harmonic");
        expect(wave == 0 ? third < 0.045 : third > 0.25, "Guitar synth waveforms have the wrong third harmonic");
    }
}

void cutoffAttackAndDynamics()
{
    constexpr double rate = 48000.0, pitch = 220.0;
    GuitarSynth pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::guitarSynthMix)] = 100;
    values[index(Param::guitarSynthWave)] = 1;
    const auto render = [&](float cutoff, float attack, float velocity)
    {
        values[index(Param::guitarSynthCutoff)] = cutoff;
        values[index(Param::guitarSynthAttack)] = attack;
        pedal.configure(values, true);
        pedal.reset();
        std::vector<float> samples(14400);
        for (std::size_t i = 0; i < samples.size(); ++i)
            samples[i] = pedal.process({ pickedTone(turn * pitch * static_cast<double>(i) / rate, velocity), 0.0f }, 1)[0];
        return samples;
    };
    const auto open = render(8000, 2, 1);
    const auto lowpass = render(250, 2, 1);
    const auto swell = render(8000, 240, 1);
    const auto soft = render(8000, 2, 0.3f);
    expect(amplitude(std::span(lowpass).last(9600), rate, 4 * pitch)
           < 0.15 * amplitude(std::span(open).last(9600), rate, 4 * pitch), "Guitar synth cutoff did not darken the voice");
    expect(rms(std::span(swell).subspan(960, 1440)) < 0.25 * rms(std::span(open).subspan(960, 1440)),
           "Guitar synth attack did not slow the onset");
    expect(rms(std::span(soft).last(9600)) < 0.40 * rms(std::span(open).last(9600)), "Guitar synth ignored picking dynamics");
}

void articulationAndDryPath()
{
    constexpr double rate = 48000.0;
    GuitarSynth pedal;
    pedal.prepare(rate);
    auto values = defaults();
    values[index(Param::guitarSynthMix)] = 100;
    values[index(Param::guitarSynthWave)] = 0;
    pedal.configure(values, true);
    constexpr Stereo direct { -0.16f, 0.05f };
    expect(pedal.process(direct, 0.0f) == direct, "Guitar synth bypass altered the dry path");
    pedal.reset();
    std::uint32_t seed = 0x9a17u;
    for (int i = 0; i < 12000; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        const auto noise = 0.1f * (static_cast<float>(seed >> 16) / 32768.0f - 1.0f);
        expect(pedal.process({ noise, 0.0f }, 1.0f) == Stereo {}, "Guitar synth falsely triggered on broadband noise");
    }
    double phase = 0.0;
    const auto play = [&](double pitch)
    {
        phase += turn * pitch / rate;
        return pedal.process({ pickedTone(phase), 0.0f }, 1.0f)[0];
    };
    for (int i = 0; i < 4800; ++i)
        play(196.0);
    for (int i = 0; i < 4800; ++i)
        play(196.0 + 24.0 * i / 4800.0);
    std::vector<float> samples(12000);
    for (auto& sample : samples)
        sample = play(220.0);
    expect(amplitude(std::span(samples).last(9600), rate, 220.0) > 0.12, "Guitar synth did not track the bent note");
    for (auto& sample : samples)
        sample = play(329.62755);
    expect(amplitude(std::span(samples).last(9600), rate, 329.62755) > 0.12
           && amplitude(std::span(samples).last(9600), rate, 220.0) < 0.012, "Guitar synth stayed on the old pitch");
    values[index(Param::guitarSynthWave)] = 2;
    pedal.configure(values, false);
    auto previous = samples.back();
    for (int i = 0; i < 4800; ++i)
    {
        const auto current = play(329.62755);
        expect(std::abs(current - previous) < 0.11f, "Switching the guitar synth waveform caused a jump");
        previous = current;
    }
    for (auto& sample : samples)
        sample = pedal.process({}, 1.0f)[0];
    expect(rms(std::span(samples).first(2400)) > 0.025 && samples.back() == 0.0f, "Guitar synth did not fade to silence after muting");

    values[index(Param::guitarSynthMix)] = 0;
    pedal.configure(values, true);
    expect(pedal.process(direct, 1.0f) == direct, "Zero Mix altered the dry signal");
    constexpr auto members = slotBit(Slot::guitarSynth) | slotBit(Slot::guitarSynth2);
    constexpr auto mode = CabinetConvolution::standard;
    const auto latency = Engine::latencyFor(mode, members, rate);
    expect(latency == Engine::latencyFor(mode), "Guitar synth added reported rack latency");
    auto engine = std::make_unique<Engine>();
    engine->prepareRig(rate, {}, mode);
    RackPlayback playback { RackChain { defaultRackOrder, members, { 0, 1, 1 } } };
    values[index(Param::input)] = values[index(Param::output)] = 0.0f;
    values[index(Param::guitarSynthOn)] = 1.0f;
    std::vector<float> impulse(latency + 32), expected(impulse.size());
    impulse[0] = expected[latency] = 0.3f;
    engine->processRack(impulse.data(), nullptr, impulse.size(), values, values, playback, 120, false);
    expect(impulse == expected, "Guitar synth moved the dry transient in a parallel rig");
}
} // namespace

void runGuitarSynthTests()
{
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
        waveforms(rate);
    cutoffAttackAndDynamics();
    articulationAndDryPath();
}
} // namespace cyfrin::test
