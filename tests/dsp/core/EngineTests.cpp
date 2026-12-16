#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/serialization/Wave.h"
#include "core/dsp/Convolver.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cyfrin::test
{
namespace
{
void convolver()
{
    std::vector<float> ir(300);
    ir[0] = 0.5f;
    ir[127] = -0.15f;
    ir[128] = 0.3f;
    ir[278] = 0.11f;
    cyfrin::Convolver convolution;
    convolution.prepare(ir);
    for (std::size_t i = 0; i < 700; ++i)
    {
        const auto offset = i >= convolution.partitionSize ? i - convolution.partitionSize : ir.size();
        const auto required = offset < ir.size() ? ir[offset] : 0.0f;
        expect(std::abs(convolution.process(i == 0 ? 1.0f : 0.0f) - required) < 1.0e-5f, "FFT convolution differs from impulse");
    }
}

/// Check the real FFT path against a direct FIR across silent input and filter partitions and a wrapping history.
template<std::size_t PartitionSize>
void realConvolverMatchesFir()
{
    constexpr auto delay = PartitionSize;
    constexpr auto phase = 173 * delay / 1024;
    constexpr float firstGain = 0.8f, step = 0.7f;
    std::vector<float> impulse(3 * delay + 19), input(5 * delay + 31);
    for (std::size_t i = 0; i < impulse.size(); ++i)
        impulse[i] = 0.001f * (2.0f + static_cast<float>(std::sin(0.021 * static_cast<double>(i)))
                             + (i % 2 == 0 ? 0.5f : -0.5f));
    for (std::size_t i = 0; i < input.size(); ++i)
        input[i] = 0.045f * (1.0f + static_cast<float>(std::cos(0.19 * static_cast<double>(i)))
                           + (i % 2 == 0 ? -0.6f : 0.6f));
    std::fill_n(input.begin() + (2 * delay - phase), delay, 0.0f);
    std::fill_n(impulse.begin() + 2 * delay, delay, 0.0f);

    std::vector<double> expected(input.size() + impulse.size() - 1);
    auto gain = firstGain;
    for (std::size_t partition = 0; partition < impulse.size(); partition += delay)
    {
        const auto end = std::min(partition + delay, impulse.size());
        for (std::size_t tap = partition; tap < end; ++tap)
            for (std::size_t i = 0; i < input.size(); ++i)
                expected[tap + i] += static_cast<double>(input[i]) * impulse[tap] * gain;
        gain *= step;
    }

    PartitionedConvolver<delay, true> convolution;
    convolution.prepare(impulse);
    convolution.reset(phase);
    convolution.setDecay(firstGain, step);
    for (std::size_t frame = 0; frame < expected.size() + delay; ++frame)
    {
        const auto output = convolution.process(frame < input.size() ? input[frame] : 0.0f);
        const auto reference = frame < delay ? 0.0 : expected[frame - delay];
        expect(std::abs(output - reference) < 2.0e-6, "Real FFT convolution differs from the direct FIR");
    }
}

void bypassAndMeters()
{
    auto values = cyfrin::defaults();
    values[cyfrin::index(cyfrin::Param::bypass)] = 1;
    std::array<float, 2048> left {}, right {};
    left[0] = right[0] = 0.5f;
    left[12] = std::numeric_limits<float>::infinity();
    right[13] = std::numeric_limits<float>::quiet_NaN();
    cyfrin::Engine engine;
    engine.prepare(48000);
    engine.process(left.data(), right.data(), 32, values);
    expect(engine.meters().input[0].peak == 0.5f && engine.meters().input[1].peak == 0.5f, "Input peaks are incorrect");
    engine.process(left.data() + 32, right.data() + 32, left.size() - 32, values);
    expect(left == right, "Mono-expanded bypass must have equal channels");
    expect(left[cyfrin::Engine::latency] == 0.5f, "Bypass does not honor reported latency");
    left[cyfrin::Engine::latency] = 0;
    expect(std::all_of(left.begin(), left.end(), [](float sample) { return sample == 0; }), "Bypass added a spurious sample");

    right.fill(0.0f);
    left[0] = -0.5f;
    right[1] = 0.125f;
    engine.process(left.data(), right.data(), left.size(), values);
    const auto stereo = engine.meters();
    const auto rmsScale = 1.0 / std::sqrt(static_cast<double>(left.size()));
    for (const auto* meters : { &stereo.input, &stereo.output })
        expect((*meters)[0].peak == 0.5f && (*meters)[1].peak == 0.125f
               && std::abs((*meters)[0].rms - 0.5f * rmsScale) < 1e-6f
               && std::abs((*meters)[1].rms - 0.125f * rmsScale) < 1e-6f,
               "The stereo meter did not preserve separate channel peaks and RMS");

    left.fill(0.0f);
    left[0] = 0.25f;
    engine.process(left.data(), nullptr, left.size(), values);
    const auto mono = engine.meters();
    expect(mono.input[0].peak == 0.25f && mono.output[0].peak == 0.25f
           && mono.input[1].peak == 0.0f && mono.output[1].peak == 0.0f
           && mono.input[1].rms == 0.0f && mono.output[1].rms == 0.0f,
           "Mono processing left a reading in the right meter");
}

void referenceRigs()
{
    for (unsigned rate : { 44100u, 48000u, 88200u, 96000u })
    {
        for (const auto& preset : cyfrin::factoryPresets())
        {
            cyfrin::Engine engine;
            engine.prepare(rate);
            std::vector<float> left(rate / 2), right(left.size());
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                const auto angle = 2.0 * std::numbers::pi * 196.0 * static_cast<double>(i) / rate;
                left[i] = right[i] = static_cast<float>(0.15 * (std::sin(angle) + 0.26 * std::sin(3.0 * angle)));
            }
            const auto dry = left;
            auto order = cyfrin::serialOrder;
            for (std::size_t i = 0; i < left.size();)
            {
                const auto count = std::min(i % 1373 + 32, left.size() - i);
                if (i > left.size() / 2)
                    std::swap(order[0], order[1]);
                engine.process(left.data() + i, right.data() + i, count, preset.values, order);
                i += count;
            }
            float difference = 0, peak = 0, stereo = 0;
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                expect(std::isfinite(left[i]) && std::isfinite(right[i]), "Rig produced invalid samples");
                peak = std::max(peak, std::abs(left[i]));
                difference += std::abs(left[i] - dry[i]);
                stereo += std::abs(left[i] - right[i]);
            }
            expect(peak > 0.01f && peak < 0.98f, "Reference rig gain is outside its target");
            expect(difference > 1.0f, "Rig did not process audio");
            if (preset.values[cyfrin::index(cyfrin::Param::delayOn)] > 0.5f)
                expect(stereo > 0.01f, "Stereo rig produced mono audio");
        }
    }
}
void waveRoundTrip()
{
    const auto path = std::filesystem::current_path() / "cyfrin-wave-test.wav";
    const cyfrin::Wave original { 48000, { 0, -0.5f, 0.5f }, { 0, 0.2f, 0 } };
    cyfrin::writeWave(path, original);
    const auto decoded = cyfrin::readWave(path, 4, 1024);
    expect(original.left == decoded.left && original.right == decoded.right, "WAV differs after round-trip");
    bool rejected = false;
    try { (void) cyfrin::readWave(path, 2, 1024); }
    catch (const std::runtime_error&) { rejected = true; }
    std::filesystem::remove(path);
    expect(rejected, "Oversized WAV was accepted");
}

