#include "apps/plugin/Processor.h"
#include "core/serialization/Wave.h"
#include "features/midi/MidiSwitches.h"
#include "features/presets/UserPresets.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <thread>

namespace
{
using namespace cyfrin;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void checkSceneStorage(const juce::File& folder)
{
    auto processor = std::make_unique<Processor>();
    expect(processor->selectFactoryPreset(0) && processor->insertEffect(Slot::volumePedal)
               && processor->duplicateEffect(Slot::volumePedal) && processor->insertEffect(Slot::stereoBalance2),
           "Could not prepare a rig with independent effect slots");
    processor->setEffectEnabled(Slot::drive, true);
    processor->setEffectEnabled(Slot::volumePedal, false);
    processor->setEffectEnabled(Slot::volumePedal2, true);
    processor->setEffectEnabled(Slot::stereoBalance2, false);
    expect(processor->storeLiveScene(0), "Could not store scene A");

    processor->setEffectEnabled(Slot::drive, false);
    processor->setEffectEnabled(Slot::volumePedal, true);
    processor->setEffectEnabled(Slot::volumePedal2, false);
    processor->setEffectEnabled(Slot::stereoBalance2, true);
    expect(processor->storeLiveScene(1) && processor->insertEffect(Slot::chorus), "Could not store scene B and add a new effect");
    processor->setRigBypassed(true);
    processor->setLocalTempo(153.0);
    const auto routing = processor->routingState().chain;
    auto expected = processor->values();
    expected[index(Param::driveOn)] = 1.0f;
    expected[index(Param::volumePedalOn)] = 0.0f;
    const auto reference = processor->activePresetReference();
    expect(processor->recallLiveScene(0) && processor->liveScenes().selected == 0 && processor->values() == expected
               && processor->effectEnabled(Slot::volumePedal2) && !processor->effectEnabled(Slot::stereoBalance2)
               && processor->effectEnabled(Slot::chorus) && processor->displayTempo() == 153.0f
               && processor->routingState().chain == routing && processor->activePresetReference() == reference,
           "Scene recall changed unrelated controls or failed to restore the captured slots");
    processor->setEffectEnabled(Slot::drive, false);
    expect(!processor->matchesLiveScene(*processor->liveScenes().slots[0], routing.included),
           "Scene A still matched after changing a captured switch");
    expect(processor->recallLiveScene(1) && !processor->effectEnabled(Slot::drive)
               && processor->effectEnabled(Slot::volumePedal) && !processor->effectEnabled(Slot::volumePedal2)
               && processor->effectEnabled(Slot::stereoBalance2),
           "Scene B did not recall independent primary, duplicate, and high-index switches");

    juce::MemoryBlock state;
    processor->getStateInformation(state);
    const UserPresets library(folder.getChildFile("Presets"));
    juce::File file;
    expect(library.save("Live scenes", state, file).wasOk(), "Could not save a rig with scenes");
    expect(processor->selectFactoryPreset(1) && !processor->liveScenes().slots[0] && !processor->recallLiveScene(1)
               && processor->validatePresetFile(file) && !processor->liveScenes().slots[1],
           "Factory recall or preset validation reused a scene from another rig");
    expect(processor->importPresetFile(file) && processor->presetName() == "Live scenes"
               && processor->recallLiveScene(0) && processor->effectEnabled(Slot::volumePedal2)
               && processor->routingState().chain == routing,
           "Scene snapshots did not survive a saved rig round-trip");
    processor->removeEffect(Slot::volumePedal2);
    expect(processor->recallLiveScene(1) && !processor->routingState().chain.contains(Slot::volumePedal2),
           "Scene recall reinstalled a removed effect");
    processor->clearLiveScene(1);
    expect(!processor->liveScenes().slots[1] && !processor->liveScenes().selected && !processor->recallLiveScene(1),
           "Clearing a stored scene left it active or recallable");

    auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
    expect(xml != nullptr, "Could not read the scene state fixture");
    xml->setAttribute("liveSceneA", "2/4");
    juce::AudioProcessor::copyXmlToBinary(*xml, state);
    expect(processor->importState(state.getData(), static_cast<int>(state.getSize()))
               && !processor->liveScenes().slots[0] && processor->liveScenes().slots[1] && processor->routingState().chain == routing,
           "Malformed scene metadata interrupted rig recall or changed a valid sibling scene");
}

class ParameterTap final : public juce::AudioProcessorParameter::Listener
{
public:
    std::function<void()> callback;
    void parameterValueChanged(int, float) override { callback(); }
    void parameterGestureChanged(int, bool) override {}
};

void checkAudioDuringSceneRecall()
{
    auto processor = std::make_unique<Processor>();
    for (const auto slot : { Slot::drive, Slot::amp, Slot::cabinet })
        processor->removeEffect(slot);
    expect(processor->insertEffect(Slot::volumePedal) && processor->duplicateEffect(Slot::volumePedal),
           "Could not prepare two volume pedals for the scene transition");
    for (const auto slot : { Slot::volumePedal, Slot::volumePedal2 })
    {
        auto* position = processor->automation().getParameter(Processor::parameterId(slot, Param::volumePosition));
        position->setValueNotifyingHost(position->convertTo0to1(0.0f));
        processor->setEffectEnabled(slot, false);
    }
    expect(processor->storeLiveScene(0), "Could not store the bypassed volume scene");

    constexpr int frames = 128;
    processor->prepareToPlay(48000, frames);
    juce::AudioBuffer<float> audio(2, frames);
    juce::MidiBuffer midi;
    double phase = 0;
    const auto outputLevel = [&]
    {
        for (int block = 0; block < 48; ++block)
        {
            for (int frame = 0; frame < frames; ++frame)
            {
                const auto sample = static_cast<float>(0.15 * std::sin(phase));
                audio.setSample(0, frame, sample);
                audio.setSample(1, frame, sample);
                phase += 2.0 * std::numbers::pi * 440.0 / 48000.0;
            }
            processor->processBlock(audio, midi);
        }
        return audio.getRMSLevel(0, 0, frames);
    };
    const auto dry = outputLevel();
    processor->setEffectEnabled(Slot::volumePedal, true);
    processor->setEffectEnabled(Slot::volumePedal2, true);
    expect(dry > 0.04f && outputLevel() < dry * 0.05f, "The two volume pedals did not mute the fixture signal");

    const auto first = std::ranges::find_if(defaultRackOrder, [](Slot slot) { return effectOf(slot) == Effect::volumePedal; });
    const auto later = *first == Slot::volumePedal ? Slot::volumePedal2 : Slot::volumePedal;
    auto* parameter = processor->automation().getParameter(Processor::parameterId(*first, Param::volumePedalOn));
    ParameterTap tap;
    bool sawRemainingHostSwitch = false;
    float transitionLevel = 0.0f;
    tap.callback = [&]
    {
        sawRemainingHostSwitch = processor->effectEnabled(later);
        transitionLevel = outputLevel();
    };
    parameter->addListener(&tap);
    const juce::ScopeGuard detach { [&] { parameter->removeListener(&tap); } };
    expect(processor->recallLiveScene(0) && sawRemainingHostSwitch && transitionLevel > dry * 0.9f
               && !processor->effectEnabled(Slot::volumePedal) && !processor->effectEnabled(Slot::volumePedal2),
           "An audio block rendered only part of a scene while host switches were being updated");
}

/// Exercise the Live preset recall policy through the real standalone audio path.
/// Verify saved Live recalls preserve compatible tails and clear incompatible processor state.
void checkPresetTailPolicy(const juce::File& folder)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    auto processor = std::make_unique<Processor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    for (const auto slot : { Slot::drive, Slot::amp, Slot::cabinet })
        processor->removeEffect(slot);
    expect(processor->insertEffect(Slot::digitalDelay), "Could not install the Live delay fixture");

