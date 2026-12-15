#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace cyfrin::test
{
namespace
{
/// Check that branch repeats still excite an outgoing delay and plate across a fixed bypass delay between them.
void drainThroughCommonEffects()
{
    constexpr int rate = 48000;
    constexpr std::size_t seedFrames = 1024, blockSize = 64, frames = 16384, newNoteFrame = 2048;
    constexpr auto flanger = Slot::throughZeroFlanger, branchDelay = Slot::digitalDelay;
    constexpr auto commonDelay = Slot::digitalDelay2, reverb = Slot::plateReverb;
    auto order = defaultRackOrder;
    auto position = order.begin();
    for (const auto slot : { flanger, branchDelay, commonDelay, Slot::amp, reverb })
        std::iter_swap(position++, std::ranges::find(order, slot));
    const auto members = slotBit(flanger) | slotBit(branchDelay) | slotBit(commonDelay) | slotBit(reverb);
    const RackChain outgoing { order, members, { 0, 1, 1 } };

    auto values = defaults();
    values[index(Param::output)] = 0.0f;
    values[index(Param::throughZeroFlangerOn)] = 0.0f;
    values[index(Param::branchAMute)] = 1.0f;
    values[index(Param::branchBPan)] = 35.0f;
    values[index(Param::branchBlend)] = 70.0f;
    values[index(Param::digitalDelayOn)] = values[index(Param::plateOn)] = 1.0f;
    values[index(Param::digitalDelaySync)] = values[index(Param::digitalDelayFeedback)] = 0.0f;
    values[index(Param::digitalDelayTime)] = 100.0f;
    values[index(Param::digitalDelayMix)] = values[index(Param::plateMix)] = 100.0f;
    values[index(Param::platePreDelay)] = 35.0f;

    const auto render = [&](TailRecall recall, SlotMask retained = {}, bool keepBranch = false, bool playNewNote = false)
    {
        auto primary = values, duplicate = values;
        duplicate[index(Param::digitalDelayTime)] = 55.0f;
        if (keepBranch)
            primary[index(Param::digitalDelayMix)] = 0.0f;
        SignalRouting routing;
        routing.restore(outgoing);
        Engine engine;
        engine.prepareRig(rate, {}, CabinetConvolution::standard, true);
        const auto process = [&](float* left, float* right, std::size_t length)
        {
            engine.processRack(left, right, length, primary, duplicate, routing.audioPlayback(), 120, false);
        };
        std::array<float, seedFrames> left {}, right {};
        left[0] = 0.5f;
        right[0] = -0.25f;
        process(left.data(), right.data(), seedFrames);
        if (recall != TailRecall::none)
        {
            if (!keepBranch)
            {
                primary[index(Param::digitalDelayTime)] = 700.0f;
                primary[index(Param::branchBMute)] = 1.0f;
            }
            if (!retained.test(index(commonDelay)))
                duplicate[index(Param::digitalDelayTime)] = 700.0f;
            if (!retained.test(index(reverb)))
                primary[index(Param::plateMix)] = 0.0f;
            const auto keptBranches = keepBranch ? slotBit(flanger) | slotBit(branchDelay) : SlotMask {};
            routing.restore({ order, retained | keptBranches, keepBranch ? outgoing.parallel : ParallelSection {} }, {}, recall);
        }
        std::array response { std::vector<float>(frames), std::vector<float>(frames) };
        if (playNewNote)
        {
            response[0][newNoteFrame] = 0.25f;
            response[1][newNoteFrame] = -0.125f;
        }
        for (std::size_t offset = 0; offset < frames; offset += blockSize)
            process(response[0].data() + offset, response[1].data() + offset, blockSize);
        return response;
    };
    const auto reference = render(TailRecall::none);
    const auto carried = render(TailRecall::carry);
    const auto cleared = render(TailRecall::clear);
    const auto mixed = render(TailRecall::carry, slotBit(reverb));
    const auto reversed = render(TailRecall::carry, slotBit(commonDelay));
    const auto withNewNote = render(TailRecall::carry, slotBit(commonDelay), false, true);
    const auto commonOnlyReference = render(TailRecall::none, {}, true);
    const auto commonOnly = render(TailRecall::carry, slotBit(reverb), true);
    const auto reverseCommonOnly = render(TailRecall::carry, slotBit(commonDelay), true);
    const auto audible = [](float sample) { return std::abs(sample) > 1.0e-4f; };
    const auto matches = [](float a, float b) { return std::abs(a - b) < 1.0e-6f; };
    expect(std::ranges::any_of(carried[0], audible) && std::ranges::any_of(carried[1], audible),
           "The removed branch repeat did not excite the outgoing common plate reverb");
    for (std::size_t channel = 0; channel < carried.size(); ++channel)
    {
        expect(std::ranges::equal(carried[channel], reference[channel], matches)
               && std::ranges::none_of(cleared[channel], audible),
               "The shared outgoing tail changed timing or sound, or Clear tails kept it");
        expect(std::ranges::equal(mixed[channel], reference[channel], matches)
               && std::ranges::equal(reversed[channel], reference[channel], matches),
               "The mixed common path did not preserve the outgoing decay in both processor orders");
        expect(std::ranges::any_of(commonOnly[channel], audible)
               && std::ranges::equal(commonOnly[channel], commonOnlyReference[channel], matches)
               && std::ranges::equal(reverseCommonOnly[channel], commonOnlyReference[channel], matches),
               "Removing only a common processor lost its pending repeat");
        // The new note crosses the fresh common delay once. It must never excite the plate that is draining the old input.
        constexpr auto newEcho = newNoteFrame + Engine::latency + 2640;
        const auto amplitude = channel == 0 ? 0.25f : -0.125f;
        expect(std::abs(withNewNote[channel][newEcho] - amplitude) < 1.0e-6f
               && std::equal(withNewNote[channel].begin() + newEcho + 4, withNewNote[channel].end(),
                             reversed[channel].begin() + newEcho + 4, matches),
               "The new note failed to reach the retained delay or leaked into the removed plate");
    }
}

/// Compare four alternating post-join effects against an uninterrupted render and isolate new notes.
void drainInterleavedCommonEffects()
{
    constexpr int rate = 48000;
    constexpr std::size_t seedFrames = 1024, blockSize = 64, frames = 24576, noteFrame = 3072;
    const auto kept = slotBit(Slot::digitalDelay2) | slotBit(Slot::plateReverb);
    const auto removed = slotBit(Slot::roomReverb) | slotBit(Slot::springReverb);
    const auto branch = slotBit(Slot::throughZeroFlanger) | slotBit(Slot::digitalDelay);

    auto settings = defaults();
    settings[index(Param::output)] = 0.0f;
    settings[index(Param::throughZeroFlangerOn)] = 0.0f;
    settings[index(Param::branchAMute)] = 1.0f;
    settings[index(Param::digitalDelayOn)] = 1.0f;
    settings[index(Param::digitalDelaySync)] = settings[index(Param::digitalDelayFeedback)] = 0.0f;
    settings[index(Param::digitalDelayModulation)] = settings[index(Param::plateModulation)] = 0.0f;
    settings[index(Param::digitalDelayTime)] = 100.0f;
    settings[index(Param::digitalDelayMix)] = 100.0f;
    settings[index(Param::roomOn)] = settings[index(Param::springOn)] = settings[index(Param::plateOn)] = 1.0f;
    settings[index(Param::roomMix)] = settings[index(Param::springMix)] = settings[index(Param::plateMix)] = 100.0f;
    settings[index(Param::roomPreDelay)] = settings[index(Param::springPreDelay)] = 20.0f;
    settings[index(Param::platePreDelay)] = 35.0f;

    enum class Render { reference, oldNote, bothNotes, newNote, skippedRemoval };
    const auto render = [&](bool endsWithRetained, Render mode)
    {
        auto order = defaultRackOrder;
        const auto stages = endsWithRetained
            ? std::array { Slot::roomReverb, Slot::digitalDelay2, Slot::amp, Slot::springReverb, Slot::plateReverb }
            : std::array { Slot::digitalDelay2, Slot::roomReverb, Slot::amp, Slot::plateReverb, Slot::springReverb };
        auto position = order.begin();
        for (const auto slot : { Slot::throughZeroFlanger, Slot::digitalDelay })
            std::iter_swap(position++, std::ranges::find(order, slot));
        for (const auto slot : stages)
            std::iter_swap(position++, std::ranges::find(order, slot));
        const RackChain outgoing { order, branch | kept | removed, { 0, 1, 1 } };
        const RackChain incoming { order, kept };
        auto primary = settings, duplicate = settings;
        duplicate[index(Param::digitalDelayTime)] = 45.0f;
        SignalRouting routing;
        routing.restore(outgoing);
        Engine engine;
        engine.prepareRig(rate, {}, CabinetConvolution::standard, true);
        const auto process = [&](float* left, float* right, std::size_t length)
        {
            engine.processRack(left, right, length, primary, duplicate, routing.audioPlayback(), 120, false);
        };
        std::array<float, seedFrames> left {}, right {};
        if (mode != Render::newNote)
        {
            left.front() = 0.5f;
            right.front() = -0.25f;
        }
        process(left.data(), right.data(), seedFrames);
        if (mode != Render::reference)
        {
            if (mode == Render::skippedRemoval)
            {
                routing.restore({ order, outgoing.included & ~slotBit(Slot::roomReverb), outgoing.parallel });
                routing.restore(outgoing);
            }
            primary[index(Param::roomMix)] = primary[index(Param::springMix)] = 0.0f;
            // The new-note reference plays the same incoming rig with no detached return.
            routing.restore(incoming, {}, mode == Render::newNote ? TailRecall::clear : TailRecall::carry);
        }
        std::array response { std::vector<float>(frames), std::vector<float>(frames) };
        if (mode == Render::bothNotes || mode == Render::newNote)
        {
            response[0][noteFrame] = 0.25f;
            response[1][noteFrame] = -0.125f;
        }
        for (std::size_t offset = 0; offset < frames; offset += blockSize)
            process(response[0].data() + offset, response[1].data() + offset, blockSize);
        return response;
    };

    const auto audible = [](float sample) { return std::abs(sample) > 1.0e-5f; };
    const auto matches = [](float a, float b) { return std::abs(a - b) < 1.0e-6f; };
    for (const auto endsWithRetained : { true, false })
    {
        const auto reference = render(endsWithRetained, Render::reference);
        const auto oldNote = render(endsWithRetained, Render::oldNote);
        const auto both = render(endsWithRetained, Render::bothNotes);
        const auto fresh = render(endsWithRetained, Render::newNote);
        for (std::size_t channel = 0; channel < oldNote.size(); ++channel)
        {
            expect(std::ranges::any_of(oldNote[channel], audible)
                   && std::ranges::equal(oldNote[channel], reference[channel], matches),
                   "Alternating the common effects changed the outgoing decay");
            auto difference = both[channel];
            for (std::size_t frame = 0; frame < difference.size(); ++frame)
                difference[frame] -= oldNote[channel][frame];
            expect(std::ranges::any_of(fresh[channel], audible)
                   && std::ranges::equal(difference, fresh[channel], matches),
                   "The new note changed the detached decay instead of following the retained effects");
        }
    }
    const auto skipped = render(true, Render::skippedRemoval);
    expect(std::ranges::none_of(skipped[0], audible) && std::ranges::none_of(skipped[1], audible),
           "A skipped removal revived stale history in an interleaved path");
}
} // namespace

/// Compare detached stereo returns with both uninterrupted branches, including their mixer and timing.
void runBranchTailTests()
{
    constexpr int rate = 48000;
    constexpr std::size_t seedFrames = 1024, blockSize = 64, frames = 12288;
    constexpr auto delayA = Slot::digitalDelay, delayB = Slot::digitalDelay2;
    constexpr auto flanger = Slot::throughZeroFlanger;
    constexpr auto members = slotBit(flanger) | slotBit(delayA) | slotBit(delayB);
    auto order = defaultRackOrder;
    auto position = order.begin();
    for (const auto slot : { flanger, delayA, delayB })
        std::iter_swap(position++, std::ranges::find(order, slot));
    const RackChain outgoing { order, members, { 0, 2, 1 } };
    const RackChain incoming { order, {} };
    auto values = defaults();
    values[index(Param::output)] = 0.0f;
    values[index(Param::throughZeroFlangerOn)] = 0.0f;
    values[index(Param::digitalDelayOn)] = 1.0f;
    values[index(Param::digitalDelaySync)] = values[index(Param::digitalDelayFeedback)] = 0.0f;
    values[index(Param::digitalDelayMix)] = 100.0f;
    values[index(Param::branchALevel)] = -3.0f;
    values[index(Param::branchAPan)] = -60.0f;
    values[index(Param::branchBLevel)] = -9.0f;
    values[index(Param::branchBPan)] = 70.0f;
    values[index(Param::branchBlend)] = 60.0f;

    const auto render = [&](TailRecall recall, AbyMode mode, bool muteB)
    {
        auto primary = values, duplicate = values;
        primary[index(Param::abyMode)] = static_cast<float>(mode);
        primary[index(Param::branchBMute)] = muteB ? 1.0f : 0.0f;
        primary[index(Param::digitalDelayTime)] = 100.0f;
        duplicate[index(Param::digitalDelayTime)] = 180.0f;
        SignalRouting routing;
        routing.restore(outgoing);
        Engine engine;
        engine.prepare(rate);
        const auto process = [&](float* left, float* right, std::size_t length)
        {
            engine.processRack(left, right, length, primary, duplicate, routing.audioPlayback(), 120, false);
        };
        std::array<float, seedFrames> left {}, right {};
        left[0] = 0.5f;
        right[0] = -0.25f;
        process(left.data(), right.data(), seedFrames);
        if (recall != TailRecall::none)
        {
            // These incoming weights would silence or reverse the pan of the old tails if captured after retargeting.
            primary[index(Param::branchAPan)] = 100.0f;
            primary[index(Param::branchBPan)] = -100.0f;
            primary[index(Param::branchAMute)] = primary[index(Param::branchBMute)] = 1.0f;
            primary[index(Param::branchBlend)] = 0.0f;
            primary[index(Param::abyMode)] = static_cast<float>(AbyMode::a);
            primary[index(Param::digitalDelayTime)] = duplicate[index(Param::digitalDelayTime)] = 700.0f;
            routing.restore(incoming, {}, recall);
        }
        std::array response { std::vector<float>(frames), std::vector<float>(frames) };
        for (std::size_t offset = 0; offset < frames; offset += blockSize)
            process(response[0].data() + offset, response[1].data() + offset, blockSize);
        return response;
    };
    const auto reference = render(TailRecall::none, AbyMode::both, false);
    const auto carried = render(TailRecall::carry, AbyMode::both, false);
    const auto totalLatency = Engine::latency + ThroughZeroFlanger::referenceDelay(rate);
    const auto echoA = totalLatency + 4800 - seedFrames;
    const auto echoB = totalLatency + 8640 - seedFrames;
    expect(reference[0][echoA] > 0.13f && reference[1][echoA] < -0.02f
           && reference[0][echoB] > 0.03f && reference[1][echoB] < -0.05f,
           "The branch spillover reference did not produce two differently panned repeats");
    for (std::size_t channel = 0; channel < carried.size(); ++channel)
        expect(std::ranges::equal(carried[channel], reference[channel],
                                  [](float a, float b) { return std::abs(a - b) < 1.0e-6f; }),
               "Detaching the branches changed the repeat timing or outgoing mixer gains");
    for (const auto& silentB : { render(TailRecall::carry, AbyMode::a, false), render(TailRecall::carry, AbyMode::both, true) })
        expect(silentB[0][echoA] > 0.13f && silentB[0][echoB] == 0.0f && silentB[1][echoB] == 0.0f,
               "A muted or ABY-excluded branch leaked a detached delay");
    drainThroughCommonEffects();
    drainInterleavedCommonEffects();
}
} // namespace cyfrin::test
