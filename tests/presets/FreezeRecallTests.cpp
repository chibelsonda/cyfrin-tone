#include "apps/plugin/Processor.h"
#include "features/midi/MidiSwitches.h"

#include <cmath>
#include <stdexcept>

namespace cyfrin::test
{
namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}
}

void freezeRecall(Processor& processor, juce::AudioBuffer<float>& audio, void (*dispatchMidi)())
{
    constexpr auto first = Slot::freeze, second = Slot::freeze2;
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::polyphonicPitch),
           "Could not prepare the earlier Chordline rig");
    const auto baseline = processor.getLatencySamples();
    const auto previousChain = processor.routingState().chain;
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto xml = [](const juce::MemoryBlock& state)
    {
        return juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
    };
    const auto old = xml(previous);
    expect(old && old->getIntAttribute("version") == 98, "Chordline rigs no longer use version 98");
    expect(processor.insertEffect(first) && processor.getLatencySamples() == baseline,
           "Could not insert Frostline at the existing rig latency");

    const auto parameter = [&](Slot slot, Param id)
    {
        return processor.automation().getParameter(Processor::parameterId(slot, id));
    };
    const auto matches = [&](Slot slot, Param id, float value)
    {
        const auto* control = parameter(slot, id);
        return control != nullptr && std::abs(control->convertFrom0to1(control->getValue()) - value) < 0.05f;
    };
    const auto set = [&](Slot slot, Param id, float value)
    {
        auto* control = parameter(slot, id);
        expect(control != nullptr, "Frostline did not publish an automatable control");
        control->setValueNotifyingHost(control->convertTo0to1(value));
    };
    processor.triggerEffectFootswitch(first);
    expect(matches(first, Param::freezeHold, 1.0f) && processor.effectEnabled(first),
           "Frostline's footswitch did not arm the hold independently of bypass");
    expect(processor.duplicateEffect(first) && matches(second, Param::freezeHold, 0.0f),
           "Duplicating Frostline copied its transient Hold switch");
    set(first, Param::freezeMix, 60.0f);
    set(second, Param::freezeRelease, 920.0f);

    auto& switches = *processor.standaloneMidiSwitches();
    const auto target = MidiSwitches::rackTarget(second);
    switches.learn(target);
    const auto press = [&]
    {
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(10, 35, static_cast<juce::uint8>(100)), 0);
        audio.clear();
        processor.processBlock(audio, midi);
        dispatchMidi();
    };
    press();
    expect(switches.binding(target).kind == MidiSwitches::Kind::note && matches(second, Param::freezeHold, 0),
           "The Frostline learn gesture changed Hold before assigning the switch");
    press();
    expect(matches(second, Param::freezeHold, 1) && processor.effectEnabled(second),
           "Learned Frostline MIDI switch changed bypass or failed to arm the hold");
    switches.clear(target);

    processor.setEffectEnabled(second, false);
    const auto chain = processor.routingState().chain;
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    const auto document = xml(saved);
    expect(document && document->getIntAttribute("version") == 99, "Frostline did not save with the new rig version");
    for (const auto* child : document->getChildIterator())
        expect(!child->getStringAttribute("id").startsWith("freeze_hold"), "A rig stored Frostline's transient hold state");

    expect(processor.importEffectPreset(second, processor.exportEffectPreset(first))
           && matches(second, Param::freezeMix, 60) && matches(second, Param::freezeHold, 1)
           && !processor.effectEnabled(second), "Frostline effect-preset transfer changed hold or bypass");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain && matches(first, Param::freezeHold, 0),
           "Importing a version 98 rig added Frostline or restored a hold");
    expect(processor.importState(saved.getData(), static_cast<int>(saved.getSize()))
           && processor.routingState().chain == chain && matches(first, Param::freezeMix, 60)
           && matches(second, Param::freezeRelease, 920) && !processor.effectEnabled(second)
           && matches(second, Param::freezeHold, 0) && processor.getLatencySamples() == baseline,
           "Frostline recall lost independent settings or armed a live capture");
}
} // namespace cyfrin::test
