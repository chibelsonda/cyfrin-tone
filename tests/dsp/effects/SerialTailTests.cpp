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

/// Compare a detached time-effect return through Vector with the same return in an uninterrupted rack.
void verifyEqHandoff(unsigned rate, Slot equalizer, ParallelSection section, Slot timeEffect = Slot::digitalDelay)
{
    constexpr auto branch = Slot::cleanBoost;
    auto order = defaultRackOrder;
    auto position = order.begin();
    for (const auto slot : { branch, timeEffect, equalizer })
        std::iter_swap(position++, std::ranges::find(order, slot));
    const auto upstream = section.active() ? slotBit(branch) : SlotMask {};
    const auto eqMask = slotBit(equalizer);
    const RackChain outgoing { order, upstream | slotBit(timeEffect) | eqMask, section };
    const RackChain incoming { order, eqMask };

    auto settings = defaults();
    settings[index(Param::protection)] = settings[index(Param::output)] = 0.0f;
    settings[index(Param::digitalDelayOn)] = settings[index(Param::eqOn)] = 1.0f;
    settings[index(Param::digitalDelayTime)] = 115.0f;
    settings[index(Param::digitalDelayFeedback)] = settings[index(Param::digitalDelaySync)] = 0.0f;
    settings[index(Param::digitalDelayMix)] = 100.0f;
    settings[index(Param::plateOn)] = 1.0f;
    settings[index(Param::platePreDelay)] = 95.0f;
    settings[index(Param::plateMix)] = 100.0f;
    settings[index(Param::eqFrequency)] = 1020.0f;
    settings[index(Param::eqGain)] = 12.0f;
    settings[index(Param::eqQ)] = 0.7f;
    settings[index(Param::branchBlend)] = 100.0f;

    enum class Run { old, fresh, carry, clear, changed, automated, reinserted, legacy };
    const auto render = [&](Run run, bool withNewNote)
    {
        SignalRouting routing;
        routing.restore(run == Run::fresh ? incoming : outgoing);
        Engine engine;
        engine.prepareRig(rate, {}, CabinetConvolution::standard, true);
        std::array controls { settings, settings };
        const auto process = [&](float* left, float* right, std::size_t frames)
        {
            engine.processRack(left, right, frames, controls[0], controls[1], routing.audioPlayback(), 120.0, false);
        };
        const auto seedFrames = rate / 60 + 23;
        std::vector<float> seedLeft(seedFrames), seedRight(seedFrames);
        if (run != Run::fresh)
        {
            seedLeft.front() = 0.3f;
            seedRight.front() = -0.17f;
        }
        process(seedLeft.data(), seedRight.data(), seedFrames);
        if (run == Run::reinserted)
        {
            routing.restore(RackChain { order, outgoing.included & ~eqMask, section });
            routing.restore(outgoing);
        }
        if (run != Run::old && run != Run::fresh)
            routing.restore(incoming, {}, run == Run::clear ? TailRecall::clear : TailRecall::carry,
                            run == Run::legacy ? SlotMask {} : eqMask);
        if (run == Run::changed)
            controls[bankOf(equalizer)][index(Param::eqGain)] = -12.0f;

        const auto frames = rate / 5;
        const auto newNote = rate / 16;
        std::array result { std::vector<float>(frames), std::vector<float>(frames) };
        if (withNewNote)
        {
            result[0][newNote] = 0.2f;
            result[1][newNote] = -0.11f;
        }
        constexpr std::size_t block = 127;
        for (std::size_t i = 0; i < frames; i += block)
        {
            if (run == Run::automated && i >= rate / 24)
                controls[bankOf(equalizer)][index(Param::eqGain)] = -12.0f;
            process(result[0].data() + i, result[1].data() + i, std::min<std::size_t>(block, frames - i));
        }
        return result;
    };
    const auto expectedTail = render(Run::old, false);
    const auto fresh = render(Run::fresh, true);
    const auto carried = render(Run::carry, true);
    const auto cleared = render(Run::clear, true);
    for (std::size_t channel = 0; channel < carried.size(); ++channel)
    {
        expect(std::ranges::any_of(expectedTail[channel], [](float sample) { return std::abs(sample) > 0.0001f; }),
               "The Vector fixture did not generate an audible decay");
        // The sample after the repeat includes Vector's filter response and detects a dry shortcut.
        for (std::size_t frame = 0; frame < carried[channel].size(); ++frame)
        {
            expect(std::abs(carried[channel][frame] - (expectedTail[channel][frame] + fresh[channel][frame])) < 2.0e-6f,
                   "The outgoing stereo tail did not cross Vector at its original level, tone, and time");
            expect(std::abs(cleared[channel][frame] - fresh[channel][frame]) < 2.0e-6f,
                   "Clear tails sent an old repeat through Vector");
        }
    }
    for (const auto run : { Run::changed, Run::automated, Run::reinserted, Run::legacy })
        for (const auto& channel : render(run, false))
            expect(std::ranges::all_of(channel, [](float sample) { return std::abs(sample) < 1.0e-6f; }),
                   "An EQ without matching controls or recall permission passed an outgoing repeat");
}
} // namespace

/// Verify serial effects and shared Vector returns at standard and high sample rates.
void runSerialTailTests()
{
    for (const auto rate : { 48000u, 192000u })
    {
        verifySerialHandoff(rate, Slot::reverb, false);
        verifySerialHandoff(rate, Slot::reverb2, true);
        verifyEqHandoff(rate, Slot::equalizer, {});
        verifyEqHandoff(rate, Slot::equalizer2, { 0, 0, 1 });
        verifyEqHandoff(rate, Slot::equalizer, { 0, 1, 1 });
        verifyEqHandoff(rate, Slot::equalizer, {}, Slot::plateReverb);
    }
}
} // namespace cyfrin::test
