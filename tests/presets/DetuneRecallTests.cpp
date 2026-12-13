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

void detuneRecall(Processor& processor)
{
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::pitchShifter),
           "Could not create a version 94 rig before inserting Twinrail");
    const auto previousChain = processor.routingState().chain;
    const auto latency = processor.getLatencySamples();
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto earlierXml = juce::AudioProcessor::getXmlFromBinary(previous.getData(), static_cast<int>(previous.getSize()));
    expect(earlierXml && earlierXml->getIntAttribute("version") == 94, "Switchback rigs no longer use version 94");

    constexpr auto primary = Slot::detune, copy = Slot::detune2;
    expect(processor.insertEffect(primary) && processor.duplicateEffect(primary)
           && processor.getLatencySamples() == latency, "Could not add both Twinrail slots at the existing latency");
    const auto control = [&](Slot slot, Param param) -> juce::RangedAudioParameter&
    {
        auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, param));
        expect(parameter != nullptr, "Twinrail did not publish both copies of its controls");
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
    set(primary, Param::detuneCents, 16);
    set(primary, Param::detuneWidth, 45);
    set(copy, Param::detuneCents, 27);
    set(copy, Param::detuneMix, 68);
    processor.setEffectEnabled(copy, false);

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    expect(xml && xml->getIntAttribute("version") == 95 && xml->getStringAttribute("modules").endsWith(":212992"),
           "Twinrail did not save both slots alongside Switchback");
    expect(processor.importEffectPreset(copy, processor.exportEffectPreset(primary))
           && matches(copy, Param::detuneCents, 16) && matches(copy, Param::detuneWidth, 45)
           && !processor.effectEnabled(copy), "Twinrail preset transfer lost its tuning or changed bypass");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain, "Version 94 recall did not preserve Switchback routing");
    expect(processor.importState(current.getData(), static_cast<int>(current.getSize()))
           && processor.routingState().chain == chain && processor.getLatencySamples() == latency
           && matches(primary, Param::detuneCents, 16) && matches(primary, Param::detuneWidth, 45)
           && matches(copy, Param::detuneCents, 27) && matches(copy, Param::detuneMix, 68)
           && !processor.effectEnabled(copy), "Twinrail recall lost independent tuning, stereo width, or bypass");
}
} // namespace cyfrin::test