    auto settings = processor->values();
    settings[index(Param::digitalDelayOn)] = 1.0f;
    settings[index(Param::output)] = 0.0f;
    settings[index(Param::protection)] = 0.0f;
    settings[index(Param::digitalDelayTime)] = 100.0f;
    settings[index(Param::digitalDelaySync)] = 0.0f;
    settings[index(Param::digitalDelayMix)] = 65.0f;
    settings[index(Param::digitalDelayFeedback)] = 50.0f;
    processor->setValues(settings);

    const auto save = [&](const juce::String& name)
    {
        juce::MemoryBlock bytes;
        processor->getStateInformation(bytes);
        const auto file = folder.getChildFile(name + ".ct");
        expect(writePresetFile(file, bytes.getData(), bytes.getSize()), "Could not save the Live delay fixture");
        return file;
    };
    const auto outgoing = save("Live Seed");
    settings[index(Param::digitalDelayOn)] = 0.0f;
    processor->setValues(settings);
    const auto matching = save("Live Match");
    settings[index(Param::digitalDelayTime)] = 170.0f;
    processor->setValues(settings);
    const auto retimed = save("Live Retimed");
    settings[index(Param::digitalDelayOn)] = 1.0f;
    settings[index(Param::digitalDelaySync)] = 1.0f;
    settings[index(Param::digitalDelayDivision)] = 3.0f;
    processor->setValues(settings);
    processor->setLocalTempo(120.0);
    const auto synced = save("Live Synced");
    settings[index(Param::digitalDelayOn)] = 0.0f;
    processor->setValues(settings);
    processor->setLocalTempo(96.0);
    const auto changedTempo = save("Live Tempo Change");
    processor->removeEffect(Slot::digitalDelay);
    expect(!processor->routingState().chain.contains(Slot::digitalDelay), "Could not remove the Live delay fixture");
    const auto removed = save("Live Removed");

