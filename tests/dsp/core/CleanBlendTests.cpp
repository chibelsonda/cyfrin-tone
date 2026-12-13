#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace cyfrin::test
{
namespace
{
Values blendSettings()
{
    auto values = defaults();
    values[index(Param::output)] = values[index(Param::protection)] = 0.0f;
    values[index(Param::phaseInverterOn)] = values[index(Param::phaseInvertLeft)] = 1.0f;
    return values;
}

void alignmentAndBypass()
{
    constexpr auto rate = 48000.0;
    constexpr auto mode = CabinetConvolution::lowLatency;
    constexpr auto members = slotBit(Slot::polyphonicPitch) | slotBit(Slot::phaseInverter);
    const auto latency = Engine::latencyFor(mode, members, rate);
    const RackPlayback playback { RackChain { defaultRackOrder, members, { 0, 1, 1 } } };
    auto values = blendSettings();
    values[index(Param::polyPitchOn)] = 0.0f;
    values[index(Param::abyMode)] = static_cast<float>(AbyMode::b);
    values[index(Param::input)] = 6.0f;
    values[index(Param::output)] = -12.0f;
    constexpr Stereo clean { 0.5f, 0.25f };
    const auto processed = Stereo { -clean[0] * dbToGain(6.0f) * dbToGain(-12.0f),
                                     clean[1] * dbToGain(6.0f) * dbToGain(-12.0f) };
    auto engine = std::make_unique<Engine>();
    const auto check = [&](Stereo expected, bool hostBypass = false)
    {
        engine->prepareRig(rate, {}, mode);
        std::vector<float> left(latency + 24), right(left.size());
        left.front() = clean[0];
        right.front() = clean[1];
        engine->processRack(left.data(), right.data(), left.size(), values, defaults(), playback, 120.0, hostBypass);
        for (std::size_t i = 0; i < left.size(); ++i)
        {
            const auto target = i == latency ? expected : Stereo {};
            expect(std::abs(left[i] - target[0]) < 1.0e-6f && std::abs(right[i] - target[1]) < 1.0e-6f,
                   "Clean blend changed the dry level or shifted a compensated stereo transient");
        }
    };
    check(processed);
    values[index(Param::mix)] = 0.0f;
    check(clean);
    values[index(Param::mix)] = 35.0f;
    check(blend(clean, processed, 0.35f));
    check(clean, true);
    values[index(Param::bypass)] = 1.0f;
    check(clean);
}

void smoothAutomation(double rate)
{
    constexpr auto mode = CabinetConvolution::standard;
    constexpr auto members = slotBit(Slot::phaseInverter);
    const RackPlayback playback { RackChain { defaultRackOrder, members } };
    auto engine = std::make_unique<Engine>();
    engine->prepareRig(rate, {}, mode);
    auto values = blendSettings();
    std::array<float, 256> block;
    const auto render = [&]
    {
        block.fill(0.5f);
        engine->processRack(block.data(), nullptr, block.size(), values, defaults(), playback, 120.0, false);
    };
    const auto latency = Engine::latencyFor(mode, members, rate);
    for (std::size_t samples = 0; samples <= latency; samples += block.size())
        render();
    expect(block.back() == -0.5f, "Default mix did not preserve the processed rig in mono");

    auto previous = block.back();
    values[index(Param::mix)] = 0.0f;
    const auto maxStep = timeCoefficient(7.0f, rate) + 1.0e-6f;
    for (int samples = 0; samples < static_cast<int>(0.12 * rate); samples += static_cast<int>(block.size()))
    {
        render();
        for (const auto sample : block)
        {
            expect(sample >= previous && sample - previous <= maxStep, "Mix automation produced an abrupt or reversed step");
            previous = sample;
        }
    }
    expect(std::abs(previous - 0.5f) < 1.0e-5f, "Mix automation did not settle on the dry mono signal");
}
} // namespace

void runCleanBlendTests()
{
    alignmentAndBypass();
    for (const auto rate : { 22050.0, 48000.0, 192000.0 })
        smoothAutomation(rate);
}
} // namespace cyfrin::test
