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

int version(const juce::MemoryBlock& state)
{
    const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
    return xml ? xml->getIntAttribute("version") : 0;
}
} // namespace

void stereoWidthRecall(Processor& processor)
{
    constexpr auto first = Slot::stereoWidth, second = Slot::stereoWidth2;
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::guitarSynth),
           "Could not prepare a Wireform rig before adding Spanline");
    const auto latency = processor.getLatencySamples();
    const auto previousChain = processor.routingState().chain;
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    expect(version(previous) == 102, "A Wireform rig no longer saves as version 102");

    expect(processor.insertEffect(first) && processor.duplicateEffect(first) && processor.getLatencySamples() == latency,
           "Adding two Spanline instances changed the rack latency or failed");
    const auto controlFor = [&](Slot slot)
    {
        auto* control = processor.automation().getParameter(Processor::parameterId(slot, Param::stereoWidthAmount));
        expect(control != nullptr, "Spanline did not expose width as a host parameter");
        return control;
    };
    const auto firstControl = controlFor(first);
    const auto secondControl = controlFor(second);
    const auto set = [](juce::RangedAudioParameter& control, float value)
    {
        control.setValueNotifyingHost(control.convertTo0to1(value));
    };
    const auto has = [](const juce::RangedAudioParameter& control, float value)
    {
        return std::abs(control.convertFrom0to1(control.getValue()) - value) < 0.05f;
    };
    set(*firstControl, 176.2f);
    set(*secondControl, 37.4f);
    processor.triggerEffectFootswitch(second);
    expect(processor.effectEnabled(first) && !processor.effectEnabled(second), "Spanline footswitch changed the wrong slot");
    const auto chain = processor.routingState().chain;
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    expect(version(saved) == 103, "Spanline did not use the new rig version");

    expect(processor.importEffectPreset(second, processor.exportEffectPreset(first))
           && has(*secondControl, 176.2f) && !processor.effectEnabled(second), "Spanline effect preset lost width or changed bypass");
    expect(!processor.importEffectPreset(second, "CyfrinEffect 1\nstereo_width\nstereo_width_amount=200.1\n"),
           "Spanline accepted width above its range");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain && has(*firstControl, 100) && has(*secondControl, 100),
           "Version 102 recall changed routing or did not restore the default width");
    expect(processor.importState(saved.getData(), static_cast<int>(saved.getSize())) && processor.routingState().chain == chain
           && processor.getLatencySamples() == latency && has(*firstControl, 176.2f) && has(*secondControl, 37.4f)
           && processor.effectEnabled(first) && !processor.effectEnabled(second),
           "Version 103 recall lost independent Spanline settings or bypass");
}
} // namespace cyfrin::test