    expect(processor->importPresetFile(outgoing)
        && processor->insertEffect(Slot::equalizer, Slot::digitalDelay, SignalRouting::Placement::after),
        "Could not install a Vector after the Live delay");
    settings = processor->values();
    settings[index(Param::eqOn)] = 1.0f;
    settings[index(Param::eqFrequency)] = 1600.0f;
    settings[index(Param::eqGain)] = 12.0f;
    settings[index(Param::eqQ)] = 0.7f;
    processor->setValues(settings);
    const auto vectorSeed = save("Live Daymark into Vector");
    processor->removeEffect(Slot::digitalDelay);
    const auto vectorRetained = save("Live Matching Vector");
    settings[index(Param::eqFrequency)] = 880.0f;
    processor->setValues(settings);
    const auto vectorEdited = save("Live Retuned Vector");
    settings[index(Param::eqFrequency)] = 1600.0f;
    settings[index(Param::eqOn)] = 0.0f;
    processor->setValues(settings);
    const auto vectorBypassed = save("Live Bypassed Vector");

    expect(processor->importPresetFile(outgoing)
        && processor->insertEffect(Slot::cleanBoost, Slot::digitalDelay, SignalRouting::Placement::before)
        && processor->insertEffect(Slot::reverb, Slot::digitalDelay, SignalRouting::Placement::after),
        "Could not prepare the serial Atrium and Daymark rig");
    settings = processor->values();
    settings[index(Param::reverbOn)] = 1.0f;
    settings[index(Param::reverbMix)] = parameters[index(Param::reverbMix)].maximum;
    settings[index(Param::digitalDelayMix)] = 100.0f;
    settings[index(Param::reverbDecay)] = 2.0f;
    processor->setValues(settings);
    const auto serialHall = save("Live Serial Daymark and Atrium");
    processor->moveEffect(Slot::reverb, Slot::digitalDelay);
    const auto hallBeforeDelay = processor->routingState().chain;
    expect(hallBeforeDelay.visiblePosition(Slot::reverb) < hallBeforeDelay.visiblePosition(Slot::digitalDelay),
           "Could not place Atrium before Daymark for a serial preset recall");
    const auto serialHallFirst = save("Live Serial Atrium and Daymark");
    processor->removeEffect(Slot::digitalDelay);
    const auto retainedHall = save("Live Retained Atrium");
    settings[index(Param::reverbDecay)] = 3.0f;
    processor->setValues(settings);
    const auto changedHall = save("Live Changed Atrium");

