#include "apps/standalone/AudioSettingsView.h"

#include <algorithm>
#include <utility>

namespace cyfrin
{
AudioSettingsView::AudioSettingsView(juce::AudioDeviceManager& manager, juce::Value& muted, InputNoiseMeasurement& noise,
                                     AudioPeakHold& peaks, AudioLoopbackMeasurement& loopback,
                                     std::function<juce::AudioProcessor*()> processor,
                                     int maxInputs, int maxOutputs, bool showMuteInput)
    : selector(manager, 0, maxInputs, 0, maxOutputs, true,
               processor() != nullptr && processor()->producesMidi(), false, false),
      status(manager, muted, noise, peaks, loopback, std::move(processor))
{
    setOpaque(true);
    muteInput.setTooltip("Mute the interface input to prevent feedback. App playback has a separate mute in Levels.");
    muteInput.getToggleStateValue().referTo(muted);
    addAndMakeVisible(muteInput);
    muteInput.setVisible(showMuteInput);
    muteInput.setEnabled(muteUnavailableInput(manager, muted));
    status.onInputAvailability = [this](bool available) { muteInput.setEnabled(available); };

    devices.setViewedComponent(&selector, false);
    devices.setScrollBarsShown(true, false);
    devices.setTitle("Audio and MIDI devices");
    selector.setTitle("Audio device and channel selection");
    const auto colour = findColour(juce::ResizableWindow::backgroundColourId);
    tabs.setTabBarDepth(32);
    tabs.addTab("Devices", colour, &devices, false);
    tabs.addTab("Levels", colour, &status, false);
    tabs.addTab("Diagnostics", colour, &status.diagnosticsPage(), false);
    addAndMakeVisible(tabs);

    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForPoint(juce::Desktop::getMousePosition());
    const auto height = display != nullptr ? std::clamp(display->userArea.getHeight() - 56, 320, 560) : 560;
    setSize(540, height);
}

void AudioSettingsView::paint(juce::Graphics& graphics)
{
    graphics.fillAll(findColour(juce::ResizableWindow::backgroundColourId));
}

void AudioSettingsView::resized()
{
    auto area = getLocalBounds().reduced(12, 8);
    if (muteInput.isVisible())
    {
        muteInput.setBounds(area.removeFromTop(28));
        area.removeFromTop(6);
    }
    tabs.setBounds(area);
    selector.setSize(std::max(0, devices.getWidth() - devices.getScrollBarThickness()), selector.getHeight());
}
} // namespace cyfrin
