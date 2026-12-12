#pragma once

#include "core/audio/Engine.h"
#include "ui/controls/StudioControl.h"

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class MonitorView final : public juce::Component
{
public:
    explicit MonitorView(Processor& owner);
    void refresh(MeterReading measured, int latencySamples);
    void resized() override;
    void paint(juce::Graphics& graphics) override;

private:
    StudioControl input, output;
    juce::TextButton protection { "Protection on" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> protectionLink;
    juce::Rectangle<int> inputMeter, outputMeter, latency;
    MeterReading levels;
    int displayedLatency = static_cast<int>(Engine::latency);
};
} // namespace cyfrin::ui
