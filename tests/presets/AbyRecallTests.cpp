#include "apps/plugin/Processor.h"
#include "features/midi/MidiSwitches.h"

#include <chrono>
#include <stdexcept>
#include <thread>

namespace cyfrin::test
{
namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

int version(const juce::MemoryBlock& state)
{
    const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
    return xml ? xml->getIntAttribute("version") : 0;
}

void midiSelections(Processor& processor, const juce::RangedAudioParameter& parameter)
{
    auto& switches = *processor.standaloneMidiSwitches();
    juce::AudioBuffer<float> audio(2, 256);
    const auto process = [&](juce::MidiBuffer& midi)
    {
        audio.clear();
        processor.processBlock(audio, midi);
    };
    const auto dispatch = []
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(12));
        juce::Timer::callPendingTimersSynchronously();
    };
    const auto send = [&](const juce::MidiMessage& event)
    {
        juce::MidiBuffer midi;
        midi.addEvent(event, 12);
        process(midi);
        dispatch();
    };
    const auto selection = [&] { return abyModeFor(parameter.convertFrom0to1(parameter.getValue())); };
    const std::array events { juce::MidiMessage::controllerEvent(13, 21, 127), juce::MidiMessage::controllerEvent(13, 22, 127),
                              juce::MidiMessage::noteOn(13, 48, static_cast<juce::uint8>(100)) };
    for (std::size_t i = 0; i < abyModes.size(); ++i)
    {
        const auto target = MidiSwitches::abyTarget(abyModes[i]);
        switches.learn(target);
        send(events[i]);
        expect(switches.binding(target).kind != MidiSwitches::Kind::none && selection() == AbyMode::both,
               "Learning an ABY command switched the route or lost the binding");
    }

    const auto settings = switches.saveAssignments();
    for (const auto mode : abyModes)
        switches.clear(MidiSwitches::abyTarget(mode));
    expect(settings->getChildByName("Aby") != nullptr && switches.restoreAssignments(*settings),
           "Named ABY MIDI settings did not round-trip");

    juce::MidiBuffer presses;
    presses.addEvent(events[0], 8);
    presses.addEvent(events[0], 9);
    process(presses);
    expect(selection() == AbyMode::both, "The MIDI callback notified the host directly");
    dispatch();
    expect(selection() == AbyMode::a, "Repeated MIDI A presses cancelled each other");
    presses.addEvent(events[2], 8);
    presses.addEvent(events[1], 9);
    process(presses);
    dispatch();
    expect(selection() == AbyMode::b, "The last ABY MIDI selection did not win");

    send(juce::MidiMessage::controllerEvent(13, 21, 0));
    expect(selection() == AbyMode::b, "A MIDI CC release changed the ABY route");
    send(events[2]);
    expect(selection() == AbyMode::both, "A MIDI note did not return to Y mode");
    processor.joinRouting();
    send(events[0]);
    expect(selection() == AbyMode::both, "A MIDI ABY switch changed a serial rig");
    for (const auto mode : abyModes)
        switches.clear(MidiSwitches::abyTarget(mode));
}
} // namespace

void abyRecall(Processor& processor)
{
    expect(processor.selectFactoryPreset(0), "Could not prepare a rig for ABY recall");
    processor.splitRoutingBefore(Slot::amp);
    const auto chain = processor.routingState().chain;
    expect(chain.parallel.active(), "Could not split a rig for ABY recall");
    const auto latency = processor.getLatencySamples();
    const auto control = [&](Param id) -> juce::RangedAudioParameter&
    {
        auto* parameter = processor.automation().getParameter(parameters[index(id)].id);
        expect(parameter != nullptr, "Could not find an ABY test parameter");
        return *parameter;
    };
    const auto set = [&](Param id, float value)
    {
        auto& parameter = control(id);
        parameter.setValueNotifyingHost(parameter.convertTo0to1(value));
    };
    auto& routing = control(Param::abyMode);
    const auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&routing);
    expect(choice && choice->choices == juce::StringArray { "A", "B", "Y" }, "ABY modes are missing from host automation");
    set(Param::branchALevel, 3.0f);
    set(Param::branchBlend, 36.0f);
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    expect(version(previous) == 105, "A legacy branch-mixer rig no longer saves in version 105");

    set(Param::abyMode, 1.0f);
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    expect(version(saved) == 106, "An ABY selection did not enable version 106 preset recall");
    const auto selection = [&] { return abyModeFor(routing.convertFrom0to1(routing.getValue())); };
    const auto recall = [&](const juce::MemoryBlock& data, AbyMode expected)
    {
        auto& balance = control(Param::branchBlend);
        expect(processor.importState(data.getData(), static_cast<int>(data.getSize())) && processor.routingState().chain == chain
               && processor.getLatencySamples() == latency && selection() == expected
               && balance.convertFrom0to1(balance.getValue()) == 36.0f,
               "ABY preset recall changed routing, latency, or the stored blend");
    };
    recall(previous, AbyMode::both);
    recall(saved, AbyMode::b);
    set(Param::abyMode, 2.0f);
    midiSelections(processor, routing);
}
} // namespace cyfrin::test
