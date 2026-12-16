#include "apps/standalone/AudioSettingsView.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <utility>

namespace cyfrin
{
/// Build the tabbed hardware settings panel around the shared standalone device manager.
AudioSettingsView::AudioSettingsView(juce::AudioDeviceManager& manager, juce::Value& muted, InputNoiseMeasurement& noise,
                                     InputGainCalibration& calibration, AudioPeakHold& peaks, AudioLoopbackMeasurement& loopback,
                                     std::function<juce::AudioProcessor*()> processor,
                                     int maxInputs, int maxOutputs, bool showMuteInput)
    : selector(manager, 0, maxInputs, 0, maxOutputs, true,
               processor() != nullptr && processor()->producesMidi(), false, false),
      status(manager, muted, noise, calibration, peaks, loopback, std::move(processor))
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
    levels.setViewedComponent(&status, false);
    levels.setScrollBarsShown(true, false);
    levels.setTitle("Signal levels and input calibration");
    const auto colour = ui::panel;
    tabs.setTabBarDepth(30);
    tabs.addTab("Devices", colour, &devices, false);
    tabs.addTab("Levels", colour, &levels, false);
    tabs.addTab("Diagnostics", colour, &status.diagnosticsPage(), false);
    addAndMakeVisible(tabs);

    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForPoint(juce::Desktop::getMousePosition());
    const auto height = display != nullptr ? std::clamp(display->userArea.getHeight() - 56, 320, 560) : 560;
    setSize(600, height);
}

/// Draw the settings surface and its divider beneath the mute control.
void AudioSettingsView::paint(juce::Graphics& graphics)
{
    ui::drawPanel(graphics, getLocalBounds());
    if (muteInput.isVisible())
        ui::drawDivider(graphics, 16.0f, static_cast<float>(getWidth() - 16), static_cast<float>(tabs.getY() - 5));
}

/// Align the tabs and keep their device and level lists vertically scrollable.
void AudioSettingsView::resized()
{
    auto area = getLocalBounds().reduced(16, 12);
    if (muteInput.isVisible())
    {
        muteInput.setBounds(area.removeFromTop(28));
        area.removeFromTop(10);
    }
    tabs.setBounds(area);
    selector.setSize(std::max(0, devices.getWidth() - devices.getScrollBarThickness()), selector.getHeight());
    const auto levelsHeight = std::max(levels.getHeight(), AudioDeviceStatus::levelsHeight);
    const auto scrollWidth = levelsHeight > levels.getHeight() ? levels.getScrollBarThickness() : 0;
    status.setSize(std::max(0, levels.getWidth() - scrollWidth), levelsHeight);
}
} // namespace cyfrin
