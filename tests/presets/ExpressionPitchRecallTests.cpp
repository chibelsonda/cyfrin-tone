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
} // namespace

void expressionPitchRecall(Processor& processor, juce::AudioBuffer<float>& audio, void (*dispatchMidi)())
{
    constexpr auto first = Slot::expressionPitch, second = Slot::expressionPitch2;
    constexpr auto heel = Param::expressionPitchHeel, toe = Param::expressionPitchToe;
    constexpr auto position = Param::expressionPitchPosition, mix = Param::expressionPitchMix;
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::harmonizer),
           "Could not create a version 96 rig before adding Switchyard");
    const auto earlierChain = processor.routingState().chain;
    juce::MemoryBlock earlier;
    processor.getStateInformation(earlier);
    const auto version = [](const juce::MemoryBlock& state)
    {
        const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
        return xml ? xml->getIntAttribute("version") : 0;
    };
    expect(version(earlier) == 96, "Adding Switchyard changed the previous rig format");
    expect(processor.insertEffect(first) && processor.duplicateEffect(first), "Could not insert two Switchyard instances");

    const auto parameter = [&](Slot slot, Param param)
    {
        return processor.automation().getParameter(Processor::parameterId(slot, param));
    };
    const auto set = [&](Slot slot, Param param, float value)
    {
        auto* control = parameter(slot, param);
        expect(control != nullptr, "Switchyard did not publish a parameter for host automation");
        control->setValueNotifyingHost(control->convertTo0to1(value));
    };
    const auto matches = [&](Slot slot, Param param, float value)
    {
        const auto* control = parameter(slot, param);
        return control != nullptr && std::abs(control->convertFrom0to1(control->getValue()) - value) < 0.05f;
    };
    set(first, heel, -24);
    set(second, toe, -12);
    set(second, mix, 63);

    constexpr auto firstTarget = MidiSwitches::expressionTarget(first), secondTarget = MidiSwitches::expressionTarget(second);
    static_assert(firstTarget != MidiSwitches::Target::none && secondTarget != MidiSwitches::Target::none);
    auto& switches = *processor.standaloneMidiSwitches();
    const auto send = [&](int channel, int value)
    {
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::controllerEvent(channel, 11, value), 12);
        audio.clear();
        processor.processBlock(audio, midi);
        dispatchMidi();
    };
    switches.learn(firstTarget);
    send(5, 10);
    switches.learn(secondTarget);
    send(6, 15);
    expect(switches.restoreAssignments(*switches.saveAssignments()), "Switchyard MIDI mappings did not restore");
    send(5, 127);
    send(6, 64);
    expect(matches(first, position, 100) && matches(second, position, 50.4f),
           "The two Switchyard treadles did not respond independently to learned MIDI");
    switches.clear(firstTarget);
    switches.clear(secondTarget);

    processor.setEffectEnabled(second, false);
    const auto chain = processor.routingState().chain;
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    expect(version(saved) == 97, "Switchyard did not save with the expression-pitch rig format");
    expect(processor.importEffectPreset(second, processor.exportEffectPreset(first))
           && matches(second, heel, -24) && matches(second, position, 100) && !processor.effectEnabled(second),
           "Switchyard effect-preset transfer lost heel, treadle position, or bypass");
    expect(!processor.importEffectPreset(second, "CyfrinEffect 1\nexpression_pitch\nexpression_pitch_heel=0.5\n"
           "expression_pitch_toe=12\nexpression_pitch_mix=100\nexpression_pitch_position=0\n"),
           "Switchyard accepted a fractional heel endpoint");
    expect(processor.importState(earlier.getData(), static_cast<int>(earlier.getSize()))
           && processor.routingState().chain == earlierChain, "Version 96 recall changed earlier routing");
    expect(processor.importState(saved.getData(), static_cast<int>(saved.getSize()))
           && processor.routingState().chain == chain && matches(first, heel, -24) && matches(first, position, 100)
           && matches(second, toe, -12) && matches(second, position, 50.4f) && matches(second, mix, 63)
           && !processor.effectEnabled(second), "Switchyard recall lost separate endpoints, position, mix, or bypass");
}
} // namespace cyfrin::test
