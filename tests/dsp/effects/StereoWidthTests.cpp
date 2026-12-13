#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/effects/utility/StereoWidth.h"

#include <cmath>
#include <vector>

namespace cyfrin::test
{
namespace
{
constexpr double sampleRate = 48000.0;
constexpr auto cabinetMode = CabinetConvolution::standard;

void widthAndMonoSum()
{
    StereoWidth width;
    width.prepare(sampleRate);
    auto values = defaults();
    constexpr Stereo input { 0.42f, -0.26f };
    constexpr Stereo mono { 0.37f, 0.37f };
    expect(width.process(input) == input, "Stereo width at its default setting changed the original samples");
    for (const auto percent : { 0.0f, 50.0f, 100.0f, 150.0f, 200.0f })
    {
        values[index(Param::stereoWidthAmount)] = percent;
        width.configure(values, true);
        const auto output = width.process(input);
        expect(std::abs(output[0] + output[1] - (input[0] + input[1])) < 1.0e-7f,
               "Stereo width changed the mono sum");
        expect(std::abs(output[0] - output[1] - (input[0] - input[1]) * percent * 0.01f) < 2.0e-7f,
               "Stereo width did not scale the difference channel correctly");
        expect(width.process(mono) == mono, "Stereo width altered a centered signal");
    }
    values[index(Param::stereoWidthAmount)] = 0.0f;
    width.configure(values, true);
    expect(width.process({ 0.5f, -0.5f }) == Stereo {}, "Zero width did not collapse opposite-polarity channels to silence");

    values[index(Param::stereoWidthAmount)] = 200.0f;
    width.configure(values, false);
    auto previous = width.process(input);
    for (int sample = 0; sample < 9000; ++sample)
    {
        const auto output = width.process(input);
        expect(output[0] >= previous[0] && output[0] - previous[0] < 0.002f
               && std::abs(output[0] + output[1] - (input[0] + input[1])) < 1.0e-7f,
               "Stereo width automation jumped or changed the mono sum");
        previous = output;
    }
    expect(std::abs(previous[0] - 0.76f) < 0.00002f, "Stereo width did not settle at the requested setting");
    values[index(Param::stereoWidthAmount)] = 100.0f;
    width.configure(values, false);
    for (int sample = 0; sample < 11000; ++sample)
        previous = width.process(input);
    expect(previous == input, "Returning width to 100 percent did not restore the original samples");
}

void rackProcessing()
{
    constexpr auto slots = slotBit(Slot::stereoWidth) | slotBit(Slot::stereoWidth2);
    const auto latency = Engine::latencyFor(cabinetMode, slots, sampleRate);
    expect(latency == Engine::latencyFor(cabinetMode), "Stereo width added rack latency");
    const RackPlayback parallel { RackChain { defaultRackOrder, slots, { 0, 1, 1 } } };
    const auto engine = std::make_unique<Engine>();
    auto narrowed = defaults(), widened = defaults();
    narrowed[index(Param::input)] = narrowed[index(Param::output)] = 0.0f;
    narrowed[index(Param::protection)] = 0.0f;
    narrowed[index(Param::branchBlend)] = 25.0f;
    widened[index(Param::stereoWidthAmount)] = 200.0f;
    narrowed[index(Param::stereoWidthAmount)] = 0.0f;

    const auto run = [&](bool enabled)
    {
        engine->prepareRig(sampleRate, {}, cabinetMode);
        narrowed[index(Param::stereoWidthOn)] = widened[index(Param::stereoWidthOn)] = enabled ? 1.0f : 0.0f;
        std::vector<float> left(latency + 64), right(left.size());
        left[0] = 0.625f;
        right[0] = -0.125f;
        engine->processRack(left.data(), right.data(), left.size(), narrowed, widened, parallel, 120, false);
        std::vector<float> expectedLeft(left.size()), expectedRight(right.size());
        expectedLeft[latency] = enabled ? 0.4375f : 0.625f;
        expectedRight[latency] = enabled ? 0.0625f : -0.125f;
        expect(left == expectedLeft && right == expectedRight,
               "Parallel slot settings, bypass, or impulse alignment failed for stereo width");
    };
    run(true);
    run(false);

    constexpr auto monoMembers = slotBit(Slot::autoPan) | slotBit(Slot::stereoWidth);
    const RackPlayback monoRack { RackChain { defaultRackOrder, monoMembers } };
    widened[index(Param::autoPanOn)] = 1.0f;
    widened[index(Param::autoPanDepth)] = 100.0f;
    widened[index(Param::input)] = widened[index(Param::output)] = 0.0f;
    const auto renderMono = [&](bool enabled)
    {
        engine->prepareRig(sampleRate, {}, cabinetMode);
        widened[index(Param::stereoWidthOn)] = enabled ? 1.0f : 0.0f;
        std::vector<float> audio(4800, 0.125f);
        engine->processRack(audio.data(), nullptr, audio.size(), widened, narrowed, monoRack, 120, false);
        return audio;
    };
    expect(renderMono(true) == renderMono(false), "Stereo width altered mono output after a stereo-generating stage");
}
} // namespace

void runStereoWidthTests()
{
    widthAndMonoSum();
    rackProcessing();
}
} // namespace cyfrin::test
