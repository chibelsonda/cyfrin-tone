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
    void setAnalysisVisible(bool spectrumVisible, bool oscilloscopeVisible);
    void resized() override;
    void paint(juce::Graphics& graphics) override;
    std::function<void()> onSpectrumToggle, onOscilloscopeToggle;

private:
    StudioControl input, output;
    juce::Slider cleanBlend { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::TextButton protection { "Protection on" };
    juce::TextButton spectrum { "Spectrum" }, oscilloscope { "Scope" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> blendLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> protectionLink;
    juce::Rectangle<int> inputMeter, outputMeter, blendTitle, latency;
    MeterReading levels;
    int displayedLatency = static_cast<int>(Engine::latency);
};
} // namespace cyfrin::ui
