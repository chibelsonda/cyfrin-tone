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

std::unique_ptr<juce::XmlElement> read(const juce::MemoryBlock& state)
{
    return juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
}
} // namespace

void branchMixerRecall(Processor& processor)
{
    expect(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::phaseInverter),
           "Could not prepare a version 104 mixer test rig");
    processor.splitRoutingBefore(Slot::amp);
    const auto chain = processor.routingState().chain;
    expect(chain.parallel.active(), "Could not split the mixer test rig");
    const auto latency = processor.getLatencySamples();
    const auto change = [&](Param id, float value)
    {
        auto* control = processor.automation().getParameter(parameters[index(id)].id);
        expect(control != nullptr, "Branch mixer did not expose a host automation parameter");
        control->setValueNotifyingHost(control->convertTo0to1(value));
    };
    const auto has = [&](Param id, float value)
    {
        const auto* control = processor.automation().getParameter(parameters[index(id)].id);
        return control != nullptr && std::abs(control->convertFrom0to1(control->getValue()) - value) < 0.025f;
    };
    change(Param::branchBlend, 32.0f);
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto old = read(previous);
    expect(old && old->getIntAttribute("version") == 104, "A legacy blend-only rig no longer saves as version 104");

    change(Param::branchALevel, -9.5f);
    change(Param::branchAPan, -35.0f);
    change(Param::branchAMute, 1.0f);
    change(Param::branchBLevel, 3.7f);
    change(Param::branchBPan, 42.0f);
    expect(processor.getLatencySamples() == latency && has(Param::branchBLevel, 3.7f) && has(Param::branchBMute, 0.0f),
           "Branch controls changed latency or shared settings across the strips");

    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    auto current = read(saved);
    expect(current && current->getIntAttribute("version") == 105, "Branch mixer did not use the new rig version");
    expect(processor.importState(previous.getData(), static_cast<int>(previous.getSize())) && processor.routingState().chain == chain
           && has(Param::branchBlend, 32.0f) && has(Param::branchALevel, 0.0f) && has(Param::branchAPan, 0.0f)
           && has(Param::branchAMute, 0.0f) && has(Param::branchBLevel, 0.0f) && has(Param::branchBPan, 0.0f),
           "Version 104 recall changed the route or retained newer mixer settings");

    expect(processor.importState(saved.getData(), static_cast<int>(saved.getSize())) && processor.routingState().chain == chain
           && has(Param::branchBlend, 32.0f) && has(Param::branchALevel, -9.5f) && has(Param::branchAPan, -35.0f)
           && has(Param::branchAMute, 1.0f) && has(Param::branchBLevel, 3.7f) && has(Param::branchBPan, 42.0f)
           && has(Param::branchBMute, 0.0f), "Version 105 did not recall both mixer strips and the existing blend");

    current->setAttribute("version", 104);
    juce::MemoryBlock wrongVersion;
    juce::AudioProcessor::copyXmlToBinary(*current, wrongVersion);
    expect(!processor.importState(wrongVersion.getData(), static_cast<int>(wrongVersion.getSize())),
           "A version 104 preset accepted branch mixer controls");
}
} // namespace cyfrin::test
