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

void digitalDelayRecall(Processor& processor)
{
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::multiStagePhaser),
           "Could not create a version 90 rig before inserting Daymark");
    const auto previousChain = processor.routingState().chain;
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto previousXml = juce::AudioProcessor::getXmlFromBinary(previous.getData(), static_cast<int>(previous.getSize()));
    expect(previousXml && previousXml->getIntAttribute("version") == 90, "Facet rigs no longer use version 90");

    expect(processor.insertEffect(Slot::digitalDelay) && processor.duplicateEffect(Slot::digitalDelay),
           "Could not add two Daymark slots");
    const auto control = [&](Slot slot, Param param) -> juce::RangedAudioParameter&
    {
        auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, param));
        expect(parameter != nullptr, "Daymark did not publish both copies of its timing controls");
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
    constexpr auto primary = Slot::digitalDelay, duplicate = Slot::digitalDelay2;
    set(primary, Param::digitalDelaySync, 1);
    set(primary, Param::digitalDelayDivision, 2);
    set(duplicate, Param::digitalDelayTime, 725);
    set(duplicate, Param::digitalDelayDamping, 4500);
    processor.setEffectEnabled(duplicate, false);

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    expect(xml && xml->getIntAttribute("version") == 91 && xml->getStringAttribute("modules").endsWith(":832"),
           "Daymark did not save both slots alongside Facet");
    expect(processor.importEffectPreset(duplicate, processor.exportEffectPreset(primary))
           && matches(duplicate, Param::digitalDelaySync, 1) && matches(duplicate, Param::digitalDelayDivision, 2)
           && !processor.effectEnabled(duplicate), "Daymark effect preset transfer lost beat timing or changed bypass");

    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain, "Version 90 recall did not preserve Facet routing");
    expect(processor.importState(current.getData(), static_cast<int>(current.getSize()))
           && processor.routingState().chain == chain
           && matches(primary, Param::digitalDelaySync, 1) && matches(primary, Param::digitalDelayDivision, 2)
           && matches(duplicate, Param::digitalDelaySync, 0) && matches(duplicate, Param::digitalDelayTime, 725)
           && matches(duplicate, Param::digitalDelayDamping, 4500) && !processor.effectEnabled(duplicate),
           "Daymark recall lost independent timing, high cut, or bypass");
}
} // namespace cyfrin::test
