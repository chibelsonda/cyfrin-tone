#include "core/serialization/Wave.h"
#include "features/recorder/TakeReamp.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace
{
/// Replay a recorded IR asset swap and distinguish the old and new reflections in the rendered take.
void checkConvolutionReplacement(const juce::File& folder)
{
    using namespace cyfrin;
    constexpr int rate = 48000, frames = 16384, newNote = 4096;
    constexpr int oldTap = 9600, newTap = 2400, assetFrame = 1027;
    constexpr auto slot = Slot::convolutionReverb;
    const Recorder::Take take { folder.getChildFile("Convolution recall take"), frames, rate };
    if (take.folder.createDirectory().failed())
        throw std::runtime_error("Could not create the convolution reamp fixture");
    Wave dry { rate, std::vector<float>(frames), {} };
    dry.left[0] = 0.5f;
    dry.left[newNote] = 0.25f;
    writeWave(take.dryFile().getFullPathName().toStdString(), dry);
    const auto asset = folder.getChildFile("Convolution replacement.wav");
    Wave replacement { rate, std::vector<float>(newTap + 1), {} };
    replacement.left.back() = -0.8f;
    writeWave(asset.getFullPathName().toStdString(), replacement);
    const std::array changes { TakeAssetEvent { assetFrame, slot, asset, {}, asset.getSize(), asset.getLastModificationTime() } };
    if (writeTakeAutomation(take.automationFile(), {}, {}, changes).failed())
        throw std::runtime_error("Could not save the convolution replacement event");

    ReampRig rig;
    rig.playback.chain = RackChain { defaultRackOrder, slotBit(slot) };
    rig.primary = rig.duplicates = defaults();
    rig.primary[index(Param::output)] = 0.0f;
    rig.primary[index(Param::convolutionReverbOn)] = 1.0f;
    rig.primary[index(Param::convolutionReverbMix)] = rig.primary[index(Param::convolutionReverbDecay)] = 100.0f;
    rig.primary[index(Param::convolutionReverbPreDelay)] = rig.primary[index(Param::convolutionReverbDiffusion)] = 0.0f;
    rig.prepareAssets = [](int sampleRate)
    {
        Wave old { static_cast<unsigned>(sampleRate), std::vector<float>(oldTap + 1), {} };
        old.left.back() = 0.8f;
        Engine::RigAssets result;
        result.reverbs[0] = Engine::prepareReverb(sampleRate, old);
        return result;
    };
    rig.applyAsset = [](Engine& engine, const TakeAssetEvent& event, int sampleRate)
    {
        const auto response = readWave(event.source.getFullPathName().toStdString(), sampleRate, 1024 * 1024);
        engine.publishReverb(Engine::prepareReverb(sampleRate, response), event.slot);
    };
    const auto result = reampTake(take, folder, rig, true, false);
    if (result.status.failed())
        throw std::runtime_error(result.status.getErrorMessage().toStdString());
    const auto audio = readWave(result.folder.getChildFile("Reamped.wav").getFullPathName().toStdString(),
                                8 * rate, 8 * rate * 8);
    const auto peak = [&](int first, int last)
    {
        float level = 0.0f;
        for (auto frame = first; frame < last; ++frame)
            level = std::max(level, std::abs(audio.left[static_cast<std::size_t>(frame)]));
        return level;
    };
    constexpr auto wet = ConvolutionReverb::latency;
    if (peak(oldTap + wet - 8, oldTap + wet + 64) < 0.1f
        || peak(newNote + newTap + wet - 8, newNote + newTap + wet + 64) < 0.03f
        || peak(newNote + oldTap + wet - 8, newNote + oldTap + wet + 64) > 1.0e-6f)
        throw std::runtime_error("Convolution reamp lost the old IR tail or fed a new note into it");
}
}

