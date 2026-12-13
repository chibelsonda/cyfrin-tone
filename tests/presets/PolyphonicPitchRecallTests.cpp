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

void polyphonicPitchRecall(Processor& processor)
{
    constexpr auto first = Slot::polyphonicPitch, second = Slot::polyphonicPitch2;
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::expressionPitch),
           "Could not create the pre-Chordline rig");
    const auto baseline = processor.getLatencySamples();
    const auto additional = static_cast<int>(PolyphonicPitch::latencyFor(processor.displaySampleRate()));
    const auto previousChain = processor.routingState().chain;
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto version = [](const juce::MemoryBlock& state)
    {
        const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
        return xml ? xml->getIntAttribute("version") : 0;
    };
    expect(version(previous) == 97, "Switchyard rigs no longer retain their previous state format");
    expect(processor.insertEffect(first) && processor.getLatencySamples() == baseline + additional
           && processor.duplicateEffect(first) && processor.getLatencySamples() == baseline + 2 * additional,
           "Chordline insertion or duplication did not report its complete delay");

    const auto parameter = [&](Slot slot, Param id)
    {
        return processor.automation().getParameter(Processor::parameterId(slot, id));
    };
    const auto set = [&](Slot slot, Param id, float value)
    {
        auto* control = parameter(slot, id);
        expect(control != nullptr, "Missing Chordline host parameter");
        control->setValueNotifyingHost(control->convertTo0to1(value));
    };
    const auto has = [&](Slot slot, Param id, float value)
    {
        const auto* control = parameter(slot, id);
        return control != nullptr && std::abs(control->convertFrom0to1(control->getValue()) - value) < 0.05f;
    };
    set(first, Param::polyPitchShift, -5);
    set(second, Param::polyPitchShift, 7);
    set(second, Param::polyPitchMix, 61);
    processor.setEffectEnabled(second, false);
    expect(processor.getLatencySamples() == baseline + 2 * additional, "Footswitch bypass changed the DAW latency");

    const auto savedChain = processor.routingState().chain;
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    expect(version(saved) == 98, "Chordline did not retain its new state version");
    expect(processor.importEffectPreset(second, processor.exportEffectPreset(first))
           && has(second, Param::polyPitchShift, -5) && !processor.effectEnabled(second),
           "Chordline effect presets did not transfer controls independently of pedal bypass");
    expect(!processor.importEffectPreset(second, "CyfrinEffect 1\npolyphonic_pitch\npoly_pitch_shift=2.5\npoly_pitch_mix=80\n"),
           "Chordline accepted a fractional semitone in an effect preset");
    processor.removeEffect(second);
    expect(!processor.routingState().chain.contains(second) && processor.getLatencySamples() == baseline + additional,
           "Chordline removal did not release its delay");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain && processor.getLatencySamples() == baseline,
           "Earlier rigs gained a Chordline slot or delay after recall");
    expect(processor.importState(saved.getData(), static_cast<int>(saved.getSize()))
           && processor.routingState().chain == savedChain && processor.getLatencySamples() == baseline + 2 * additional
           && has(first, Param::polyPitchShift, -5) && has(second, Param::polyPitchShift, 7)
           && has(second, Param::polyPitchMix, 61) && !processor.effectEnabled(second),
           "Chordline recall lost independent settings, bypass, routing, or delay");
}
} // namespace cyfrin::test
