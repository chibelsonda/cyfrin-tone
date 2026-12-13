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

void stereoBalanceRecall(Processor& processor)
{
    constexpr auto first = Slot::stereoBalance, second = Slot::stereoBalance2;
    expect(processor.selectFactoryPreset(0), "Could not prepare a factory rig for Centerline");
    processor.splitRoutingBefore(Slot::amp);
    const auto previousChain = processor.routingState().chain;
    expect(previousChain.parallel.active(), "Could not split the legacy rig");

    const auto parameter = [&](const juce::String& id) -> juce::RangedAudioParameter&
    {
        auto* control = processor.automation().getParameter(id);
        expect(control != nullptr, "A Centerline test parameter is missing");
        return *control;
    };
    const auto controlFor = [&](Slot slot) -> juce::RangedAudioParameter&
    {
        return parameter(Processor::parameterId(slot, Param::stereoBalancePosition));
    };
    const auto set = [](juce::RangedAudioParameter& control, float value)
    {
        control.setValueNotifyingHost(control.convertTo0to1(value));
    };
    const auto value = [](const juce::RangedAudioParameter& control)
    {
        return control.convertFrom0to1(control.getValue());
    };

    auto& routing = parameter(parameters[index(Param::abyMode)].id);
    set(routing, 1.0f);
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    expect(version(previous) == 106, "An ABY rig without Centerline no longer saves as version 106");

    auto& primary = controlFor(first);
    auto& copy = controlFor(second);
    expect(primary.getParameterIndex() > routing.getParameterIndex(), "Centerline changed the existing host parameter order");
    const auto latency = processor.getLatencySamples();
    expect(processor.insertEffect(first) && processor.duplicateEffect(first) && processor.getLatencySamples() == latency,
           "Centerline insertion or duplication failed or added latency");

    set(primary, -64);
    set(copy, 38);
    expect(primary.getCurrentValueAsText() == "L 64" && copy.getCurrentValueAsText() == "R 38"
           && primary.convertFrom0to1(primary.getValueForText("Center")) == 0,
           "Centerline host values lost their directional text");
    processor.triggerEffectFootswitch(second);
    const auto chain = processor.routingState().chain;
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    expect(version(saved) == 107, "Centerline did not save with the new rig version");

    expect(processor.importEffectPreset(second, processor.exportEffectPreset(first))
           && value(copy) == -64 && !processor.effectEnabled(second), "Centerline effect preset lost balance or changed bypass");
    expect(!processor.importEffectPreset(second, "CyfrinEffect 1\nstereo_balance\nstereo_balance_position=-101\n"),
           "Centerline accepted a value outside its range");
    const auto recall = [&](const juce::MemoryBlock& state)
    {
        return processor.importState(state.getData(), static_cast<int>(state.getSize())) && value(routing) == 1.0f;
    };
    expect(recall(previous) && processor.routingState().chain == previousChain && value(primary) == 0 && value(copy) == 0,
           "Version 106 recall changed the split, ABY selection, or neutral balance defaults");
    expect(recall(saved) && processor.routingState().chain == chain && processor.getLatencySamples() == latency
           && value(primary) == -64 && value(copy) == 38 && processor.effectEnabled(first) && !processor.effectEnabled(second),
           "Version 107 recall lost independent Centerline settings or bypass");
}
} // namespace cyfrin::test
