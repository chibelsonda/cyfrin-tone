#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/effects/utility/AbyRouter.h"

#include <cmath>
#include <vector>

namespace cyfrin::test
{
namespace
{
void switching(double rate)
{
    AbyRouter router;
    router.prepare(rate);
    constexpr float blend = 0.33f;
    expect(router.position(blend) == blend, "Default Y mode changed the existing branch blend");
    const auto frames = static_cast<int>(std::round(0.012 * rate));
    const auto transition = [&](AbyMode mode, float start, float target)
    {
        router.configure(mode, false);
        auto previous = start;
        for (int i = 1; i <= frames; ++i)
        {
            // Automation repeats the same selection in each block. That must not restart the fade.
            if (i % 64 == 0)
                router.configure(mode, false);
            const auto value = router.position(blend);
            const auto expected = std::lerp(start, target, static_cast<float>(i) / static_cast<float>(frames));
            expect(std::abs(value - expected) < 0.00003f && std::abs(value - previous) <= 1.001f / frames,
                   "ABY switching jumped or did not follow the 12 ms crossfade");
            previous = value;
        }
        expect(previous == target, "ABY switching did not settle on the exact requested endpoint");
    };
    transition(AbyMode::b, blend, 1.0f);
    expect(router.position(0.0f) == 1.0f, "Blend changed the audible path in B mode");
    transition(AbyMode::a, 1.0f, 0.0f);
    expect(router.position(1.0f) == 0.0f, "Blend changed the audible path in A mode");
    transition(AbyMode::both, 0.0f, blend);
    expect(router.position(0.79f) == 0.79f, "Y mode did not restore the current Blend setting");

    router.configure(AbyMode::b, false);
    auto partial = 0.0f;
    for (int i = 0; i < frames / 3; ++i)
        partial = router.position(blend);
    router.configure(AbyMode::a, false);
    auto reversed = router.position(blend);
    expect(reversed < partial && partial - reversed <= 1.001f / frames, "ABY retargeting produced a discontinuity");
    for (int i = 1; i < frames; ++i)
        reversed = router.position(blend);
    expect(reversed == 0.0f, "ABY retargeting did not finish at the requested branch");
}

void rackRouting()
{
    constexpr double rate = 48000.0;
    constexpr auto mode = CabinetConvolution::standard;
    constexpr auto members = slotBit(Slot::drive) | slotBit(Slot::phaseInverter);
    const auto latency = Engine::latencyFor(mode, members, rate);
    const RackPlayback split { RackChain { defaultRackOrder, members, { 0, 1, 1 } } };
    const RackPlayback serial { RackChain { defaultRackOrder, members } };
    auto engine = std::make_unique<Engine>();
    auto values = defaults();
    values[index(Param::driveOn)] = 0.0f;
    values[index(Param::phaseInverterOn)] = values[index(Param::phaseInvertLeft)] = 1.0f;
    values[index(Param::input)] = values[index(Param::output)] = values[index(Param::protection)] = 0.0f;
    values[index(Param::branchBlend)] = 25.0f;
    values[index(Param::branchAPan)] = -100.0f;
    const auto verify = [&](const RackPlayback& rack, AbyMode selection, Stereo expected)
    {
        engine->prepareRig(rate, {}, mode);
        values[index(Param::abyMode)] = static_cast<float>(selection);
        std::vector<float> left(latency + 31), right(left.size()), expectedLeft(left.size()), expectedRight(left.size());
        left[0] = 0.5f;
        right[0] = 0.25f;
        expectedLeft[latency] = expected[0];
        expectedRight[latency] = expected[1];
        engine->processRack(left.data(), right.data(), left.size(), values, defaults(), rack, 120, false);
        expect(left == expectedLeft && right == expectedRight, "ABY did not respect alignment, mixer controls, or the selected branch");
    };
    verify(split, AbyMode::a, { 0.5f, 0.0f });
    verify(split, AbyMode::b, { -0.5f, 0.25f });
    verify(split, AbyMode::both, { 0.25f, 0.0625f });
    verify(serial, AbyMode::a, { -0.5f, 0.25f });
    verify(serial, AbyMode::b, { -0.5f, 0.25f });

    engine->prepareRig(rate, {}, mode);
    values[index(Param::abyMode)] = static_cast<float>(AbyMode::a);
    values[index(Param::branchAMute)] = 1.0f;
    std::array<float, 4096> left, right;
    const auto feed = [&]
    {
        left.fill(0.5f);
        right.fill(0.25f);
        engine->processRack(left.data(), right.data(), left.size(), values, defaults(), split, 120, false);
    };
    feed();
    expect(left.back() == 0.0f && right.back() == 0.0f, "A mode ignored the selected branch mute");
    values[index(Param::abyMode)] = static_cast<float>(AbyMode::b);
    feed();
    expect(std::abs(left.front()) < 0.005f && left.back() == -0.5f && right.back() == 0.25f,
           "Switching in a running rig jumped or left the wrong branch audible");
}
} // namespace

void runAbyRouterTests()
{
    for (const auto rate : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 })
        switching(rate);
    rackRouting();
}
} // namespace cyfrin::test
