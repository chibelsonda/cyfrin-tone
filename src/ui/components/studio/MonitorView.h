#pragma once

#include "core/audio/Engine.h"
#include "ui/controls/IconButton.h"
#include "ui/controls/StudioControl.h"

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
/// Studio footer showing input and output levels, gain controls, standalone status, and analysis shortcuts.
class MonitorView final : public juce::Component
{
public:
    static constexpr int height = 42; // Logical pixels before the editor's display scale.

    /// Bind the two named gain knobs and monitor controls to the processor.
    explicit MonitorView(Processor& owner);
    /// Read the latest processor telemetry and update the monitor controls.
    void refresh(MeterReading measured, int latencySamples);
    void setAnalysisVisible(bool spectrumVisible, bool oscilloscopeVisible, bool toneMatchVisible);
    void setTunerVisible(bool visible);
    int tunerCentreX() const noexcept { return getX() + tuner.getBounds().getCentreX(); }
    void setUiScale(int percentage);
    /// Update the visible standalone input status and its related action.
    void setInputStatus(bool available, bool muted);
    /// Fit the endpoint meters and stacked center readouts within the footer's compact height.
    void resized() override;
    void paint(juce::Graphics& graphics) override;
    std::function<void()> onSpectrumToggle, onOscilloscopeToggle, onTunerToggle, onToneMatchToggle;
    std::function<void()> onAudioSettings;
    std::function<void(juce::Component&)> onUiScaleMenu;

private:
    StudioControl input, output;
    juce::TextButton inputStatus;
    juce::Slider cleanBlend { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::TextButton protection { "Protection on" };
    IconButton spectrum { "Spectrum", IconButton::Icon::spectrum }, oscilloscope { "Scope", IconButton::Icon::scope },
               tuner { "Tuner", IconButton::Icon::tuner };
    juce::TextButton toneMatch { "Tone Match" };
    juce::TextButton uiScale { "UI 100%" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> blendLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> protectionLink;
    juce::Rectangle<int> inputMeter, outputMeter, blendTitle, latency;
    MeterReading levels;
    int displayedLatency = static_cast<int>(Engine::latency);
};
} // namespace cyfrin::ui
