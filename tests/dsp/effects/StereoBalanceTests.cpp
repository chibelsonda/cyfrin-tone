#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/effects/utility/StereoBalance.h"

#include <cmath>
#include <memory>
#include <vector>

namespace cyfrin::test
{
namespace
{
void balanceAndSlew(double rate)
{
    constexpr Stereo input { 0.5f, -0.25f };
    StereoBalance balance;
    balance.prepare(rate);
    expect(balance.process(input, true) == input, "Centered balance changed the stereo samples");
    auto values = defaults();
    const auto set = [&](float position, bool immediate)
    {
        values[index(Param::stereoBalancePosition)] = position;
        balance.configure(values, immediate);
    };
    set(-50, true);
    expect(balance.process(input, true) == Stereo { 0.5f, -0.125f }, "Left balance changed the wrong channel");
    set(100, true);
    expect(balance.process(input, true) == Stereo { 0, -0.25f }, "Hard right did not isolate the right channel");
    set(-100, false);
    auto previous = Stereo { 0, -0.25f };
    const auto frames = static_cast<int>(std::ceil(0.012 * rate));
    const auto maxGainStep = static_cast<float>(2.0 / (0.012 * rate)) + 1.0e-7f;
    for (auto frame = 0; frame < frames + 1; ++frame)
    {
        if (frame % 64 == 0)
            balance.configure(values, false);
        const auto sample = balance.process(input, true);
        expect(sample[0] >= previous[0] && sample[0] - previous[0] <= input[0] * maxGainStep
               && sample[1] >= previous[1] && sample[1] - previous[1] <= -input[1] * maxGainStep,
               "Live balance jumped, reversed, or overshot while sweeping across the stereo image");
        previous = sample;
    }
    expect(previous == Stereo { 0.5f, 0 }, "The full sweep left signal in the muted channel");
    expect(balance.process(input, false) == input, "Balance changed a mono signal at the left endpoint");
    set(0, false);
    for (auto frame = 0; frame < frames; ++frame)
        previous = balance.process(input, true);
    expect(previous == input, "Returning balance to center did not restore unity exactly");
}

void rackSlots()
{
    constexpr auto rate = 48000.0;
    constexpr auto mode = CabinetConvolution::standard;
    constexpr auto slots = slotBit(Slot::stereoBalance) | slotBit(Slot::stereoBalance2);
    const auto latency = Engine::latencyFor(mode, slots, rate);
    expect(latency == Engine::latencyFor(mode), "Stereo balance added latency to the rig");
    const RackPlayback rack { RackChain { defaultRackOrder, slots, { 0, 1, 1 } } };
    auto values = defaults();
    values[index(Param::input)] = values[index(Param::output)] = values[index(Param::protection)] = 0;
    values[index(Param::branchBlend)] = 25.0f;
    auto copies = values;
    values[index(Param::stereoBalanceOn)] = copies[index(Param::stereoBalanceOn)] = 1;
    values[index(Param::stereoBalancePosition)] = -100;
    copies[index(Param::stereoBalancePosition)] = 100;

    auto engine = std::make_unique<Engine>();
    const auto render = [&](bool stereo, Stereo expected)
    {
        engine->prepareRig(rate, {}, mode);
        std::vector<float> left(latency + 64), right(left.size()), expectedLeft(left.size()), expectedRight(left.size());
        left[0] = 0.5f;
        right[0] = 0.25f;
        expectedLeft[latency] = expected[0];
        expectedRight[latency] = expected[1];
        engine->processRack(left.data(), stereo ? right.data() : nullptr, left.size(), values, copies, rack, 120, false);
        expect(left == expectedLeft && (!stereo || right == expectedRight),
               "Split rig balance, duplicate bypass, or mono impulse alignment was incorrect");
    };
    render(true, { 0.375f, 0.0625f });
    render(false, { 0.5f, 0.0f });
    copies[index(Param::stereoBalanceOn)] = 0;
    render(true, { 0.5f, 0.0625f });
}
} // namespace

void runStereoBalanceTests()
{
    for (auto rate : { 22050.0, 48000.0, 96000.0, 192000.0 })
        balanceAndSlew(rate);
    rackSlots();
}
} // namespace cyfrin::test