void studioPresetsStayFocused()
{
    for (const auto& studio : studioPresets())
    {
        if (!studio.chain.empty())
            continue;
        for (std::size_t i = 0; i < effectSwitches.size(); ++i)
        {
            const auto effect = static_cast<Effect>(i);
            if (effect != Effect::drive && effect != Effect::amp && effect != Effect::cabinet)
                expect(param(studio.values, effectSwitches[i]) == 0, "Focused preset enabled an effect outside the studio");
        }
        expect(param(studio.values, Param::ampOn) == 1, "Focused preset bypassed the amplifier");
    }
}

void engineDefaultsAndOrder()
{
    auto invalid = cyfrin::serialOrder;
    invalid[0] = invalid[1];
    expect(!cyfrin::isValid(invalid) && cyfrin::isValid(cyfrin::serialOrder), "Order validation failed");
    const auto dry = cyfrin::recommendTone("warm clean no delay dry");
    expect(dry[cyfrin::index(cyfrin::Param::delayOn)] == 0 && dry[cyfrin::index(cyfrin::Param::reverbOn)] == 0,
           "Tone generation ignored dry request");
}
} // namespace

void runEngineTests()
{
    convolver();
    realConvolverMatchesFir<128>();
    realConvolverMatchesFir<1024>();
    bypassAndMeters();
    referenceRigs();
    waveRoundTrip();
    studioPresetsStayFocused();
    engineDefaultsAndOrder();
}
} // namespace cyfrin::test
