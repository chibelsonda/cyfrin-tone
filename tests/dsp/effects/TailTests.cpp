#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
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

/// Verify that a tail reset survives an intervening route publication even when the slot never leaves the rack.
void resetSharedReverbTail()
{
    using namespace cyfrin;
    constexpr unsigned rate = 48000;
    constexpr auto slot = Slot::convolutionReverb;
    const RackChain chain { defaultRackOrder, slotBit(slot) };
    const auto renderTail = [&](bool reset)
    {
        SignalRouting routing;
        routing.restore(chain);
        Engine engine;
        Engine::RigAssets assets;
        assets.reverbs[0] = Engine::prepareReverb(rate, Wave { rate, { 0.8f }, {} });
        engine.prepareRig(rate, std::move(assets));
        auto values = defaults();
        values[index(Param::output)] = 0.0f;
        values[index(Param::protection)] = 0.0f;
        values[index(Param::convolutionReverbOn)] = 1.0f;
        values[index(Param::convolutionReverbMix)] = 75.0f;
        values[index(Param::convolutionReverbPreDelay)] = 90.0f;
        values[index(Param::convolutionReverbDiffusion)] = 0.0f;
        std::array<float, 1024> seed {};
        seed.front() = 0.25f;
        engine.processRack(seed.data(), nullptr, seed.size(), values, {}, routing.audioPlayback(), 120, false);

        routing.restore(chain, reset ? slotBit(slot) : SlotMask {});
        routing.restore(chain);
        values[index(Param::convolutionReverbOn)] = 0.0f;
        std::array<float, 8192> tail {};
        engine.processRack(tail.data(), nullptr, tail.size(), values, {}, routing.audioPlayback(), 120, false);
        return std::ranges::max(tail, {}, [](float sample) { return std::abs(sample); });
    };
    expect(std::abs(renderTail(false)) > 0.02f && std::abs(renderTail(true)) < 1.0e-6f,
           "A shared reverb reset was skipped, or an ordinary recall cleared the expected tail");
}

