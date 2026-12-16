#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>

namespace cyfrin::test
{
namespace
{
/// Compare both mixed serial orders with uninterrupted older and fresh incoming notes.
void verifySerialHandoff(unsigned rate, Slot hall, bool hallFirst)
{
    constexpr auto drive = Slot::cleanBoost;
    constexpr auto delay = Slot::digitalDelay;
    auto order = defaultRackOrder;
    auto next = order.begin();
    for (auto slot : { drive, hallFirst ? hall : delay, hallFirst ? delay : hall })
        std::iter_swap(next++, std::ranges::find(order, slot));
    const RackChain outgoing { order, slotBit(drive) | slotBit(hall) | slotBit(delay) };
    const RackChain incoming { order, slotBit(drive) | slotBit(hall) };

    auto settings = defaults();
    settings[index(Param::protection)] = settings[index(Param::output)] = 0;
    settings[index(Param::cleanBoostOn)] = settings[index(Param::reverbOn)] = settings[index(Param::digitalDelayOn)] = 1.0f;
    settings[index(Param::cleanBoostGain)] = 3.0f;
    settings[index(Param::digitalDelayTime)] = 100.0f;
    settings[index(Param::digitalDelayFeedback)] = settings[index(Param::digitalDelaySync)] = 0.0f;
    settings[index(Param::digitalDelayMix)] = 100.0f;
    settings[index(Param::reverbMix)] = parameters[index(Param::reverbMix)].maximum;
    settings[index(Param::reverbDecay)] = 2.0f;

    enum class Run { uninterrupted, fresh, carry, clear };
    const auto render = [&](Run run, bool withNewNote)
    {
        SignalRouting routing;
        routing.restore(run == Run::fresh ? incoming : outgoing);
        Engine engine;
        engine.prepareRig(rate, {}, CabinetConvolution::standard, true);
        constexpr std::size_t block = 127;
        const auto process = [&](float* left, float* right, std::size_t frames)
        {
            for (std::size_t i = 0; i < frames; i += block)
                engine.processRack(left + i, right + i, std::min(block, frames - i), settings, settings,
                                   routing.audioPlayback(), 120.0, false);
        };
        const auto seedFrames = rate / 48 + 27;
        std::vector<float> seedLeft(seedFrames), seedRight(seedFrames);
        if (run != Run::fresh)
        {
            seedLeft.front() = 0.35f;
            seedRight.front() = -0.12f;
        }
        process(seedLeft.data(), seedRight.data(), seedFrames);
        if (run == Run::carry || run == Run::clear)
            routing.restore(incoming, run == Run::clear ? slotBit(hall) : SlotMask {},
                            run == Run::carry ? TailRecall::carry : TailRecall::clear);
        const auto frames = rate / 3;
        const auto note = rate / 16;
        std::array response { std::vector<float>(frames), std::vector<float>(frames) };
        if (withNewNote)
        {
            response[0][note] = 0.16f;
            response[1][note] = -0.09f;
        }
        process(response[0].data(), response[1].data(), frames);
        return response;
    };

    const auto old = render(Run::uninterrupted, false);
    const auto fresh = render(Run::fresh, true);
    const auto carried = render(Run::carry, true);
    const auto cleared = render(Run::clear, true);
    for (std::size_t channel = 0; channel < old.size(); ++channel)
    {
        const auto lateField = std::span(old[channel]).subspan(rate / 9);
        expect(std::ranges::any_of(lateField, [](float value) { return std::abs(value) > 0.01f; }),
               "The serial hall fixture did not generate an audible tail");
        expect(std::ranges::equal(cleared[channel], fresh[channel], [](float actual, float expected)
        {
            return std::abs(actual - expected) < 1.0e-6f;
        }), "Clear tails retained audio from the previous serial rack");
        for (std::size_t frame = 0; frame < carried[channel].size(); ++frame)
            expect(std::abs(carried[channel][frame] - (old[channel][frame] + fresh[channel][frame])) < 2.0e-6f,
                   "The serial handoff cut the hall tail, changed its timing, or fed new notes into the removed delay");
    }
}
} // namespace

/// Verify a shared or separately draining Hall in both serial orders at standard and high sample rates.
void runSerialTailTests()
{
    for (const auto rate : { 48000u, 192000u })
    {
        verifySerialHandoff(rate, Slot::reverb, false);
        verifySerialHandoff(rate, Slot::reverb2, true);
    }
}
} // namespace cyfrin::test
