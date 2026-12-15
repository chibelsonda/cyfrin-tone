#pragma once

#include "apps/standalone/AudioDeviceStatus.h"

namespace cyfrin
{
/// Hosts JUCE device selection, input mute, monitoring, and diagnostic views for the same device manager.
class AudioSettingsView final : public juce::Component
{
public:
    AudioSettingsView(juce::AudioDeviceManager& manager, juce::Value& muted, InputNoiseMeasurement& noise,
                      InputGainCalibration& calibration, AudioPeakHold& peaks, AudioLoopbackMeasurement& loopback,
                      std::function<juce::AudioProcessor*()> processor,
                      int maxInputs, int maxOutputs, bool showMuteInput);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    juce::AudioDeviceSelectorComponent selector;
    juce::Viewport devices;
    AudioDeviceStatus status;
    juce::Viewport levels;
    juce::ToggleButton muteInput { "Mute audio input" };
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
};
} // namespace cyfrin