/// Check a removed serial delay and plate against their uninterrupted response and exercise cancellation boundaries.
void detachLiveSuffix()
{
    constexpr int rate = 48000;
    constexpr std::size_t seedFrames = 1024, blockSize = 64, observeFrames = 4 * rate + 8192;
    constexpr auto delay = slotBit(Slot::digitalDelay), plate = slotBit(Slot::plateReverb);
    constexpr auto downstream = slotBit(Slot::equalizer);
    enum class Recall { reference, carry, clear, downstreamEffect, skippedReinsertion, superseded, reused };
    const auto render = [=](Recall recall)
    {
        auto order = defaultRackOrder;
        // Put the untouched EQ last so this fixture can detect an unsafe shortcut around downstream processing.
        const auto after = std::ranges::find(order, Slot::equalizer);
        std::rotate(after, after + 1, order.end());
        auto echo = std::ranges::find(order, Slot::digitalDelay);
        auto reverb = std::ranges::find(order, Slot::plateReverb);
        if (echo > reverb)
            std::iter_swap(echo, reverb);
        const auto afterTail = recall == Recall::downstreamEffect ? downstream : SlotMask {};
        const RackChain outgoing { order, delay | plate | afterTail }, incoming { order, afterTail };

        auto values = defaults();
        values[index(Param::output)] = 0.0f;
        values[index(Param::digitalDelayOn)] = values[index(Param::plateOn)] = 1.0f;
        values[index(Param::digitalDelaySync)] = values[index(Param::digitalDelayModulation)] = 0.0f;
        values[index(Param::digitalDelayTime)] = 100.0f;
        values[index(Param::digitalDelayFeedback)] = 90.0f;
        values[index(Param::digitalDelayMix)] = values[index(Param::plateMix)] = 100.0f;
        values[index(Param::platePreDelay)] = 50.0f;
        values[index(Param::plateDecay)] = 8.0f;
        SignalRouting routing;
        routing.restore(outgoing);
        Engine engine;
        engine.prepare(rate);
        const auto process = [&](float* samples, std::size_t frames)
        {
            engine.processRack(samples, nullptr, frames, values, {}, routing.audioPlayback(), 120, false);
        };
        std::array<float, seedFrames> seed {};
        seed[0] = 0.5f;
        process(seed.data(), seed.size());
        if (recall != Recall::reference)
        {
            if (recall == Recall::skippedReinsertion)
            {
                routing.restore(incoming);
                routing.restore(outgoing);
            }
            routing.restore(incoming, {}, recall == Recall::clear ? TailRecall::clear : TailRecall::carry);
            values[index(Param::digitalDelayTime)] = 600.0f;
            values[index(Param::plateMix)] = 0.0f;
        }
        std::vector<float> tail(observeFrames);
        for (std::size_t frame = 0; frame < tail.size(); frame += blockSize)
        {
            if (frame == 8 * blockSize)
            {
                if (recall == Recall::superseded)
                    routing.restore(incoming, {}, TailRecall::clear);
                if (recall == Recall::reused)
                {
                    values[index(Param::digitalDelayTime)] = 100.0f;
                    values[index(Param::plateMix)] = 100.0f;
                    routing.restore(outgoing, {}, TailRecall::carry);
                }
            }
            process(tail.data() + frame, blockSize);
        }
        return tail;
    };
    const auto reference = render(Recall::reference);
    const auto carried = render(Recall::carry);
    const auto magnitude = [](const auto& samples, std::size_t offset, std::size_t end)
    {
        float peak = 0.0f;
        for (std::size_t i = offset; i < end; ++i)
            peak = std::max(peak, std::abs(samples[i]));
        return peak;
    };
    constexpr auto checkUntil = rate / 2;
    const auto carriedPeak = magnitude(carried, 0, checkUntil);
    const auto referencePeak = magnitude(reference, 0, checkUntil);
    expect(carriedPeak > 1.0e-4f && std::abs(carriedPeak - referencePeak) < 1.0e-6f
        && std::equal(carried.begin() + 512, carried.begin() + checkUntil, reference.begin() + 512,
                      [](float actual, float expected) { return std::abs(actual - expected) < 1.0e-6f; }),
        "The removed delay and reverb did not drain in their original serial order with their outgoing controls");
    expect(magnitude(carried, 4 * rate + 512, carried.size()) == 0.0f,
           "The detached return continued after its four-second limit");
    for (const auto recall : { Recall::clear, Recall::downstreamEffect, Recall::skippedReinsertion, Recall::superseded, Recall::reused })
        expect(magnitude(render(recall), 0, checkUntil) < 1.0e-6f, "An ineligible or interrupted recall revived removed history");
}

