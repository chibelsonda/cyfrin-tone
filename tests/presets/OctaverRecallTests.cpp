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

void octaverRecall(Processor& processor)
{
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::toneStackEq),
           "Could not create a version 92 rig before inserting Rootline");
    const auto previousChain = processor.routingState().chain;
    const auto latency = processor.getLatencySamples();
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto earlierXml = juce::AudioProcessor::getXmlFromBinary(previous.getData(), static_cast<int>(previous.getSize()));
    expect(earlierXml && earlierXml->getIntAttribute("version") == 92, "Crestline rigs no longer use version 92");

    constexpr auto primary = Slot::octaver, copy = Slot::octaver2;
    expect(processor.insertEffect(primary) && processor.duplicateEffect(primary)
           && processor.getLatencySamples() == latency, "Could not add both Rootline slots at the existing latency");
    const auto control = [&](Slot slot, Param param) -> juce::RangedAudioParameter&
    {
        auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, param));
        expect(parameter != nullptr, "Rootline did not publish both copies of its controls");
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
    set(primary, Param::octaverDry, 80);
    set(primary, Param::octaverOctave, 70);
    set(copy, Param::octaverSub, 45);
    set(copy, Param::octaverTone, 22);
    processor.setEffectEnabled(copy, false);

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    expect(xml && xml->getIntAttribute("version") == 93 && xml->getStringAttribute("modules").endsWith(":13312"),
           "Rootline did not save both slots alongside Crestline");
    expect(processor.importEffectPreset(copy, processor.exportEffectPreset(primary))
           && matches(copy, Param::octaverDry, 80) && matches(copy, Param::octaverOctave, 70)
           && !processor.effectEnabled(copy), "Rootline effect preset transfer lost the blend or changed bypass");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain, "Version 92 recall did not preserve Crestline routing");
    expect(processor.importState(current.getData(), static_cast<int>(current.getSize()))
           && processor.routingState().chain == chain && processor.getLatencySamples() == latency
           && matches(primary, Param::octaverDry, 80) && matches(primary, Param::octaverOctave, 70)
           && matches(copy, Param::octaverSub, 45) && matches(copy, Param::octaverTone, 22)
           && !processor.effectEnabled(copy), "Rootline recall lost independent levels, tone, or bypass");
}
} // namespace cyfrin::test
