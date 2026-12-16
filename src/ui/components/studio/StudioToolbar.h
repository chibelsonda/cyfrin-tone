#pragma once

#include "ui/controls/IconButton.h"
#include "ui/controls/MidiSwitchMenu.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

namespace cyfrin
{
class Processor;
class MidiSwitches;
}

namespace cyfrin::ui
{
/// Studio workspace navigation, preset selection, global bypass, and standalone settings.
class StudioToolbar final : public juce::Component
{
public:
    static constexpr int height = 44;

    explicit StudioToolbar(Processor& processor);
    ~StudioToolbar() override;

    int selectedPreset() const;
    /// Show the loaded preset's display name without recalling another preset.
    void setPresetName(const juce::String& name);
    void setStudioReturnVisible(bool visible);
    void setPresetsPanelVisible(bool visible);
    /// Reflect Gear dock visibility in the right-sidebar button and its accessible label.
    void setGearPanelVisible(bool visible);
    /// Reflect the shared Recorder's visibility, capture, and lead-in state in the navigation button.
    void setRecorderState(bool visible, bool recording, juce::StringRef leadIn, bool previewingDI = false);
    void setPracticeState(bool visible, bool playing);
    void setLooperState(bool visible, bool running);
    void setLiveState(bool visible, bool muted);
    /// Update navigation state and controls from the current Studio context.
    void refresh();

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(int)> onPresetSelect, onPresetStep;
    std::function<void()> onReturnToStudio;
    std::function<void()> onPresetsPanelToggle, onGearPanelToggle;
    std::function<void()> onRecorderToggle, onPracticeToggle, onLooperToggle, onLiveToggle;
    std::function<void(juce::Component&)> onWindowSettings;

private:
    juce::ComboBox preset;
    IconButton previous { "Previous preset", IconButton::Icon::chevronLeft }, next { "Next preset", IconButton::Icon::chevronRight };
    juce::Rectangle<int> presetFrame;
    juce::TextButton returnToStudio { "Back to Studio" };
    IconButton presetsPanel { "Presets panel", IconButton::Icon::panelLeft };
    IconButton gearPanel { "Gear panel", IconButton::Icon::panelRight };
    IconButton settings { "Settings", IconButton::Icon::settings };
    juce::TextButton recorder { "Recorder" }, practice { "Practice" };
    MidiMenuButton bypass { "Bypass" };
    juce::TextButton looper { "Looper" }, live { "Live" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassLink;
    MidiSwitches* midiSwitches = nullptr;
    bool rigIsLearning = false;
};
} // namespace cyfrin::ui