/// Verify recorded recall timing, shared EQ, and outgoing mixer state for serial, post-join, and branch repeats.
void runLiveTailReampTests(const juce::File& folder)
{
    using namespace cyfrin;
    constexpr int rate = 48000, frames = 8192, recallFrame = 1027;
    constexpr auto delay = slotBit(Slot::digitalDelay);
    const Recorder::Take take { folder.getChildFile("Live recall take"), frames, rate };
    if (take.folder.createDirectory().failed())
        throw std::runtime_error("Could not create the Live recall take fixture");
    Wave dry { rate, std::vector<float>(frames), {} };
    dry.left.front() = 0.5f;
    writeWave(take.dryFile().getFullPathName().toStdString(), dry);

    ReampRig rig;
    rig.playback.chain = RackChain { defaultRackOrder, delay };
    rig.primary = rig.duplicates = defaults();
    rig.primary[index(Param::output)] = 0.0f;
    rig.primary[index(Param::digitalDelayOn)] = 1.0f;
    rig.primary[index(Param::digitalDelaySync)] = 0.0f;
    rig.primary[index(Param::digitalDelayTime)] = 100.0f;
    rig.primary[index(Param::digitalDelayMix)] = 100.0f;
    rig.primary[index(Param::eqOn)] = rig.primary[index(Param::cleanBoostOn)] = 0.0f;
    const auto render = [&](bool carry, bool removedTwice, int window = 4500, SlotMask keep = {}, int windowFrames = 600,
                            SlotMask sharedEq = {})
    {
        const std::array automation { TakeAutomationEvent { recallFrame, static_cast<int>(Param::digitalDelayTime), 600.0f, false } };
        const auto removed = rig.playback.chain.included & ~keep;
        const auto resets = carry ? removed : removed | keep;
        const std::array routing { TakeRoutingEvent { recallFrame, RackChain { rig.playback.chain.order, keep }, resets, rig.tempo,
            false, true, carry ? removed : SlotMask {}, removedTwice ? delay : SlotMask {}, sharedEq } };
        if (writeTakeAutomation(take.automationFile(), automation, routing).failed())
            throw std::runtime_error("Could not write the Live recall automation fixture");
        const auto reamped = reampTake(take, folder, rig, true, false);
        if (reamped.status.failed())
            throw std::runtime_error(reamped.status.getErrorMessage().toStdString());
        const auto result = readWave(reamped.folder.getChildFile("Reamped.wav").getFullPathName().toStdString(),
                                     8 * rate, 8 * rate * 8);
        Stereo peak {};
        for (int frame = window; frame < window + windowFrames; ++frame)
        {
            peak[0] = std::max(peak[0], std::abs(result.left[static_cast<std::size_t>(frame)]));
            peak[1] = std::max(peak[1], std::abs(result.right[static_cast<std::size_t>(frame)]));
        }
        return peak;
    };
    if (render(true, false)[0] < 0.05f || render(false, false)[0] > 1.0e-6f || render(true, true)[0] > 1.0e-6f)
        throw std::runtime_error("Reamping lost the Live repeat or revived a cleared delay history");

    const auto dryRepeat = render(true, false);
    constexpr auto eq = slotBit(Slot::equalizer);
    auto vectorOrder = defaultRackOrder;
    const auto first = vectorOrder.begin();
    std::iter_swap(first, std::ranges::find(vectorOrder, Slot::digitalDelay));
    std::iter_swap(first + 1, std::ranges::find(vectorOrder, Slot::equalizer));
    rig.playback.chain = RackChain { vectorOrder, delay | eq };
    rig.primary[index(Param::eqOn)] = 1.0f;
    rig.primary[index(Param::eqFrequency)] = 1600.0f;
    rig.primary[index(Param::eqGain)] = 12.0f;
    rig.primary[index(Param::eqQ)] = 0.7f;
    const auto filteredRepeat = render(true, false, 4500, eq, 600, eq);
    const auto legacyRepeat = render(true, false, 4500, eq);
    if (filteredRepeat[0] <= dryRepeat[0] * 1.1f || filteredRepeat[1] <= dryRepeat[1] * 1.1f
        || legacyRepeat[0] > 1.0e-6f || legacyRepeat[1] > 1.0e-6f)
        throw std::runtime_error("Reamping ignored the recorded Vector handoff or added it to an older take");
    rig.primary[index(Param::eqOn)] = 0.0f;

    constexpr auto hall = slotBit(Slot::reverb);
    auto serialOrder = defaultRackOrder;
    const auto serialFirst = serialOrder.begin();
    std::iter_swap(serialFirst, std::ranges::find(serialOrder, Slot::digitalDelay));
    std::iter_swap(serialFirst + 1, std::ranges::find(serialOrder, Slot::reverb));
    rig.primary[index(Param::reverbOn)] = 1.0f;
    rig.primary[index(Param::reverbMix)] = parameters[index(Param::reverbMix)].maximum;
    rig.primary[index(Param::reverbDecay)] = 2.0f;
    for (const auto hallFirst : { false, true })
    {
        if (hallFirst)
            std::iter_swap(serialFirst, serialFirst + 1);
        rig.playback.chain = RackChain { serialOrder, delay | hall };
        const auto detached = render(true, false, 7000, {}, 1150);
        const auto retainedHall = render(true, false, 7000, hall, 1150);
        const auto cleared = render(false, false, 7000, hall, 1150);
        if (detached[0] < 0.01f || std::abs(retainedHall[0] - detached[0]) > 1.0e-6f
            || std::abs(retainedHall[1] - detached[1]) > 1.0e-6f || cleared[0] > 1.0e-6f)
            throw std::runtime_error("Reamping changed or lost the serial Atrium return");
    }

    auto order = defaultRackOrder;
    const auto delayPosition = std::ranges::find(order, Slot::digitalDelay);
    std::rotate(delayPosition, delayPosition + 1, order.end());
    constexpr auto branches = slotBit(Slot::equalizer) | slotBit(Slot::cleanBoost);
    rig.playback.chain = RackChain { order, branches | delay, { 0, 1, 1 } };
    if (render(true, false)[0] < 0.05f)
        throw std::runtime_error("Reamping lost a Live repeat from a delay after the parallel join");
    rig.playback.chain.parallel.branchB = 2;
    rig.primary[index(Param::branchBlend)] = 75.0f;
    rig.primary[index(Param::branchBLevel)] = -6.0f;
    rig.primary[index(Param::branchBPan)] = 100.0f;
    const auto branch = render(true, false);
    if (branch[0] > 1.0e-6f || std::abs(branch[1] - 0.5f * 0.75f * dbToGain(-6.0f)) > 1.0e-6f)
        throw std::runtime_error("Reamping did not inherit the outgoing branch's level, blend, and pan");

    const auto commonDelay = std::ranges::find(order, Slot::digitalDelay2);
    std::rotate(commonDelay, commonDelay + 1, order.end());
    rig.playback.chain = RackChain { order, branches | delay | slotBit(Slot::digitalDelay2), { 0, 1, 2 } };
    rig.duplicates[index(Param::digitalDelayOn)] = 1.0f;
    rig.duplicates[index(Param::digitalDelaySync)] = 0.0f;
    rig.duplicates[index(Param::digitalDelayTime)] = 30.0f;
    rig.duplicates[index(Param::digitalDelayMix)] = 100.0f;
    const auto joined = render(true, false, 6000);
    if (joined[0] > 1.0e-6f || std::abs(joined[1] - branch[1]) > 1.0e-6f
        || render(true, false)[1] > 1.0e-6f)
        throw std::runtime_error("Reamping did not pass the detached branch repeat through the outgoing common delay");
    const auto retained = render(true, false, 6000, slotBit(Slot::digitalDelay2));
    if (retained[0] > 1.0e-6f || std::abs(retained[1] - joined[1]) > 1.0e-6f)
        throw std::runtime_error("Reamping lost the outgoing branch repeat at the retained common delay");

    const auto platePosition = std::ranges::find(order, Slot::plateReverb);
    std::rotate(platePosition, platePosition + 1, order.end());
    const auto plate = slotBit(Slot::plateReverb);
    rig.playback.chain = RackChain { order, rig.playback.chain.included | plate, { 0, 1, 2 } };
    rig.primary[index(Param::plateOn)] = 1.0f;
    rig.primary[index(Param::platePreDelay)] = 35.0f;
    rig.primary[index(Param::plateMix)] = 100.0f;
    const auto removedPlate = render(true, false, 8000, {}, 5000);
    const auto retainedPlate = render(true, false, 8000, plate, 5000);
    const auto retainedDelay = render(true, false, 8000, slotBit(Slot::digitalDelay2), 5000);
    if (removedPlate[0] < 1.0e-4f || removedPlate[1] < 1.0e-4f
        || std::abs(retainedPlate[0] - removedPlate[0]) > 1.0e-6f
        || std::abs(retainedPlate[1] - removedPlate[1]) > 1.0e-6f
        || std::abs(retainedDelay[0] - removedPlate[0]) > 1.0e-6f
        || std::abs(retainedDelay[1] - removedPlate[1]) > 1.0e-6f)
        throw std::runtime_error("Reamping lost the branch return when the preset retained one common effect");

    const auto springPosition = std::ranges::find(order, Slot::springReverb);
    std::rotate(springPosition, springPosition + 1, order.end());
    const auto spring = slotBit(Slot::springReverb);
    rig.playback.chain = RackChain { order, rig.playback.chain.included | spring, { 0, 1, 2 } };
    rig.primary[index(Param::springOn)] = 1.0f;
    rig.primary[index(Param::springPreDelay)] = 20.0f;
    rig.primary[index(Param::springMix)] = 100.0f;
    const auto sharedSuffix = render(true, false, 9500, plate | spring, 8000);
    const auto interleaved = render(true, false, 9500, slotBit(Slot::digitalDelay2) | spring, 8000);
    if (sharedSuffix[0] < 1.0e-5f || sharedSuffix[1] < 1.0e-5f
        || std::abs(interleaved[0] - sharedSuffix[0]) > 1.0e-6f
        || std::abs(interleaved[1] - sharedSuffix[1]) > 1.0e-6f)
        throw std::runtime_error("Reamping lost the outgoing decay when removed and retained common effects alternated");

    constexpr auto stonefield = slotBit(Slot::convolutionReverb);
    const auto stonefieldPosition = std::ranges::find(order, Slot::convolutionReverb);
    std::rotate(stonefieldPosition, stonefieldPosition + 1, order.end());
    rig.playback.chain = RackChain { order, branches | delay | slotBit(Slot::digitalDelay2) | stonefield, { 0, 1, 2 } };
    rig.primary[index(Param::convolutionReverbOn)] = 1.0f;
    rig.primary[index(Param::convolutionReverbDecay)] = rig.primary[index(Param::convolutionReverbMix)] = 100.0f;
    rig.primary[index(Param::convolutionReverbPreDelay)] = rig.primary[index(Param::convolutionReverbDiffusion)] = 0.0f;
    rig.primary[index(Param::convolutionReverbModulation)] = 0.0f;
    rig.primary[index(Param::convolutionReverbWidth)] = 100.0f;
    rig.prepareAssets = [](int sampleRate)
    {
        Wave response { static_cast<unsigned>(sampleRate), std::vector<float>(2201), {} };
        response.left.back() = 0.8f;
        Engine::RigAssets assets;
        assets.reverbs[0] = Engine::prepareReverb(sampleRate, response);
        return assets;
    };
    const auto sharedStonefield = render(true, false, 8400, stonefield, 400);
    std::iter_swap(std::ranges::find(rig.playback.chain.order, Slot::convolutionReverb),
                   std::ranges::find(rig.playback.chain.order, Slot::digitalDelay2));
    const auto detachedStonefield = render(true, false, 8400, stonefield, 400);
    // Leave room for the width and pan smoothers' residuals and for the 24-bit WAV round trip.
    constexpr float tolerance = 2.0e-6f;
    if (sharedStonefield[0] > tolerance || sharedStonefield[1] < 0.04f
        || std::abs(detachedStonefield[0] - sharedStonefield[0]) > tolerance
        || std::abs(detachedStonefield[1] - sharedStonefield[1]) > tolerance)
        throw std::runtime_error("Reamping changed the panned Stonefield reflection. Shared L/R "
            + std::to_string(sharedStonefield[0]) + "/" + std::to_string(sharedStonefield[1])
            + ", detached L/R " + std::to_string(detachedStonefield[0]) + "/" + std::to_string(detachedStonefield[1]));
    checkConvolutionReplacement(folder);
}
