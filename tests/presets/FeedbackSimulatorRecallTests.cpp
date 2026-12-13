#include "apps/plugin/Processor.h"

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

void feedbackSimulatorRecall(Processor& processor)
{
    constexpr auto first = Slot::feedbackSimulator, second = Slot::feedbackSimulator2;
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::swell),
           "Could not prepare a Dawnrise rig before adding Howlback");
    const auto baseline = processor.getLatencySamples();
    const auto previousChain = processor.routingState().chain;
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto version = [](const juce::MemoryBlock& state)
    {
        const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
        return xml ? xml->getIntAttribute("version") : 0;
    };
    expect(version(previous) == 100, "A Dawnrise rig no longer saves as version 100");
    expect(processor.insertEffect(first, Slot::amp, SignalRouting::Placement::before)
           && processor.duplicateEffect(first) && processor.getLatencySamples() == baseline,
           "Adding two Howlback instances changed the rack latency or failed");

    const auto parameter = [&](Slot slot, Param id)
    {
        return processor.automation().getParameter(Processor::parameterId(slot, id));
    };
    const auto set = [&](Slot slot, Param id, float value)
    {
        auto* control = parameter(slot, id);
        expect(control != nullptr, "Howlback did not expose an automation parameter");
        control->setValueNotifyingHost(control->convertTo0to1(value));
    };
    const auto has = [&](Slot slot, Param id, float value)
    {
        const auto* control = parameter(slot, id);
        return control != nullptr && std::abs(control->convertFrom0to1(control->getValue()) - value) < 0.05f;
    };
    const auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(parameter(first, Param::feedbackHarmonic));
    expect(choice != nullptr && choice->choices.size() == static_cast<int>(feedbackHarmonics.size()),
           "Howlback did not expose all three harmonic choices to the host");
    set(first, Param::feedbackHarmonic, 2);
    set(first, Param::feedbackRise, 225);
    set(second, Param::feedbackHarmonic, 0);
    set(second, Param::feedbackLevel, 64);
    processor.triggerEffectFootswitch(second);
    expect(processor.effectEnabled(first) && !processor.effectEnabled(second), "Howlback's footswitch changed the wrong slot");

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    expect(version(saved) == 101, "Howlback did not use the new rig version");
    expect(processor.importEffectPreset(second, processor.exportEffectPreset(first))
           && has(second, Param::feedbackHarmonic, 2) && has(second, Param::feedbackRise, 225)
           && !processor.effectEnabled(second), "Howlback effect preset transfer lost a control or changed bypass");
    expect(!processor.importEffectPreset(second, "CyfrinEffect 1\nfeedback_simulator\nfeedback_sim_rise=225\n"
           "feedback_sim_harmonic=0.5\nfeedback_sim_level=64\n"), "Howlback accepted a fractional harmonic in an effect preset");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain && has(first, Param::feedbackHarmonic, 1),
           "Version 100 recall did not preserve routing and default Howlback settings");
    expect(processor.importState(saved.getData(), static_cast<int>(saved.getSize()))
           && processor.routingState().chain == chain && processor.getLatencySamples() == baseline
           && has(first, Param::feedbackHarmonic, 2) && has(first, Param::feedbackRise, 225)
           && has(second, Param::feedbackHarmonic, 0) && has(second, Param::feedbackLevel, 64)
           && !processor.effectEnabled(second), "Version 101 recall lost independent Howlback controls or bypass");
}
} // namespace cyfrin::test