    expect(processor->importPresetFile(outgoing) && processor->insertEffect(Slot::equalizer, Slot::digitalDelay, SignalRouting::Placement::before),
           "Could not install the parallel Live fixture");
    processor->splitRoutingBefore(Slot::equalizer);
    expect(processor->insertEffect(Slot::cleanBoost, Slot::equalizer), "Could not install a second branch in the Live fixture");
    processor->moveEffectToSection(Slot::cleanBoost, ChainSection::branchB);
    settings = processor->values();
    settings[index(Param::eqOn)] = settings[index(Param::cleanBoostOn)] = 0.0f;
    processor->setValues(settings);
    const auto postJoin = processor->routingState().chain;
    expect(postJoin.parallel.active() && postJoin.parallel.at(postJoin.visiblePosition(Slot::digitalDelay)) == ChainSection::after,
           "The Live delay fixture was not after the parallel join");
    const auto afterJoin = save("Live After Join");
    processor->moveEffectToSection(Slot::digitalDelay, ChainSection::branchB);
    const auto inBranch = save("Live In Branch");
    expect(processor->insertEffect(Slot::plateReverb), "Could not add the common Live reverb");
    const auto withCommon = processor->routingState().chain;
    expect(withCommon.parallel.at(withCommon.visiblePosition(Slot::plateReverb)) == ChainSection::after,
           "The common reverb fixture was not after the join");
    settings = processor->values();
    settings[index(Param::branchAMute)] = 1.0f;
    settings[index(Param::digitalDelayMix)] = settings[index(Param::plateMix)] = 100.0f;
    settings[index(Param::plateOn)] = 1.0f;
    settings[index(Param::platePreDelay)] = 40.0f;
    processor->setValues(settings);
    const auto branchAndCommon = save("Live Branch and Common Reverb");
    expect(processor->insertEffect(Slot::roomReverb, Slot::plateReverb, SignalRouting::Placement::before),
           "Could not insert the removed common stage before the retained reverb");
    settings = processor->values();
    settings[index(Param::roomOn)] = 1.0f;
    settings[index(Param::roomMix)] = 100.0f;
    settings[index(Param::roomPreDelay)] = 25.0f;
    processor->setValues(settings);
    const auto mixedCommon = save("Live Branch Room and Plate");
    processor->removeEffect(Slot::roomReverb);
    processor->removeEffect(Slot::digitalDelay);
    const auto retainedCommon = save("Live Retained Common Reverb");
    settings[index(Param::platePreDelay)] = 300.0f;
    processor->setValues(settings);
    const auto changedCommon = save("Live Changed Common Reverb");
    settings[index(Param::platePreDelay)] = 40.0f;
    settings[index(Param::plateOn)] = 0.0f;
    processor->setValues(settings);
    const auto bypassedCommon = save("Live Bypassed Common Reverb");
    expect(processor->importPresetFile(mixedCommon), "Could not restore the mixed Live fixture");
    processor->removeEffect(Slot::plateReverb);
    processor->removeEffect(Slot::digitalDelay);
    const auto retainedUpstream = save("Live Retained Room Before a Removed Plate");
    expect(processor->importPresetFile(mixedCommon) && processor->insertEffect(Slot::springReverb),
           "Could not create the alternating Live fixture");
    settings = processor->values();
    settings[index(Param::springOn)] = 1.0f;
    settings[index(Param::springMix)] = 100.0f;
    settings[index(Param::springPreDelay)] = 20.0f;
    processor->setValues(settings);
    const auto interleaved = save("Live Room Plate and Spring");

