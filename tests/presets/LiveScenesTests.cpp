#include "apps/plugin/Processor.h"
#include "features/presets/UserPresets.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <numbers>
#include <stdexcept>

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
} // namespace

void runLiveScenesTests(const juce::File& folder)
{
    checkSceneStorage(folder);
    checkAudioDuringSceneRecall();
}
