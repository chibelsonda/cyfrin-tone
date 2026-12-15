#include "apps/plugin/Processor.h"
#include "features/midi/MidiSwitches.h"

#include <chrono>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}
} // namespace

/// Exercise the standalone MIDI callback, deferred Live action queue, and settings round trip.
void runLiveNavigationMidiTests()
{
    using Target = cyfrin::MidiSwitches::Target;
    using Kind = cyfrin::MidiSwitches::Kind;
    using Message = juce::MidiMessage;

    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    auto processor = std::make_unique<cyfrin::Processor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    processor->prepareToPlay(48000, 128);
    auto& switches = *processor->standaloneMidiSwitches();
    juce::AudioBuffer<float> audio(2, 128);
    const auto render = [&](std::initializer_list<Message> messages)
    {
        juce::MidiBuffer midi;
        int frame = 0;
        for (const auto& message : messages)
            midi.addEvent(message, frame++);
        audio.clear();
        processor->processBlockBypassed(audio, midi);
    };
    const auto dispatch = []
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(12));
        juce::Timer::callPendingTimersSynchronously();
    };

    const auto next = Message::controllerEvent(8, 71, 127);
    const auto releaseNext = Message::controllerEvent(8, 71, 0);
    const auto previous = Message::noteOn(7, 42, static_cast<juce::uint8>(90));
    const auto releasePrevious = Message::noteOff(7, 42);

    switches.setLiveEnabled(true);
    switches.learn(Target::liveNext);
    render({ releaseNext });
    dispatch();
    expect(switches.learning() == Target::liveNext, "A CC release trained the Next binding");
    render({ next });
    dispatch();
    expect(switches.binding(Target::liveNext).kind == Kind::controller
               && switches.binding(Target::liveNext).channel == 8 && !switches.takeLiveAction(),
           "Learning Next lost its channel or also triggered navigation");

    switches.learn(Target::livePrevious);
    render({ releasePrevious, previous });
    dispatch();
    expect(switches.binding(Target::livePrevious).kind == Kind::note
               && switches.binding(Target::livePrevious).channel == 7 && !switches.takeLiveAction(),
           "Learning Previous captured the wrong event or stepped");
    render({ next, releaseNext, Message::controllerEvent(2, 71, 127), next, previous, releasePrevious });
    expect(switches.takeLiveAction() == Target::liveNext && switches.takeLiveAction() == Target::liveNext
               && switches.takeLiveAction() == Target::livePrevious && !switches.takeLiveAction(),
           "Same-block presses lost their order or accepted a release or another channel");

    render({ next });
    switches.setLiveEnabled(false);
    render({ previous, next });
    switches.setLiveEnabled(true);
    expect(!switches.takeLiveAction(), "Steps queued before or outside Live leaked into the reopened workspace");
    switches.learn(Target::livePrevious);
    switches.setLiveEnabled(false);
    expect(switches.learning() == Target::none && switches.binding(Target::livePrevious).number == 42,
           "Leaving Live kept learning armed or lost the existing assignment");

    const auto saved = switches.saveAssignments();
    const auto* live = saved->getChildByName("Live");
    expect(live != nullptr && live->getStringAttribute("target") == "previous", "Live navigation used an unstable numeric target");
    cyfrin::MidiSwitches restored;
    expect(restored.restoreAssignments(*saved) && restored.saveAssignments()->isEquivalentTo(saved.get(), true),
           "Saving and restoring Live MIDI changed the assignment table");
    expect(switches.restoreAssignments(*saved), "Could not restore Live bindings in a standalone processor");
    switches.setLiveEnabled(true);
    render({ previous });
    switches.clear(Target::livePrevious);
    expect(!switches.takeLiveAction(), "Removing an assignment left its pending step active");
    render({ Message::programChange(2, 1), next });
    dispatch();
    expect(processor->activePresetProgram() == 1 && switches.takeLiveAction() == Target::liveNext
               && !switches.takeLiveAction(), "Live navigation interfered with ordinary MIDI Program Change");

    juce::MidiBuffer burst;
    for (int frame = 0; frame < audio.getNumSamples(); ++frame)
        burst.addEvent(next, frame);
    audio.clear();
    processor->processBlockBypassed(audio, burst);
    int steps = 0;
    while (switches.takeLiveAction() == Target::liveNext)
        ++steps;
    expect(steps > 0 && steps < audio.getNumSamples(), "An unrealistic MIDI burst could queue an unbounded number of recalls");

    using Switches = cyfrin::MidiSwitches;
    const auto sceneA = Switches::liveSceneTarget(0), sceneD = Switches::liveSceneTarget(3);
    const auto recallA = Message::controllerEvent(3, 25, 127);
    const auto recallD = Message::noteOn(4, 43, static_cast<juce::uint8>(100));
    expect(Switches::liveSceneTarget(cyfrin::LiveScenes::capacity) == Target::none
               && !Switches::liveSceneIndex(Target::liveNext) && Switches::liveSceneIndex(sceneD) == 3,
           "Live MIDI targets did not match the scene slots");
    expect(processor->storeLiveScene(0), "Could not store the scene used for MIDI recall");
    const auto rig = processor->activePresetReference();
    switches.learn(sceneA);
    render({ Message::controllerEvent(3, 25, 0), recallA });
    dispatch();
    expect(switches.binding(sceneA).channel == 3 && !switches.takeLiveAction(),
           "Scene Learn missed the press or also recalled the scene");
    switches.learn(sceneD);
    render({ recallD });
    dispatch();
    render({ next, Message::controllerEvent(2, 25, 127), recallA, recallD });
    expect(switches.takeLiveAction() == Target::liveNext && switches.takeLiveAction() == sceneA
               && switches.takeLiveAction() == sceneD && !switches.takeLiveAction(),
           "Scene and preset commands did not keep their order and MIDI channels");
    expect(processor->recallLiveScene(*Switches::liveSceneIndex(sceneA))
               && !processor->recallLiveScene(*Switches::liveSceneIndex(sceneD))
               && processor->activePresetReference() == rig && !processor->liveScenes().slots[3],
           "Scene recall changed the rig or created a scene in an empty slot");

    const auto withScenes = switches.saveAssignments();
    const auto* sceneBinding = withScenes->getChildByName("LiveScene");
    expect(sceneBinding != nullptr && sceneBinding->getStringAttribute("target") == "a"
               && restored.restoreAssignments(*withScenes) && restored.binding(sceneD).number == 43
               && restored.saveAssignments()->isEquivalentTo(withScenes.get(), true),
           "Scene bindings did not survive the settings round trip");
    render({ recallA });
    switches.setLiveEnabled(false);
    switches.learn(sceneD);
    render({ recallD });
    switches.setLiveEnabled(true);
    expect(switches.learning() == Target::none && !switches.takeLiveAction(),
           "A scene press or a late Learn request leaked into another Live session");
}
