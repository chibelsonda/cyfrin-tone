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
/// Compare a recall between FFT boundaries against the original route and an isolated incoming note at both test rates.
void retainedConvolution(unsigned rate)
{
    constexpr std::size_t block = 128;
    const auto scale = rate / 48000u;
    const auto seed = 1024u * scale - 27u;
    const auto frames = 12288u * scale, newNote = 4096u * scale, swapFrame = 2048u * scale;
    constexpr auto branch = Slot::digitalDelay, common = Slot::digitalDelay2;
    constexpr auto slot = Slot::convolutionReverb;
    const auto impulse = [=](bool replacement)
    {
        const auto tap = (replacement ? 1400u : 2200u) * scale;
        Wave response { rate, std::vector<float>(tap + 1), std::vector<float>(tap + 1) };
        response.left[tap] = replacement ? -0.7f : 0.8f;
        response.right[tap] = 0.5f;
        return Engine::prepareReverb(rate, response);
    };

    auto first = defaults();
    first[index(Param::output)] = 0.0f;
    first[index(Param::eqOn)] = 0.0f;
    first[index(Param::branchAMute)] = 1.0f;
    first[index(Param::branchBlend)] = 100.0f;
    first[index(Param::digitalDelayOn)] = first[index(Param::convolutionReverbOn)] = 1.0f;
    first[index(Param::digitalDelaySync)] = first[index(Param::digitalDelayFeedback)] = 0.0f;
    first[index(Param::digitalDelayMix)] = first[index(Param::convolutionReverbMix)] = 100.0f;
    first[index(Param::digitalDelayTime)] = 90.0f;
    first[index(Param::convolutionReverbDecay)] = 100.0f;
    first[index(Param::convolutionReverbPreDelay)] = first[index(Param::convolutionReverbDiffusion)] = 0.0f;
    first[index(Param::convolutionReverbModulation)] = 0.0f;
    auto second = first;
    second[index(Param::digitalDelayTime)] = 60.0f;

    enum class Render { continuous, carry, clear, changed, newOnly, replaceDuringFork, replacementOnly };
    const auto render = [&](bool forked, Render mode)
    {
        auto order = defaultRackOrder;
        auto position = order.begin();
        for (const auto stage : { Slot::equalizer, branch, forked ? slot : common, forked ? common : slot })
            std::iter_swap(position++, std::ranges::find(order, stage));
        const RackChain outgoing { order, slotBit(Slot::equalizer) | slotBit(branch) | slotBit(common) | slotBit(slot), { 0, 1, 1 } };
        const RackChain incoming { order, slotBit(slot) };
        const auto incomingOnly = mode == Render::newOnly || mode == Render::replacementOnly;
        Engine::RigAssets assets;
        assets.reverbs[0] = impulse(mode == Render::replacementOnly);
        assets.reverbs[1] = Engine::prepareReverb(rate, Wave { rate, { 1.0f }, {} });
        Engine engine;
        engine.prepareRig(rate, std::move(assets), CabinetConvolution::standard, true);
        SignalRouting routing;
        routing.restore(incomingOnly ? incoming : outgoing);
        const auto process = [&](float* left, float* right, std::size_t length)
        {
            engine.processRack(left, right, length, first, second, routing.audioPlayback(), 120, false);
        };
        std::vector<float> left(seed), right(seed);
        if (!incomingOnly)
        {
            left[0] = 0.5f;
            right[0] = -0.25f;
        }
        process(left.data(), right.data(), seed);
        if (!incomingOnly && mode != Render::continuous)
            routing.restore(incoming, mode == Render::changed ? slotBit(slot) : SlotMask {},
                            mode == Render::clear ? TailRecall::clear : TailRecall::carry);

        std::array response { std::vector<float>(frames), std::vector<float>(frames) };
        if (incomingOnly || mode == Render::carry || mode == Render::replaceDuringFork)
        {
            response[0][newNote] = 0.25f;
            response[1][newNote] = -0.125f;
        }
        for (std::size_t offset = 0; offset < frames; offset += block)
        {
            if (mode == Render::replaceDuringFork && offset == swapFrame)
                engine.publishReverb(impulse(true));
            process(response[0].data() + offset, response[1].data() + offset, block);
        }
        return response;
    };

    const auto audible = [](float sample) { return std::abs(sample) > 1.0e-5f; };
    for (const auto forked : { false, true })
    {
        const auto outgoing = render(forked, Render::continuous);
        const auto incoming = render(forked, Render::newOnly);
        const auto carried = render(forked, Render::carry);
        const auto cleared = render(forked, Render::clear);
        const auto changed = render(forked, Render::changed);
        for (std::size_t channel = 0; channel < outgoing.size(); ++channel)
        {
            expect(std::ranges::any_of(outgoing[channel], audible) && std::ranges::any_of(incoming[channel], audible),
                   "The retained Stonefield test did not produce both reflections");
            expect(std::ranges::none_of(cleared[channel], audible) && std::ranges::none_of(changed[channel], audible),
                   "A reset Stonefield received the old branch return");
            for (std::size_t frame = 0; frame < frames; ++frame)
                expect(std::abs(carried[channel][frame] - (outgoing[channel][frame] + incoming[channel][frame])) < 1.0e-6f,
                       "Retained Stonefield lost, shifted, or duplicated a reflection during a branch recall");
        }
    }

    const auto replaced = render(true, Render::replaceDuringFork);
    const auto replacement = render(true, Render::replacementOnly);
    for (std::size_t channel = 0; channel < replaced.size(); ++channel)
        expect(std::ranges::equal(replaced[channel], replacement[channel], [](float a, float b) { return std::abs(a - b) < 1.0e-6f; }),
               "Publishing another IR during a detached Stonefield tail did not release the old route before adoption");
}
} // namespace

