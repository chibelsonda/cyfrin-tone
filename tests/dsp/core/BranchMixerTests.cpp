#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "features/effects/utility/BranchMixer.h"

#include <cmath>
#include <vector>

namespace cyfrin::test
{
namespace
{
constexpr double rate = 48000.0;

void levelsAndBalance()
{
    BranchMixer mixer;
    mixer.prepare(rate);
    constexpr Stereo a { 0.6f, 0.3f }, b { 0.2f, 0.4f };
    for (const auto amount : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        expect(mixer.process(a, b, amount, true) == blend(a, b, amount), "Default branch controls changed the legacy blend");

    auto values = defaults();
    values[index(Param::branchALevel)] = -6.0206f;
    values[index(Param::branchBLevel)] = 6.0206f;
    values[index(Param::branchAPan)] = -100.0f;
    values[index(Param::branchBPan)] = 100.0f;
    mixer.configure(values, true);
    const auto stereo = mixer.process(a, b, 0.25f, true);
    const auto mono = mixer.process(a, b, 0.25f, false);
    expect(std::abs(stereo[0] - 0.225f) < 1.0e-6f && std::abs(stereo[1] - 0.20f) < 1.0e-6f,
           "The branch mixer did not balance or scale each branch independently");
    expect(std::abs(mono[0] - 0.325f) < 1.0e-6f && std::abs(mono[1] - 0.3125f) < 1.0e-6f,
           "Branch pan altered the gain of a mono rig");

    values[index(Param::branchAMute)] = 1.0f;
    mixer.configure(values, true);
    expect(std::abs(mixer.process(a, b, 0.25f, true)[1] - 0.20f) < 1.0e-6f
           && mixer.process(a, b, 0.25f, true)[0] == 0.0f, "Muting branch A changed branch B");
    values[index(Param::branchBMute)] = 1.0f;
    mixer.configure(values, true);
    expect(mixer.process(a, b, 0.25f, true) == Stereo {}, "Muting both branches left output from the mixer");
}

void smoothMute()
{
    BranchMixer mixer;
    mixer.prepare(rate);
    auto values = defaults();
    constexpr Stereo a { 0.5f, 0.0f }, b { 0.0f, 0.25f };
    const auto independent = mixer.process(a, b, 0.5f, true)[1];
    auto previous = mixer.process(a, b, 0.5f, true)[0];
    values[index(Param::branchAMute)] = 1.0f;
    mixer.configure(values, false);
    for (int i = 0; i < 9000; ++i)
    {
        const auto next = mixer.process(a, b, 0.5f, true);
        expect(next[1] == independent && next[0] <= previous && previous - next[0] < 0.001f,
               "Branch mute jumped or changed the other branch during the fade");
        previous = next[0];
    }
    expect(previous == 0.0f, "The muted branch did not settle to silence");
}

void compensatedRack()
{
    constexpr auto members = slotBit(Slot::drive) | slotBit(Slot::phaseInverter);
    constexpr auto mode = CabinetConvolution::standard;
    const auto latency = Engine::latencyFor(mode, members, rate);
    expect(latency == Engine::latencyFor(mode), "Branch mixing changed the reported rig latency");
    auto values = defaults();
    values[index(Param::input)] = values[index(Param::output)] = values[index(Param::protection)] = 0.0f;
    values[index(Param::driveOn)] = 0.0f;
    values[index(Param::branchBlend)] = 75.0f;
    values[index(Param::branchALevel)] = -6.0206f;
    values[index(Param::branchAPan)] = 100.0f;
    values[index(Param::branchBPan)] = -100.0f;
    const auto engine = std::make_unique<Engine>();
    engine->prepareRig(rate, {}, mode);
    const RackPlayback split { RackChain { defaultRackOrder, members, { 0, 1, 1 } } };
    std::vector<float> left(latency + 64), right(left.size()), expectedLeft(left.size()), expectedRight(right.size());
    left[0] = 0.5f;
    right[0] = 0.25f;
    expectedLeft[latency] = 0.375f;
    expectedRight[latency] = 0.25f * dbToGain(-6.0206f) * 0.25f;
    engine->processRack(left.data(), right.data(), left.size(), values, defaults(), split, 120, false);
    expect(left == expectedLeft && right == expectedRight, "The mixer moved a branch transient or changed its routing");

    engine->prepareRig(rate, {}, mode);
    values[index(Param::branchAMute)] = values[index(Param::branchBMute)] = 1.0f;
    const RackPlayback serial { RackChain { defaultRackOrder, members } };
    std::fill(left.begin(), left.end(), 0.0f);
    std::fill(expectedLeft.begin(), expectedLeft.end(), 0.0f);
    left[0] = expectedLeft[latency] = 0.5f;
    engine->processRack(left.data(), nullptr, left.size(), values, defaults(), serial, 120, false);
    expect(left == expectedLeft, "Stored branch mutes altered a serial rig");
}
} // namespace

void runBranchMixerTests()
{
    levelsAndBalance();
    smoothMute();
    compensatedRack();
}
} // namespace cyfrin::test
