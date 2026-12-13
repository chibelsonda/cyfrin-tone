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

void toneStackEqualizerRecall(Processor& processor)
{
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::digitalDelay),
           "Could not create a version 91 rig before inserting Crestline");
    const auto previousChain = processor.routingState().chain;
    const auto latency = processor.getLatencySamples();
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto previousXml = juce::AudioProcessor::getXmlFromBinary(previous.getData(), static_cast<int>(previous.getSize()));
    expect(previousXml && previousXml->getIntAttribute("version") == 91, "Daymark rigs no longer use version 91");

    constexpr auto primary = Slot::toneStackEq, copy = Slot::toneStackEq2;
    expect(processor.insertEffect(primary) && processor.duplicateEffect(primary) && processor.getLatencySamples() == latency,
           "Could not add independent Crestline slots at the existing latency");
    const auto control = [&](Slot slot, Param param) -> juce::RangedAudioParameter&
    {
        auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, param));
        expect(parameter != nullptr, "Crestline did not publish both copies of its controls");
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
    set(primary, Param::toneStackBass, 5.5f);
    set(primary, Param::toneStackMiddle, -6.5f);
    set(copy, Param::toneStackTreble, 7.5f);
    processor.setEffectEnabled(copy, false);

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    expect(xml && xml->getIntAttribute("version") == 92 && xml->getStringAttribute("modules").endsWith(":3328"),
           "Crestline did not save both slots alongside Daymark");
    expect(processor.importEffectPreset(copy, processor.exportEffectPreset(primary))
           && matches(copy, Param::toneStackBass, 5.5f) && matches(copy, Param::toneStackMiddle, -6.5f)
           && !processor.effectEnabled(copy), "Crestline effect preset transfer lost band gains or changed bypass");

    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain, "Version 91 recall did not preserve Daymark routing");
    expect(processor.importState(current.getData(), static_cast<int>(current.getSize()))
           && processor.routingState().chain == chain && processor.getLatencySamples() == latency
           && matches(primary, Param::toneStackBass, 5.5f) && matches(primary, Param::toneStackMiddle, -6.5f)
           && matches(copy, Param::toneStackBass, 0.0f) && matches(copy, Param::toneStackTreble, 7.5f)
           && !processor.effectEnabled(copy), "Crestline recall lost independent band gains or bypass");
}
} // namespace cyfrin::test
