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
}

void swellRecall(Processor& processor)
{
    constexpr auto first = Slot::swell, second = Slot::swell2;
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::freeze),
           "Could not prepare a Frostline rig for the backward-compatibility test");
    const auto baseline = processor.getLatencySamples();
    const auto previousChain = processor.routingState().chain;
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto version = [](const juce::MemoryBlock& state)
    {
        const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
        return xml ? xml->getIntAttribute("version") : 0;
    };
    expect(version(previous) == 99, "The Frostline-only rig no longer saved as version 99");
    expect(processor.insertEffect(first, Slot::amp, SignalRouting::Placement::before)
           && processor.duplicateEffect(first) && processor.getLatencySamples() == baseline,
           "Dawnrise instances could not be inserted without changing rig latency");

    const auto parameter = [&](Slot slot, Param id)
    {
        return processor.automation().getParameter(Processor::parameterId(slot, id));
    };
    const auto set = [&](Slot slot, Param id, float value)
    {
        auto* control = parameter(slot, id);
        expect(control != nullptr, "Dawnrise did not expose an automation parameter");
        control->setValueNotifyingHost(control->convertTo0to1(value));
    };
    const auto has = [&](Slot slot, Param id, float value)
    {
        const auto* control = parameter(slot, id);
        return control != nullptr && std::abs(control->convertFrom0to1(control->getValue()) - value) < 0.05f;
    };
    set(first, Param::swellAttack, 474.0f);
    set(first, Param::swellThreshold, -61.5f);
    set(second, Param::swellAttack, 910.0f);
    set(second, Param::swellMix, 68.0f);
    processor.triggerEffectFootswitch(second);
    expect(!processor.effectEnabled(second) && processor.getLatencySamples() == baseline,
           "Dawnrise's footswitch did not bypass only its own slot at the existing latency");

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    expect(version(saved) == 100, "A rig containing Dawnrise did not save as version 100");
    expect(processor.importEffectPreset(second, processor.exportEffectPreset(first))
           && has(second, Param::swellAttack, 474.0f) && has(second, Param::swellThreshold, -61.5f)
           && !processor.effectEnabled(second), "Dawnrise effect preset transfer changed bypass or lost its controls");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain && has(first, Param::swellAttack, 350.0f),
           "Loading version 99 did not restore the earlier rack and default Dawnrise controls");
    expect(processor.importState(saved.getData(), static_cast<int>(saved.getSize()))
           && processor.routingState().chain == chain && processor.getLatencySamples() == baseline
           && has(first, Param::swellAttack, 474.0f) && has(first, Param::swellThreshold, -61.5f)
           && has(second, Param::swellAttack, 910.0f) && has(second, Param::swellMix, 68.0f)
           && !processor.effectEnabled(second), "Version 100 lost independent Dawnrise settings, placement, or bypass");
}
} // namespace cyfrin::test
