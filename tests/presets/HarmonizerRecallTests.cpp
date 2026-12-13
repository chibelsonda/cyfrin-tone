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

void harmonizerRecall(Processor& processor)
{
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::detune),
           "Could not create a version 95 rig before inserting Keyline");
    const auto previousChain = processor.routingState().chain;
    const auto latency = processor.getLatencySamples();
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto earlierXml = juce::AudioProcessor::getXmlFromBinary(previous.getData(), static_cast<int>(previous.getSize()));
    expect(earlierXml && earlierXml->getIntAttribute("version") == 95, "Twinrail rigs no longer use version 95");

    constexpr auto primary = Slot::harmonizer, copy = Slot::harmonizer2;
    expect(processor.insertEffect(primary) && processor.duplicateEffect(primary)
           && processor.getLatencySamples() == latency, "Could not add both Keyline slots at the existing latency");
    const auto control = [&](Slot slot, Param param) -> juce::RangedAudioParameter&
    {
        auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, param));
        expect(parameter != nullptr, "Keyline did not publish both copies of its controls");
        return *parameter;
    };
    const auto set = [&](Slot slot, Param param, float value)
    {
        auto& parameter = control(slot, param);
        parameter.setValueNotifyingHost(parameter.convertTo0to1(value));
    };
    const auto matches = [&](Slot slot, Param param, float value)
    {
        const auto& parameter = control(slot, param);
        return std::abs(parameter.convertFrom0to1(parameter.getValue()) - value) < 0.001f;
    };
    set(primary, Param::harmonyKey, 2);
    set(primary, Param::harmonyInterval, 1);
    set(copy, Param::harmonyKey, 9);
    set(copy, Param::harmonyScale, 1);
    set(copy, Param::harmonyMix, 64);
    processor.setEffectEnabled(copy, false);

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    expect(xml && xml->getIntAttribute("version") == 96 && xml->getStringAttribute("modules").endsWith(":851968"),
           "Keyline did not save both slots alongside Twinrail");
    expect(processor.importEffectPreset(copy, processor.exportEffectPreset(primary))
           && matches(copy, Param::harmonyKey, 2) && matches(copy, Param::harmonyInterval, 1)
           && !processor.effectEnabled(copy), "Keyline preset transfer lost its key or changed bypass");
    expect(!processor.importEffectPreset(copy,
           "CyfrinEffect 1\nharmonizer\nharmony_key=4.5\nharmony_scale=0\nharmony_interval=0\nharmony_mix=42\n"),
           "Keyline accepted a fractional key in an effect preset");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain, "Version 95 recall did not preserve Twinrail routing");
    expect(processor.importState(current.getData(), static_cast<int>(current.getSize()))
           && processor.routingState().chain == chain && processor.getLatencySamples() == latency
           && matches(primary, Param::harmonyKey, 2) && matches(primary, Param::harmonyInterval, 1)
           && matches(copy, Param::harmonyKey, 9) && matches(copy, Param::harmonyScale, 1)
           && matches(copy, Param::harmonyMix, 64)
           && !processor.effectEnabled(copy), "Keyline recall lost independent key, scale, interval, or bypass");
}
} // namespace cyfrin::test
