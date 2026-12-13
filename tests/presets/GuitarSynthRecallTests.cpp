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

void guitarSynthRecall(Processor& processor)
{
    constexpr auto first = Slot::guitarSynth, second = Slot::guitarSynth2;
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::feedbackSimulator),
           "Could not prepare a Howlback rig before adding Wireform");
    const auto baseline = processor.getLatencySamples();
    const auto previousChain = processor.routingState().chain;
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    expect(version(previous) == 101, "A Howlback rig no longer saves as version 101");
    expect(processor.insertEffect(first) && processor.routingState().chain.visiblePosition(first) == 0,
           "Wireform did not default to the start of the signal chain");
    expect(processor.duplicateEffect(first) && processor.getLatencySamples() == baseline,
           "Duplicating Wireform changed the rack latency or failed");

    const auto parameter = [&](Slot slot, Param id)
    {
        return processor.automation().getParameter(Processor::parameterId(slot, id));
    };
    const auto set = [&](Slot slot, Param id, float value)
    {
        auto* control = parameter(slot, id);
        expect(control != nullptr, "Wireform did not expose an automation parameter");
        control->setValueNotifyingHost(control->convertTo0to1(value));
    };
    const auto has = [&](Slot slot, Param id, float value)
    {
        const auto* control = parameter(slot, id);
        return control != nullptr && std::abs(control->convertFrom0to1(control->getValue()) - value) < 0.05f;
    };
    const auto* wave = dynamic_cast<const juce::AudioParameterChoice*>(parameter(first, Param::guitarSynthWave));
    expect(wave != nullptr && wave->choices == juce::StringArray { "Sine", "Saw", "Pulse" },
           "Wireform did not expose all three waveforms to the host");
    set(first, Param::guitarSynthWave, 2);
    set(first, Param::guitarSynthCutoff, 860);
    set(first, Param::guitarSynthAttack, 92);
    set(first, Param::guitarSynthMix, 75);
    set(second, Param::guitarSynthWave, 0);
    processor.triggerEffectFootswitch(second);
    expect(processor.effectEnabled(first) && !processor.effectEnabled(second), "Wireform footswitch changed the wrong slot");

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    expect(version(saved) == 102, "Wireform did not use the new rig version");
    expect(processor.importEffectPreset(second, processor.exportEffectPreset(first))
           && has(second, Param::guitarSynthWave, 2) && has(second, Param::guitarSynthCutoff, 860)
           && has(second, Param::guitarSynthAttack, 92) && has(second, Param::guitarSynthMix, 75)
           && !processor.effectEnabled(second), "Wireform effect preset transfer lost a control or changed bypass");
    expect(!processor.importEffectPreset(second, "CyfrinEffect 1\nguitar_synth\nguitar_synth_wave=0.5\n"
           "guitar_synth_cutoff=860\nguitar_synth_attack=92\nguitar_synth_mix=75\n"), "Wireform accepted a fractional waveform");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
           && processor.routingState().chain == previousChain && has(first, Param::guitarSynthWave, 1),
           "Version 101 recall did not preserve routing and default Wireform settings");
    expect(processor.importState(saved.getData(), static_cast<int>(saved.getSize()))
           && processor.routingState().chain == chain && processor.getLatencySamples() == baseline
           && has(first, Param::guitarSynthWave, 2) && has(first, Param::guitarSynthCutoff, 860)
           && has(first, Param::guitarSynthAttack, 92) && has(first, Param::guitarSynthMix, 75)
           && has(second, Param::guitarSynthWave, 0) && !processor.effectEnabled(second),
           "Version 102 recall lost independent Wireform settings or bypass");
}
} // namespace cyfrin::test
