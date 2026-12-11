#pragma once

#include "core/Engine.h"
#include "juce/ui/StudioKnob.h"

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class MonitorView final : public juce::Component
{
public:
    explicit MonitorView(Processor& owner);
    void refresh(MeterReading measured);
    void resized() override;
    void paint(juce::Graphics& graphics) override;

private:
    Knob input, output;
    juce::TextButton protection { "Protection on" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> protectionLink;
    juce::Rectangle<int> inputMeter, outputMeter, latency;
    MeterReading levels;
};
} // namespace cyfrin::ui
