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
/// Trace sparse reflections through an IR replacement, rapid reswap, and Live rack removal or reset.
void runConvolutionTailTests()
{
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