/// Trace sparse reflections through an IR replacement, rapid reswap, and Live rack removal or reset.
void runConvolutionTailTests()
{
    for (const auto rate : { 48000u, 192000u })
        retainedConvolution(rate);
    constexpr unsigned rate = 48000;
    constexpr std::size_t blockSize = 128, seedFrames = 1024, frames = 32768;
    constexpr std::size_t oldTap = 19200, newTap = 4800, latestTap = 7200, newNote = 6144;
    constexpr std::size_t reswap = 384, reswapNote = reswap + 129;
    constexpr auto slot = Slot::convolutionReverb;
    const RackChain installed { defaultRackOrder, slotBit(slot) };
    const auto impulse = [](std::size_t tap, float gain)
    {
        Wave response { rate, std::vector<float>(tap + 1), std::vector<float>(tap + 1) };
        response.left[tap] = gain;
        response.right[tap] = gain * -0.5f;
        return Engine::prepareReverb(rate, response);
    };
    auto values = defaults();
    values[index(Param::output)] = 0.0f;
    values[index(Param::convolutionReverbOn)] = 1.0f;
    values[index(Param::convolutionReverbMix)] = values[index(Param::convolutionReverbDecay)] = 100.0f;
    values[index(Param::convolutionReverbPreDelay)] = values[index(Param::convolutionReverbDiffusion)] = 0.0f;
    values[index(Param::convolutionReverbModulation)] = 0.0f;

    enum class Change { reference, replace, replaceAgain, remove, clear };
    const auto render = [&](Change change, std::size_t blockFrames)
    {
        Engine::RigAssets assets;
        assets.reverbs[0] = impulse(oldTap, 0.8f);
        Engine engine;
        engine.prepareRig(rate, std::move(assets));
        SignalRouting routing;
        routing.restore(installed);
        const auto process = [&](float* left, float* right, std::size_t length)
        {
            engine.processRack(left, right, length, values, {}, routing.audioPlayback(), 120, false);
        };
        std::array<float, seedFrames> seedL {}, seedR {};
        seedL[0] = seedR[0] = 0.5f;
        process(seedL.data(), seedR.data(), seedFrames);
        if (change == Change::remove)
        {
            routing.restore({ defaultRackOrder, {} }, {}, TailRecall::carry);
            // A preset worker can publish the new IR while the old slot is still draining.
            engine.publishReverb(impulse(newTap, -0.8f), slot);
        }
        else if (change != Change::reference)
        {
            if (change == Change::clear)
                routing.restore(installed, slotBit(slot), TailRecall::clear);
            engine.publishReverb(impulse(newTap, -0.8f), slot);
        }
        std::array response { std::vector<float>(frames), std::vector<float>(frames) };
        if (change != Change::reference)
        {
            const auto note = change == Change::replaceAgain ? reswapNote : newNote;
            response[0][note] = response[1][note] = 0.25f;
        }
        for (std::size_t start = 0; start < frames;)
        {
            auto count = std::min(blockFrames, frames - start);
            if (change == Change::replaceAgain && start < reswap)
                count = std::min(count, reswap - start);
            if (change == Change::replaceAgain && start == reswap)
                engine.publishReverb(impulse(latestTap, 0.7f), slot);
            process(response[0].data() + start, response[1].data() + start, count);
            start += count;
        }
        return response;
    };

    constexpr auto wetLatency = Engine::latency + ConvolutionReverb::latency;
    constexpr auto oldEcho = oldTap + wetLatency - seedFrames;
    const auto peak = [](const auto& channel, std::size_t frame)
    {
        const auto window = std::span(channel).subspan(frame - 8, 33);
        return std::abs(std::ranges::max(window, {}, [](float sample) { return std::abs(sample); }));
    };
    const auto reference = render(Change::reference, blockSize);
    const auto replaced = render(Change::replace, blockSize);
    const auto removed = render(Change::remove, blockSize);
    for (std::size_t channel = 0; channel < reference.size(); ++channel)
    {
        const auto expected = peak(reference[channel], oldEcho);
        expect(expected > 0.03f && std::abs(peak(replaced[channel], oldEcho) - expected) < 1.0e-6f
               && std::abs(peak(removed[channel], oldEcho) - expected) < 1.0e-6f,
               "An IR change or Live removal retimed or dropped the original convolution reflection");
        expect(peak(replaced[channel], newNote + newTap + wetLatency) > 0.02f
               && peak(replaced[channel], newNote + oldTap + wetLatency) < 1.0e-6f,
               "A new note used the previous impulse response");
    }
    for (const auto size : { blockSize, std::size_t { 512 } })
    {
        const auto latest = render(Change::replaceAgain, size);
        expect(peak(latest[0], reswapNote + latestTap + wetLatency) > 0.03f
               && peak(latest[0], reswapNote + newTap + wetLatency) < 1.0e-6f
               && peak(latest[0], oldEcho) < 1.0e-6f,
               "An IR reswap kept a superseded response alive or delayed the latest response");
    }
    expect(peak(render(Change::clear, blockSize)[0], oldEcho) < 1.0e-6f,
           "Clear tails let a replacement convolution retain the previous preset's reflection");
}
} // namespace cyfrin::test
