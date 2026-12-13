#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace cyfrin::test
{
namespace
{
void convolutionReverbReplacement()
{
    using namespace cyfrin;
    auto settings = defaults();
    settings[index(Param::output)] = 0;
    settings[index(Param::protection)] = 0;
    settings[index(Param::convolutionReverbOn)] = 1;
    settings[index(Param::convolutionReverbMix)] = 50;
    settings[index(Param::convolutionReverbPreDelay)] = 0;
    settings[index(Param::convolutionReverbDiffusion)] = 0;

    constexpr unsigned rate = 48000;
    Engine engine;
    Engine::RigAssets assets;
    assets.reverbs[0] = Engine::prepareReverb(rate, Wave { rate, { 0.8f }, {} });
    assets.reverbs[1] = Engine::prepareReverb(rate, Wave { rate, { 0.4f }, {} });
    engine.prepareRig(rate, std::move(assets));
    SignalRouting routing;
    routing.restore({ defaultRackOrder, slotBit(Slot::convolutionReverb) | slotBit(Slot::convolutionReverb2) });
    auto duplicate = settings;
    duplicate[index(Param::convolutionReverbMix)] = 0;
    const auto render = [&engine, &routing, &settings, &duplicate](auto& samples)
    {
        engine.processRack(samples.data(), nullptr, samples.size(), settings, duplicate, routing.audioPlayback(), 120, false);
    };
    std::array<float, 2048> block {};
    constexpr auto firstReflection = Engine::latency + ConvolutionReverb::latency;
    block[0] = 0.5f;
    render(block);
    expect(block[Engine::latency] == 0.25f && block[firstReflection] > 0.1f,
           "The convolution reverb delayed the dry path or chose the wrong initial IR");

    engine.publishReverb(Engine::prepareReverb(rate, Wave { rate, { -0.8f }, {} }), Slot::convolutionReverb);
    block.fill(0);
    render(block);
    block.fill(0);
    block[0] = 0.5f;
    render(block);
    expect(block[Engine::latency] == 0.25f && block[firstReflection] < -0.1f,
           "The replacement reverb IR shifted the dry path or was not applied to the requested slot");

    settings[index(Param::convolutionReverbMix)] = 0;
    duplicate[index(Param::convolutionReverbMix)] = 50;
    for (int blockIndex = 0; blockIndex < 8; ++blockIndex)
    {
        block.fill(0);
        render(block);
    }
    block.fill(0);
    block[0] = 0.5f;
    render(block);
    expect(block[firstReflection] > 0.05f, "Replacing the original reverb IR overwrote the duplicate's IR");
}

void delayHistoryReset()
{
    using namespace cyfrin;
    DelayLine used, fresh;
    used.prepare(8);
    fresh.prepare(8);
    for (int i = 0; i < 21; ++i)
        used.push(20.0f + static_cast<float>(i));
    used.reset();
    for (int i = 0; i < 21; ++i)
    {
        expect(used.read(0) == fresh.read(0) && used.read(3.25f) == fresh.read(3.25f)
               && used.read(8) == fresh.read(8)
               && used.readCubic(1.25f) == fresh.readCubic(1.25f)
               && used.readCubic(5.5f) == fresh.readCubic(5.5f),
               "A cleared delay read stale samples from the unwritten part of its ring");
        used.push(static_cast<float>(i));
        fresh.push(static_cast<float>(i));
    }
}

void checkSpillover(cyfrin::Effect effect, cyfrin::Values values)
{
    using namespace cyfrin;
    constexpr int history = 4800; // 100 ms at 48 kHz.
    constexpr std::size_t bypassFrame = 1000;
    constexpr std::size_t postBypassNote = 12000;
    constexpr std::size_t frames = 4 * history + Engine::latency;
    constexpr Stereo secondNote { 0.13f, -0.03f };
    const auto slot = primarySlot(effect);
    const auto on = effectSwitches[static_cast<std::size_t>(effect)];
    SignalRouting routing;
    routing.restore({ defaultRackOrder, slotBit(slot) });
    values[index(Param::output)] = 0;
    values[index(on)] = 1;
    auto bypassed = values;
    bypassed[index(on)] = 0;

    Engine reference, underTest;
    reference.prepare(48000);
    underTest.prepare(48000);
    std::vector<float> expectedLeft(frames), expectedRight(frames), actualLeft(frames), actualRight(frames);
    expectedLeft[0] = actualLeft[0] = 0.25f;
    expectedRight[0] = actualRight[0] = 0.15f;
    actualLeft[postBypassNote] = secondNote[0];
    actualRight[postBypassNote] = secondNote[1];
    const auto playback = routing.audioPlayback();
    reference.processRack(expectedLeft.data(), expectedRight.data(), frames, values, {}, playback, 120, false);
    underTest.processRack(actualLeft.data(), actualRight.data(), bypassFrame, values, {}, playback, 120, false);
    underTest.processRack(actualLeft.data() + bypassFrame, actualRight.data() + bypassFrame, frames - bypassFrame,
                          bypassed, {}, playback, 120, false);

    const auto dryFrame = postBypassNote + Engine::latency;
    expectedLeft[dryFrame] += secondNote[0];
    expectedRight[dryFrame] += secondNote[1];
    expect(std::any_of(expectedLeft.begin() + bypassFrame, expectedLeft.begin() + postBypassNote,
                       [](float sample) { return std::abs(sample) > 0.001f; }),
           "The spillover fixture lacked an audible tail");
    for (std::size_t frame = 0; frame < frames; ++frame)
        expect(std::abs(actualLeft[frame] - expectedLeft[frame]) < 1.0e-6f
               && std::abs(actualRight[frame] - expectedRight[frame]) < 1.0e-6f,
               "Bypass cut existing echoes, captured a new note, or changed dry latency");

    // Remove while the previous impulse still has feedback in the line.
    for (const auto undoBeforeRender : { false, true })
    {
        SignalRouting edits;
        edits.restore({ defaultRackOrder, slotBit(slot) });
        Engine engine;
        engine.prepare(48000);
        std::array<float, history + Engine::latency + 64> seed {};
        seed[0] = 0.25f;
        engine.processRack(seed.data(), nullptr, seed.size(), values, {}, edits.audioPlayback(), 120, false);
        expect(edits.remove(slot), "The effect could not be removed");
        if (undoBeforeRender)
            expect(edits.undo(), "The effect could not be restored before the audio thread read the edit");

        std::array<float, 3 * history> silence {};
        engine.processRack(silence.data(), nullptr, silence.size(), values, {}, edits.audioPlayback(), 120, false);
        expect(std::all_of(silence.begin() + 512, silence.end(), [](float sample) { return sample == 0; }),
               "A removed or immediately restored effect kept its previous feedback history");
        if (!undoBeforeRender)
        {
            expect(edits.undo(), "The effect could not be restored after clean removal");
            silence.fill(0);
            engine.processRack(silence.data(), nullptr, silence.size(), values, {}, edits.audioPlayback(), 120, false);
            expect(std::all_of(silence.begin(), silence.end(), [](float sample) { return sample == 0; }),
                   "Reinserting an effect revived its removed tail");
        }
    }
}

void spillover()
{
    using namespace cyfrin;
    struct DelayControls
    {
        Effect effect;
        Param time, feedback, mix;
    };
    constexpr std::array delays {
        DelayControls { Effect::delay, Param::delayTime, Param::delayFeedback, Param::delayMix },
        DelayControls { Effect::bucketBrigade, Param::bbdTime, Param::bbdFeedback, Param::bbdMix },
        DelayControls { Effect::tapeEcho, Param::tapeTime, Param::tapeFeedback, Param::tapeMix },
        DelayControls { Effect::pingPong, Param::pingPongTime, Param::pingPongFeedback, Param::pingPongMix },
        DelayControls { Effect::reverseDelay, Param::reverseTime, Param::reverseFeedback, Param::reverseMix },
        DelayControls { Effect::multiTap, Param::multiTapTime, Param::multiTapFeedback, Param::multiTapMix },
        DelayControls { Effect::duckingDelay, Param::duckingTime, Param::duckingFeedback, Param::duckingMix },
        DelayControls { Effect::modulatedDelay, Param::modDelayTime, Param::modDelayFeedback, Param::modDelayMix },
        DelayControls { Effect::shimmerDelay, Param::shimmerTime, Param::shimmerFeedback, Param::shimmerMix },
        DelayControls { Effect::digitalDelay, Param::digitalDelayTime, Param::digitalDelayFeedback, Param::digitalDelayMix }
    };
    for (const auto& controls : delays)
    {
        auto values = defaults();
        values[index(Param::bbdModulation)] = 0;
        values[index(Param::tapeWow)] = values[index(Param::tapeFlutter)] = 0;
        values[index(controls.time)] = 100;
        values[index(controls.feedback)] = 55;
        values[index(controls.mix)] = 50;
        checkSpillover(controls.effect, values);
    }

    auto room = defaults();
    room[index(Param::roomPreDelay)] = 50;
    room[index(Param::roomDecay)] = 0.8f;
    room[index(Param::roomMix)] = 50;
    checkSpillover(Effect::roomReverb, room);

    auto plate = defaults();
    plate[index(Param::platePreDelay)] = 50;
    plate[index(Param::plateMix)] = 50;
    checkSpillover(Effect::plateReverb, plate);

    auto spring = defaults();
    spring[index(Param::springPreDelay)] = 50;
    spring[index(Param::springMix)] = 50;
    checkSpillover(Effect::springReverb, spring);

    auto chamber = defaults();
    chamber[index(Param::chamberPreDelay)] = 50;
    chamber[index(Param::chamberMix)] = 50;
    checkSpillover(Effect::chamberReverb, chamber);

    auto cathedral = defaults();
    cathedral[index(Param::cathedralPreDelay)] = 50;
    cathedral[index(Param::cathedralMix)] = 75;
    checkSpillover(Effect::cathedralReverb, cathedral);

    auto ambient = defaults();
    ambient[index(Param::ambientPreDelay)] = 35;
    ambient[index(Param::ambientSize)] = 60;
    ambient[index(Param::ambientMix)] = 80;
    checkSpillover(Effect::ambientReverb, ambient);

    auto shimmerReverb = defaults();
    shimmerReverb[index(Param::shimmerReverbPreDelay)] = 50;
    shimmerReverb[index(Param::shimmerReverbMix)] = 75;
    checkSpillover(Effect::shimmerReverb, shimmerReverb);

    auto reverseReverb = defaults();
    reverseReverb[index(Param::reverseReverbLength)] = 120;
    reverseReverb[index(Param::reverseReverbMix)] = 75;
    checkSpillover(Effect::reverseReverb, reverseReverb);

    auto convolution = defaults();
    convolution[index(Param::convolutionReverbPreDelay)] = 50;
    convolution[index(Param::convolutionReverbMix)] = 75;
    checkSpillover(Effect::convolutionReverb, convolution);
}
} // namespace

void runTailTests()
{
    convolutionReverbReplacement();
    delayHistoryReset();
    spillover();
}
} // namespace cyfrin::test