    const auto waitForReverb = [&]
    {
        const auto timeout = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (processor->assetStatus(Slot::convolutionReverb).loading && std::chrono::steady_clock::now() < timeout)
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        const auto asset = processor->assetStatus(Slot::convolutionReverb);
        expect(!asset.loading && asset.custom, "Could not prepare the convolution test IR");
    };
    const auto peakAfterRecall = [&](const juce::File& seed, const juce::File& destination, Processor::LiveTailMode mode, bool inLive,
                                    bool waitForIr = false, std::array<int, 2> window = { 0, 128 })
    {
        auto& switches = *processor->standaloneMidiSwitches();
        switches.setLiveEnabled(false);
        expect(processor->importPresetFile(seed), "Could not recall the Live seed");
        processor->prepareToPlay(48000, 128);
        if (waitForIr)
            waitForReverb();
        processor->setLiveTailMode(mode);
        switches.setLiveEnabled(inLive);

        juce::AudioBuffer<float> audio(2, 128);
        juce::MidiBuffer midi;
        const auto render = [&](float strike)
        {
            audio.clear();
            audio.setSample(0, 0, strike);
            const juce::ScopedLock lock(processor->getCallbackLock());
            processor->processBlock(audio, midi);
            return audio.getMagnitude(0, 0, 128);
        };
        render(0.25f);
        for (auto block = 0; block < 7; ++block)
            render(0.0f);
        expect(processor->importPresetFile(destination), "Could not switch Live delay fixtures");
        if (waitForIr)
            waitForReverb();

        float peak = 0;
        for (auto block = 0; block < window[1]; ++block)
        {
            const auto level = render(0.0f);
            if (block >= window[0])
                peak = std::max(peak, level);
        }
        processor->releaseResources();
        return peak;
    };
    using Mode = Processor::LiveTailMode;
    expect(peakAfterRecall(outgoing, matching, Mode::keepMatching, true) > 0.03f,
           "Keeping a matching Live delay cut its pending repeats");
    expect(peakAfterRecall(outgoing, matching, Mode::clear, true) < 1.0e-6f,
           "Clearing tails on an unchanged route let the previous delay ring");
    expect(peakAfterRecall(outgoing, retimed, Mode::keepMatching, true) < 1.0e-6f,
           "A changed delay time reused the old feedback in Live");
    expect(peakAfterRecall(synced, changedTempo, Mode::clear, false) > 0.03f
               && peakAfterRecall(synced, changedTempo, Mode::keepMatching, true) < 1.0e-6f,
           "A synced delay with changed tempo kept its pending repeat across a Live preset switch");
    expect(peakAfterRecall(outgoing, matching, Mode::clear, false) > 0.03f,
           "The Live preference changed preset recall in Studio");
    expect(peakAfterRecall(outgoing, removed, Mode::keepMatching, true) > 0.03f,
           "A saved Live preset removed an eligible pending delay repeat");
    expect(peakAfterRecall(outgoing, removed, Mode::clear, true) < 1.0e-6f
        && peakAfterRecall(outgoing, removed, Mode::keepMatching, false) < 1.0e-6f,
        "Clear tails or Studio recall enabled removed-slot spillover");
    expect(peakAfterRecall(vectorSeed, vectorRetained, Mode::keepMatching, true)
               > peakAfterRecall(outgoing, removed, Mode::keepMatching, true) * 1.1f
        && peakAfterRecall(vectorSeed, vectorRetained, Mode::clear, true) < 1.0e-6f
        && peakAfterRecall(vectorSeed, vectorEdited, Mode::keepMatching, true) < 1.0e-6f
        && peakAfterRecall(vectorSeed, vectorBypassed, Mode::keepMatching, true) < 1.0e-6f,
        "Live did not filter the removed delay with matching Vector, or passed it after the EQ changed");
    for (const auto& serial : { serialHall, serialHallFirst })
    {
        // Atrium has a dry component at maximum Mix. Observe its late field between the two Daymark repeats.
        constexpr std::array betweenRepeats { 45, 65 };
        const auto matchingTail = peakAfterRecall(serial, retainedHall, Mode::keepMatching, true, false, betweenRepeats);
        const auto clearedTail = peakAfterRecall(serial, retainedHall, Mode::clear, true, false, betweenRepeats);
        const auto changedTail = peakAfterRecall(serial, changedHall, Mode::keepMatching, true, false, betweenRepeats);
        if (matchingTail <= 0.005f || clearedTail >= 1.0e-6f || changedTail >= 1.0e-6f)
            throw std::runtime_error(serial.getFileName().toStdString() + " produced unexpected Atrium peaks. Matching "
                + std::to_string(matchingTail) + ", cleared " + std::to_string(clearedTail)
                + ", edited " + std::to_string(changedTail));
    }
    expect(peakAfterRecall(afterJoin, removed, Mode::keepMatching, true) > 0.03f
        && peakAfterRecall(afterJoin, removed, Mode::clear, true) < 1.0e-6f
        && peakAfterRecall(inBranch, removed, Mode::keepMatching, true) > 0.03f
        && peakAfterRecall(inBranch, removed, Mode::clear, true) < 1.0e-6f,
        "Live did not apply the selected tail policy to both branch and post-join delays");
    expect(peakAfterRecall(branchAndCommon, removed, Mode::keepMatching, true) > 1.0e-4f
        && peakAfterRecall(branchAndCommon, removed, Mode::clear, true) < 1.0e-6f,
        "Live did not preserve or clear the outgoing delay into the common reverb");
    expect(peakAfterRecall(branchAndCommon, retainedCommon, Mode::keepMatching, true) > 1.0e-4f
        && peakAfterRecall(branchAndCommon, retainedCommon, Mode::clear, true) < 1.0e-6f
        && peakAfterRecall(branchAndCommon, changedCommon, Mode::keepMatching, true) < 1.0e-6f
        && peakAfterRecall(branchAndCommon, bypassedCommon, Mode::keepMatching, true) < 1.0e-6f,
        "Live shared a changed reverb or lost the branch repeat into the retained reverb");
    expect(peakAfterRecall(mixedCommon, retainedCommon, Mode::keepMatching, true) > 1.0e-4f
        && peakAfterRecall(mixedCommon, retainedCommon, Mode::clear, true) < 1.0e-6f
        && peakAfterRecall(mixedCommon, changedCommon, Mode::keepMatching, true) < 1.0e-6f,
        "Live did not apply the tail policy to a removed room reverb before a retained plate");
    expect(peakAfterRecall(mixedCommon, retainedUpstream, Mode::keepMatching, true) > 1.0e-4f
        && peakAfterRecall(mixedCommon, retainedUpstream, Mode::clear, true) < 1.0e-6f,
        "Live lost the outgoing plate when the new rack kept the room reverb upstream");
    expect(peakAfterRecall(interleaved, retainedCommon, Mode::keepMatching, true) > 1.0e-5f
        && peakAfterRecall(interleaved, retainedCommon, Mode::clear, true) < 1.0e-6f,
        "Live lost the tail when a retained plate sat between two removed reverbs");

