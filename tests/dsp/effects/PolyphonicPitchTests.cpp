#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/effects/pitch/PolyphonicPitch.h"

#include <cmath>
#include <complex>
#include <numbers>

namespace cyfrin::test
{
namespace
{
constexpr auto turn = 2.0 * std::numbers::pi;

double frequency(int note)
{
    return 440.0 * std::exp2((note - 69) / 12.0);
}

double amplitude(std::span<const float> signal, double rate, double tone)
{
    std::complex<double> sum {};
    const auto length = static_cast<double>(signal.size());
    for (std::size_t i = 0; i < signal.size(); ++i)
    {
        const auto sample = static_cast<double>(i);
        const auto window = 0.5 - 0.5 * std::cos(turn * sample / length);
        sum += signal[i] * window * std::polar(1.0, -turn * tone * sample / rate);
    }
    return 4.0 * std::abs(sum) / length;
}

void measureChords(double rate)
{
    constexpr std::array chords { std::array { 40, 47, 52, 56, 59, 64 }, std::array { 45, 48, 52, 57, 60, 64 } };
    constexpr double level = 0.07;
    PolyphonicPitch pedal;
    pedal.prepare(rate);
    auto values = defaults();
    for (const auto& chord : chords)
        for (const auto shift : { -12, -5, 7, 12 })
        {
            pedal.reset();
            values[index(Param::polyPitchShift)] = static_cast<float>(shift);
            pedal.configure(values, true);
            const auto warmup = static_cast<int>(0.22 * rate);
            std::vector<float> output(static_cast<std::size_t>(0.36 * rate));
            for (auto i = -warmup; i < static_cast<int>(output.size()); ++i)
            {
                double chordSample = 0.0;
                for (const auto note : chord)
                    chordSample += std::sin(turn * frequency(note) * i / rate);
                const auto sample = static_cast<float>(level * chordSample);
                const auto wet = pedal.process({ sample, -0.5f * sample }, 1.0f);
                expect(std::isfinite(wet[0]) && std::abs(wet[1] + 0.5f * wet[0]) < 2.0e-6f,
                       "Chord transposition changed stereo phase or produced invalid audio");
                if (i >= 0)
                    output[static_cast<std::size_t>(i)] = wet[0];
            }
            for (const auto note : chord)
                expect(amplitude(output, rate, frequency(note + shift)) >= level * 0.52,
                       "A transposed chord lost one of its six notes");
            if (std::ranges::find(chord, chord.front() - shift) == chord.end())
                expect(amplitude(output, rate, frequency(chord.front())) < level * 0.16,
                       "The transposed chord leaked the unshifted bass note at full Mix");
        }
}

void dryAndNyquist()
{
    constexpr auto rate = 48000.0;
    const auto latency = PolyphonicPitch::latencyFor(rate);
    auto values = defaults();
    PolyphonicPitch pedal;
    pedal.prepare(rate);
    const auto dryImpulse = [&](float shift, float mix, float enabled)
    {
        pedal.reset();
        values[index(Param::polyPitchShift)] = shift;
        values[index(Param::polyPitchMix)] = mix;
        pedal.configure(values, true);
        constexpr Stereo pulse { -0.15f, 0.30f };
        for (std::size_t i = 0; i <= latency + 64; ++i)
            expect(pedal.process(i == 0 ? pulse : Stereo {}, enabled) == (i == latency ? pulse : Stereo {}),
                   "Dry, neutral or bypass audio did not arrive at the reported latency");
    };
    dryImpulse(0, 100, 1);
    dryImpulse(7, 0, 1);
    dryImpulse(7, 100, 0);

    pedal.reset();
    values[index(Param::polyPitchShift)] = 12;
    pedal.configure(values, true);
    double low = 0.0, high = 0.0;
    for (int i = 0; i < static_cast<int>(rate * 0.6); ++i)
    {
        const auto phase = turn * i / rate;
        const auto wet = pedal.process({ static_cast<float>(0.24 * std::sin(phase * 14500.0)),
                                         static_cast<float>(0.24 * std::sin(phase * 440.0)) }, 1.0f);
        if (i >= rate * 0.2)
        {
            high += static_cast<double>(wet[0]) * wet[0];
            low += static_cast<double>(wet[1]) * wet[1];
        }
    }
    expect(low > 1.0 && high < low * 0.001, "Pitching above Nyquist created audible folded energy");
}

void parallelCompensation()
{
    constexpr auto rate = 48000.0;
    constexpr auto mode = CabinetConvolution::standard;
    constexpr auto members = slotBit(Slot::polyphonicPitch) | slotBit(Slot::polyphonicPitch2)
        | slotBit(Slot::throughZeroFlanger);
    const auto latency = Engine::latencyFor(mode, members, rate);
    expect(latency == Engine::latencyFor(mode) + 2 * PolyphonicPitch::latencyFor(rate)
           + ThroughZeroFlanger::referenceDelay(rate), "Reported latency did not add inserted pedal delays");
    auto values = defaults();
    values[index(Param::input)] = values[index(Param::output)] = 0;
    values[index(Param::branchBlend)] = 50;
    values[index(Param::polyPitchOn)] = 1;
    values[index(Param::polyPitchShift)] = 0;
    for (const auto hostBypass : { false, true })
    {
        auto engine = std::make_unique<Engine>();
        engine->prepareRig(rate, {}, mode);
        RackPlayback playback { RackChain { defaultRackOrder, members, { 0, 1, 1 } } };
        std::vector<float> impulse(latency + 16), expected(impulse.size());
        impulse[0] = 0.375f;
        expected[latency] = 0.375f;
        engine->processRack(impulse.data(), nullptr, impulse.size(), values, values, playback, 120.0, hostBypass);
        expect(impulse == expected, "Parallel and bypass paths did not remain aligned with both Chordline slots");
    }
}
} // namespace

void runPolyphonicPitchTests()
{
    for (const auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
        measureChords(rate);
    dryAndNyquist();
    parallelCompensation();
}
} // namespace cyfrin::test