/// Verify spillover across serial and split recalls with compensated branch latency and an occupied join boundary.
void detachAfterParallelJoin()
{
    constexpr int rate = 48000;
    constexpr std::size_t seedFrames = 1024, blockSize = 64, newNote = 3072;
    constexpr auto branches = slotBit(Slot::throughZeroFlanger) | slotBit(Slot::equalizer);
    constexpr auto delays = slotBit(Slot::digitalDelay) | slotBit(Slot::digitalDelay2);
    constexpr ParallelSection serial {}, split { 0, 1, 1 }, oneDelayInBranch { 0, 1, 2 }, bothDelaysInBranch { 0, 1, 3 };
    auto order = defaultRackOrder;
    auto position = order.begin();
    for (const auto slot : { Slot::throughZeroFlanger, Slot::equalizer, Slot::digitalDelay, Slot::digitalDelay2 })
        std::iter_swap(position++, std::ranges::find(order, slot));

    auto controls = defaults();
    controls[index(Param::output)] = 0.0f;
    controls[index(Param::eqOn)] = controls[index(Param::throughZeroFlangerOn)] = 0.0f;
    controls[index(Param::digitalDelayOn)] = 1.0f;
    controls[index(Param::digitalDelayTime)] = 100.0f;
    controls[index(Param::digitalDelayFeedback)] = controls[index(Param::digitalDelaySync)] = 0.0f;
    controls[index(Param::digitalDelayMix)] = 100.0f;
    auto duplicates = controls;
    duplicates[index(Param::digitalDelayTime)] = 180.0f;
    const auto latency = Engine::latency + ThroughZeroFlanger::referenceDelay(rate);
    const auto firstReturn = latency + 8640 - seedFrames;
    const auto bothReturns = firstReturn + 4800;

    enum class CommonRecall { remove, retainAndReset, retain };
    const auto render = [&](ParallelSection outgoing, ParallelSection incoming, bool recall,
                            CommonRecall common = CommonRecall::remove)
    {
        auto primary = controls;
        auto duplicate = duplicates;
        SignalRouting routing;
        routing.restore({ order, branches | delays, outgoing });
        Engine engine;
        engine.prepare(rate);
        const auto process = [&](float* samples, std::size_t frames)
        {
            engine.processRack(samples, nullptr, frames, primary, duplicate, routing.audioPlayback(), 120, false);
        };
        std::array<float, seedFrames> seed {};
        seed.front() = 0.5f;
        process(seed.data(), seed.size());
        if (recall)
        {
            // Dropping the flanger on serial recalls changes the main rig latency while the tail keeps its original timing.
            const auto shared = common != CommonRecall::remove ? slotBit(Slot::digitalDelay2) : SlotMask {};
            const auto remaining = (incoming.active() ? branches : slotBit(Slot::equalizer)) | shared;
            routing.restore({ order, remaining, incoming }, common == CommonRecall::retainAndReset ? shared : SlotMask {},
                            TailRecall::carry);
            primary[index(Param::digitalDelayTime)] = 600.0f;
            if (common == CommonRecall::retain)
                primary[index(Param::output)] = -6.0f;
            else
                duplicate[index(Param::digitalDelayTime)] = 600.0f;
        }
        std::vector<float> response(16384);
        if (recall)
            response[newNote] = 0.25f;
        for (std::size_t start = 0; start < response.size(); start += blockSize)
            process(response.data() + start, blockSize);
        return response;
    };
    const auto peak = [](const std::vector<float>& samples, std::size_t frame)
    {
        return std::abs(std::ranges::max(std::span(samples).subspan(frame - 8, 17), {},
                                         [](float sample) { return std::abs(sample); }));
    };

    const auto insideReference = render(oneDelayInBranch, serial, false);
    const auto splitToSerial = render(oneDelayInBranch, serial, true);
    const auto chainedPeak = peak(insideReference, bothReturns);
    expect(chainedPeak > 0.1f && peak(splitToSerial, firstReturn) > 0.1f
           && std::abs(peak(splitToSerial, bothReturns) - chainedPeak) < 1.0e-6f,
           "A post-join delay lost its own history or stopped receiving the removed branch's repeats");
    const auto retained = render(oneDelayInBranch, serial, true, CommonRecall::retain);
    const auto newOutput = dbToGain(-6.0f);
    // The single-precision output ramp can settle a few millionths away from the ideal linear gain.
    constexpr float rampTolerance = 5.0e-6f;
    expect(std::abs(peak(retained, bothReturns) - chainedPeak * newOutput) < rampTolerance
           && std::abs(peak(retained, newNote + Engine::latency + 8640) - 0.25f * newOutput) < rampTolerance,
           "The retained common delay did not receive both the outgoing branch tail and the new note");
    expect(peak(render(oneDelayInBranch, serial, true, CommonRecall::retainAndReset), bothReturns) < 1.0e-6f,
           "A detached branch fed the retained delay after the recall reset its history");
    expect(peak(splitToSerial, newNote + Engine::latency) > 0.1f && peak(splitToSerial, newNote + firstReturn + seedFrames) < 1.0e-6f,
           "The new rig did not pass the new note cleanly or sent it into the detached delay");
    expect(peak(render(split, split, true), bothReturns) > 0.4f && peak(render(serial, split, true), bothReturns) > 0.4f,
           "Recalling a split rack lost the two consecutive outgoing delay tails");
    expect(peak(render(bothDelaysInBranch, serial, false), bothReturns) > 0.1f
           && std::abs(peak(render(bothDelaysInBranch, split, true), bothReturns) - 0.25f) < 1.0e-6f,
           "Two serial delays in one branch lost their shared tail or bypassed the outgoing blend");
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

    auto hall = defaults();
    hall[index(Param::reverbMix)] = 60.0f;
    checkSpillover(Effect::reverb, hall);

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
    resetSharedReverbTail();
    detachLiveSuffix();
    detachAfterParallelJoin();
    spillover();
}
} // namespace cyfrin::test