    processor->standaloneMidiSwitches()->setLiveEnabled(false);
    expect(processor->importPresetFile(removed) && processor->insertEffect(Slot::convolutionReverb),
           "Could not install the Live convolution fixture");
    settings = processor->values();
    settings[index(Param::convolutionReverbOn)] = 1.0f;
    settings[index(Param::convolutionReverbMix)] = settings[index(Param::convolutionReverbDecay)] = 100.0f;
    settings[index(Param::convolutionReverbPreDelay)] = settings[index(Param::convolutionReverbDiffusion)] = 0.0f;
    processor->setValues(settings);
    processor->prepareToPlay(48000, 128);
    const auto saveIr = [&](const juce::String& name, std::size_t tap, float level)
    {
        const auto ir = folder.getChildFile(name + ".wav");
        Wave response { 48000, std::vector<float>(tap + 1), {} };
        response.left[tap] = level;
        writeWave(ir.getFullPathName().toStdString(), response);
        processor->requestAsset(Slot::convolutionReverb, ir);
        waitForReverb();
        return save(name);
    };
    const auto longIr = saveIr("Live Long Convolution", 9600, 0.8f);
    const auto shortIr = saveIr("Live Short Convolution", 1200, -0.8f);
    processor->releaseResources();
    expect(peakAfterRecall(longIr, shortIr, Mode::keepMatching, true, true) > 0.03f
        && peakAfterRecall(longIr, shortIr, Mode::clear, true, true) < 1.0e-6f,
        "The Live policy lost the old IR reflection or kept it with Clear tails selected");

