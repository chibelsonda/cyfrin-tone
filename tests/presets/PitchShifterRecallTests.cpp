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

void pitchShifterRecall(Processor& processor)
{
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::octaver),
           "Could not create a version 93 rig before inserting Switchback");
    const auto previousChain = processor.routingState().chain;
    const auto latency = processor.getLatencySamples();
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto earlierXml = juce::AudioProcessor::getXmlFromBinary(previous.getData(), static_cast<int>(previous.getSize()));
    expect(earlierXml && earlierXml->getIntAttribute("version") == 93, "Rootline rigs no longer use version 93");

    constexpr auto primary = Slot::pitchShifter, copy = Slot::pitchShifter2;
    expect(processor.insertEffect(primary) && processor.duplicateEffect(primary)
           && processor.getLatencySamples() == latency, "Could not add both Switchback slots at the existing latency");
    const auto control = [&](Slot slot, Param param) -> juce::RangedAudioParameter&
    {
        auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, param));
        expect(parameter != nullptr, "Switchback did not publish both copies of its controls");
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
    set(primary, Param::pitchShiftSemitones, -5);
    set(primary, Param::pitchShiftFine, 37);
    set(copy, Param::pitchShiftSemitones, 12);
    set(copy, Param::pitchShiftMix, 72);
    processor.setEffectEnabled(copy, false);

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    expect(xml && xml->getIntAttribute("version") == 94 && xml->getStringAttribute("modules").endsWith(":53248"),
           "Switchback did not save both slots alongside Rootline");
    expect(processor.importEffectPreset(copy, processor.exportEffectPreset(primary))
           && matches(copy, Param::pitchShiftSemitones, -5) && matches(copy, Param::pitchShiftFine, 37)
           && !processor.effectEnabled(copy), "Switchback effect preset transfer lost the shift or changed bypass");
    expect(!processor.importEffectPreset(copy,
           "CyfrinEffect 1\npitch_shifter\npitch_shift_semitones=2.5\npitch_shift_fine=0\npitch_shift_mix=50\n"),
           "Switchback accepted a fractional semitone knob position in an effect preset");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain, "Version 93 recall did not preserve Rootline routing");
    expect(processor.importState(current.getData(), static_cast<int>(current.getSize()))
           && processor.routingState().chain == chain && processor.getLatencySamples() == latency
           && matches(primary, Param::pitchShiftSemitones, -5) && matches(primary, Param::pitchShiftFine, 37)
           && matches(copy, Param::pitchShiftSemitones, 12) && matches(copy, Param::pitchShiftMix, 72)
           && !processor.effectEnabled(copy), "Switchback recall lost independent shift, fine tuning, or bypass");
}
} // namespace cyfrin::test
