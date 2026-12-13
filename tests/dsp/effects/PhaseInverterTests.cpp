#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/effects/utility/PhaseInverter.h"

#include <cmath>
#include <vector>

namespace cyfrin::test
{
namespace
{
constexpr double rate = 48000.0;
constexpr auto mode = CabinetConvolution::standard;

void independentChannels()
{
    PhaseInverter inverter;
    inverter.prepare(rate);
    auto values = defaults();
    constexpr Stereo input { 0.42f, -0.25f };
    expect(inverter.process(input) == input, "Default phase inverter changed the input");
    for (const auto left : { 0.0f, 1.0f })
        for (const auto right : { 0.0f, 1.0f })
        {
            values[index(Param::phaseInvertLeft)] = left;
            values[index(Param::phaseInvertRight)] = right;
            inverter.configure(values, true);
            const Stereo expected { (1.0f - 2.0f * left) * input[0], (1.0f - 2.0f * right) * input[1] };
            expect(inverter.process(input) == expected, "Phase inverter did not apply exact independent channel signs");
        }
}

void smoothSwitching(double sampleRate)
{
    PhaseInverter inverter;
    inverter.prepare(sampleRate);
    auto values = defaults();
    values[index(Param::phaseInvertLeft)] = 1.0f;
    inverter.configure(values, false);
    constexpr Stereo input { 0.5f, -0.25f };
    constexpr Stereo inverted { -0.5f, -0.25f };
    const auto expectedSamples = static_cast<int>(std::ceil(0.005 * sampleRate));
    auto previous = input;
    for (int sample = 0; sample < expectedSamples + 4; ++sample)
    {
        const auto output = inverter.process(input);
        expect(output[1] == input[1] && output[0] <= previous[0] && output[0] >= inverted[0]
               && previous[0] - output[0] <= 1.001 / (0.005 * sampleRate),
               "Polarity switching jumped, exceeded its bounds, or changed the other channel");
        if (sample == expectedSamples / 2 - 1)
            expect(std::abs(output[0]) < 0.004f, "Phase inverter did not slew through zero at the midpoint");
        previous = output;
    }
    expect(previous == inverted, "The phase inverter did not settle at exact inversion");

    values[index(Param::phaseInvertLeft)] = 0.0f;
    inverter.configure(values, false);
    for (int sample = 0; sample < expectedSamples / 3; ++sample)
        previous = inverter.process(input);
    values[index(Param::phaseInvertLeft)] = 1.0f;
    inverter.configure(values, false);
    const auto reversed = inverter.process(input);
    expect(reversed[0] < previous[0] && previous[0] - reversed[0] <= 1.001 / (0.005 * sampleRate),
           "A fast counterphase switch restarted the ramp from an endpoint");
}

void rackProcessing()
{
    constexpr auto slots = slotBit(Slot::phaseInverter) | slotBit(Slot::phaseInverter2);
    const auto latency = Engine::latencyFor(mode, slots, rate);
    expect(latency == Engine::latencyFor(mode), "Phase inversion added reported rack latency");
    const auto engine = std::make_unique<Engine>();
    auto leftControls = defaults(), rightControls = defaults();
    leftControls[index(Param::input)] = leftControls[index(Param::output)] = 0.0f;
    leftControls[index(Param::protection)] = 0.0f;
    leftControls[index(Param::phaseInvertLeft)] = rightControls[index(Param::phaseInvertRight)] = 1.0f;
    const RackPlayback parallel { RackChain { defaultRackOrder, slots, { 0, 1, 1 } } };
    const auto renderParallel = [&](float blend, bool enabled, Stereo expected)
    {
        engine->prepareRig(rate, {}, mode);
        leftControls[index(Param::phaseInverterOn)] = rightControls[index(Param::phaseInverterOn)] = enabled ? 1.0f : 0.0f;
        leftControls[index(Param::branchBlend)] = blend;
        std::vector<float> left(latency + 64), right(left.size());
        left[0] = 0.5f;
        right[0] = -0.25f;
        engine->processRack(left.data(), right.data(), left.size(), leftControls, rightControls, parallel, 120, false);
        std::vector<float> expectedLeft(left.size()), expectedRight(left.size());
        expectedLeft[latency] = expected[0];
        expectedRight[latency] = expected[1];
        expect(left == expectedLeft && right == expectedRight, "Counterphase split, bypass, or impulse alignment failed");
    };
    renderParallel(25.0f, true, { -0.25f, -0.125f });
    renderParallel(50.0f, true, {});
    renderParallel(50.0f, false, { 0.5f, -0.25f });

    constexpr auto monoSlots = slotBit(Slot::phaseInverter);
    const RackPlayback mono { RackChain { defaultRackOrder, monoSlots } };
    const auto renderMono = [&](bool invertLeft, float expected)
    {
        engine->prepareRig(rate, {}, mode);
        leftControls[index(Param::phaseInverterOn)] = 1.0f;
        leftControls[index(Param::phaseInvertLeft)] = invertLeft ? 1.0f : 0.0f;
        leftControls[index(Param::phaseInvertRight)] = invertLeft ? 0.0f : 1.0f;
        std::vector<float> signal(latency + 64), reference(signal.size());
        signal[0] = 0.5f;
        reference[latency] = expected;
        engine->processRack(signal.data(), nullptr, signal.size(), leftControls, rightControls, mono, 120, false);
        expect(signal == reference, "Mono output did not use the left polarity switch exclusively");
    };
    renderMono(true, -0.5f);
    renderMono(false, 0.5f);
}
} // namespace

void runPhaseInverterTests()
{
    independentChannels();
    for (const auto sampleRate : { 22050.0, 48000.0, 96000.0, 192000.0 })
        smoothSwitching(sampleRate);
    rackProcessing();
}
} // namespace cyfrin::test
