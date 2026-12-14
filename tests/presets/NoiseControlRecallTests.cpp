#include "apps/plugin/Processor.h"
#include "features/presets/NoiseControlPresets.h"

#include <numbers>
#include <stdexcept>

namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}
}

void runNoiseControlRecallTests()
{
    using namespace cyfrin;
    auto processor = std::make_unique<Processor>();
    const auto reference = noiseControlPresets();
    expect(reference.size() == 13, "Noise control factory rigs are incomplete");
    const auto catalog = studioPresets();
    for (const auto& preset : reference)
    {
        const auto entry = std::ranges::find_if(catalog, [&](const Preset& item)
        {
            return std::string_view(item.id) == preset.id;
        });
        expect(entry != catalog.end() && processor->selectFactoryPreset(static_cast<std::size_t>(entry - catalog.begin()))
            && processor->routingState().chain == presetRack(preset), "Noise control factory rig recall lost its rack");
    }

    const auto studio = std::ranges::find_if(catalog, [](const Preset& item)
    {
        return std::string_view(item.id) == "noise-studio-precision";
    });
    expect(processor->selectFactoryPreset(static_cast<std::size_t>(studio - catalog.begin())), "Could not load Precision Gate");
    processor->removeEffect(Slot::amp);
    processor->removeEffect(Slot::cabinet);
    expect(processor->duplicateEffect(Slot::studioGate), "Could not duplicate Precision Gate");
    auto parameter = [&](Slot slot, Param id) -> juce::RangedAudioParameter&
    {
        auto* result = processor->automation().getParameter(Processor::parameterId(slot, id));
        expect(result != nullptr, "A gate host parameter is missing");
        return *result;
    };
    auto set = [&](Slot slot, Param id, float value)
    {
        auto& control = parameter(slot, id);
        control.setValueNotifyingHost(control.convertTo0to1(value));
    };
    set(Slot::studioGate, Param::studioGateThreshold, -30);
    set(Slot::studioGate2, Param::studioGateThreshold, -66);
    set(Slot::studioGate, Param::studioGateSource, static_cast<float>(GateKeySource::external));
    set(Slot::studioGate, Param::studioGateLookahead, 1);
    set(Slot::studioGate, Param::studioGateDetector, 0);
    set(Slot::studioGate, Param::studioGateRelease, 15);
    processor->setEffectEnabled(Slot::studioGate2, false);

    auto layout = processor->getBusesLayout();
    expect(layout.inputBuses.size() == 2, "Native plugin did not declare the optional sidechain input");
    layout.inputBuses.set(1, juce::AudioChannelSet::mono());
    expect(processor->setBusesLayout(layout), "Native plugin did not accept a mono sidechain");
    processor->prepareToPlay(48000, 256);
    expect(processor->getLatencySamples() == static_cast<int>(Engine::latency) + 144,
           "Native plugin did not report the engaged gate's 3 ms lookahead");

    juce::MemoryBlock saved;
    processor->getStateInformation(saved);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    expect(xml && xml->getIntAttribute("version") == 108, "Noise control rig serialized with the wrong version");
    expect(processor->selectFactoryPreset(0) && processor->importState(saved.getData(), static_cast<int>(saved.getSize())),
           "Noise control rig did not restore through the native processor");
    const auto& threshold = parameter(Slot::studioGate2, Param::studioGateThreshold);
    expect(std::abs(threshold.convertFrom0to1(threshold.getValue()) + 66.0f) < 0.01f
        && !processor->effectEnabled(Slot::studioGate2), "The second gate lost its own settings or bypass state");

    const auto play = [&](float key)
    {
        juce::AudioBuffer<float> block(2, 256);
        juce::MidiBuffer midi;
        for (int i = 0; i < 75; ++i)
        {
            for (int frame = 0; frame < block.getNumSamples(); ++frame)
            {
                block.setSample(0, frame, 0.005f);
                const auto pitch = 2.0f * std::numbers::pi_v<float> * 220.0f / 48000.0f;
                block.setSample(1, frame, key * std::sin(pitch * static_cast<float>(i * block.getNumSamples() + frame)));
            }
            processor->processBlock(block, midi);
        }
        // The sidechain shares the channel-2 buffer with the right output for mono-in/stereo-out.
        expect(std::abs(block.getSample(0, 200) - block.getSample(1, 200)) < 1.0e-6f,
               "An external sidechain leaked into the audible right channel");
        return block.getSample(0, 200);
    };
    expect(play(0.15f) > 0.002f && play(0.0f) < 0.0002f,
           "The host sidechain did not independently open and close the gate");
    expect(processor->gateReadings(Slot::studioGate).keyAvailable, "An enabled host sidechain reported unavailable");
    processor->releaseResources();
}
