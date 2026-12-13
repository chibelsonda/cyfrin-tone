#include "apps/plugin/Processor.h"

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

int version(const juce::MemoryBlock& state)
{
    const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
    return xml ? xml->getIntAttribute("version") : 0;
}
} // namespace

void phaseInverterRecall(Processor& processor)
{
    constexpr auto first = Slot::phaseInverter, second = Slot::phaseInverter2;
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::stereoWidth),
           "Could not prepare a Spanline rig before adding Counterphase");
    const auto latency = processor.getLatencySamples();
    const auto previousChain = processor.routingState().chain;
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    expect(version(previous) == 103, "A Spanline rig no longer saves as version 103");

    expect(processor.insertEffect(first) && processor.duplicateEffect(first) && processor.getLatencySamples() == latency,
           "Adding two Counterphase instances changed the rack latency or failed");
    const auto toggleFor = [&](Slot slot, Param id) -> juce::AudioParameterBool&
    {
        auto* control = dynamic_cast<juce::AudioParameterBool*>(processor.automation().getParameter(Processor::parameterId(slot, id)));
        expect(control != nullptr, "Counterphase did not expose a boolean automation parameter");
        return *control;
    };
    auto& leftA = toggleFor(first, Param::phaseInvertLeft);
    auto& rightA = toggleFor(first, Param::phaseInvertRight);
    auto& leftB = toggleFor(second, Param::phaseInvertLeft);
    auto& rightB = toggleFor(second, Param::phaseInvertRight);
    leftA.setValueNotifyingHost(1.0f);
    rightB.setValueNotifyingHost(1.0f);
    processor.triggerEffectFootswitch(second);
    expect(leftA.get() && !rightA.get() && !leftB.get() && rightB.get()
           && processor.effectEnabled(first) && !processor.effectEnabled(second), "Counterphase slots shared a switch or bypass setting");

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    expect(version(saved) == 104, "Counterphase did not use the new rig version");
    expect(processor.importEffectPreset(second, processor.exportEffectPreset(first))
           && leftB.get() && !rightB.get() && !processor.effectEnabled(second), "Counterphase effect preset lost a switch or changed bypass");
    expect(!processor.importEffectPreset(second, "CyfrinEffect 1\nphase_inverter\nphase_invert_left=0.5\nphase_invert_right=0\n"),
           "Counterphase accepted a non-boolean polarity switch value");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize())) && processor.routingState().chain == previousChain
           && !leftA.get() && !rightA.get() && !leftB.get() && !rightB.get(), "Version 103 recall changed routing or retained polarity switches");
    expect(processor.importState(saved.getData(), static_cast<int>(saved.getSize())) && processor.routingState().chain == chain
           && processor.getLatencySamples() == latency && leftA.get() && !rightA.get() && !leftB.get() && rightB.get()
           && processor.effectEnabled(first) && !processor.effectEnabled(second), "Version 104 recall lost independent polarity or bypass settings");
}
} // namespace cyfrin::test