    processor->standaloneMidiSwitches()->setLiveEnabled(false);
    expect(processor->importPresetFile(mixedCommon), "Could not prepare the mixed Stonefield preset");
    processor->removeEffect(Slot::plateReverb);
    expect(processor->insertEffect(Slot::convolutionReverb, Slot::roomReverb, SignalRouting::Placement::before),
           "Could not place Stonefield upstream of the removed common stage");
    settings = processor->values();
    settings[index(Param::convolutionReverbOn)] = 1.0f;
    settings[index(Param::convolutionReverbMix)] = settings[index(Param::convolutionReverbDecay)] = 100.0f;
    settings[index(Param::convolutionReverbPreDelay)] = settings[index(Param::convolutionReverbDiffusion)] = 0.0f;
    processor->setValues(settings);
    processor->prepareToPlay(48000, 128);
    processor->requestAsset(Slot::convolutionReverb, folder.getChildFile("Live Long Convolution.wav"));
    waitForReverb();
    const auto stonefieldBefore = save("Live Stonefield Before Room");
    processor->removeEffect(Slot::roomReverb);
    expect(processor->insertEffect(Slot::roomReverb, Slot::convolutionReverb, SignalRouting::Placement::before),
           "Could not place Stonefield after the removed common stage");
    processor->setValues(settings);
    const auto stonefieldAfter = save("Live Stonefield After Room");
    processor->removeEffect(Slot::roomReverb);
    processor->removeEffect(Slot::digitalDelay);
    const auto stonefieldOnly = save("Live Retained Stonefield");
    processor->requestAsset(Slot::convolutionReverb, folder.getChildFile("Live Short Convolution.wav"));
    waitForReverb();
    const auto changedIr = save("Live Retained Stonefield With Different IR");
    processor->releaseResources();
    for (const auto& source : { stonefieldBefore, stonefieldAfter })
        expect(peakAfterRecall(source, stonefieldOnly, Mode::keepMatching, true, true) > 1.0e-4f
            && peakAfterRecall(source, stonefieldOnly, Mode::clear, true, true) < 1.0e-6f
            && peakAfterRecall(source, changedIr, Mode::keepMatching, true, true) < 1.0e-6f,
            "Live lost the branch return through a matching Stonefield or accepted a changed IR");
}
} // namespace

/// Check scene state, concurrent switch rendering, and the standalone Live preset tail settings.
void runLiveScenesTests(const juce::File& folder)
{
    checkSceneStorage(folder);
    checkAudioDuringSceneRecall();
    checkPresetTailPolicy(folder);
}
