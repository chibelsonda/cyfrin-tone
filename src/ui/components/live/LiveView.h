#pragma once

#include "core/graph/SignalRouting.h"
#include "ui/components/live/LiveScenesPanel.h"
#include "ui/components/live/LiveSetlistControls.h"
#include "ui/components/tuner/TunerView.h"
#include "ui/controls/AbyControls.h"
#include "ui/controls/MidiSwitchMenu.h"

#include <memory>
#include <optional>
#include <vector>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class LivePerformanceButton;

/// Performance workspace that combines preset navigation, scene recall, and assigned footswitches.
class LiveView final : public juce::Component, private juce::Timer
{
public:
    /// Bind standalone presets, scenes, and MIDI actions to the workspace controls.
    explicit LiveView(Processor& processor);
    /// End the Live MIDI session before destroying the action consumer.
    ~LiveView() override;

    /// Reload the visible controls from the current routing and preset selection.
    void refresh(const RackChain& chain);
    /// Start or stop Live action delivery as the user enters or leaves the workspace.
    void visibilityChanged() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    struct PresetButton
    {
        int program;
        juce::String title, description;
        std::unique_ptr<LivePerformanceButton> button;
    };

    struct Footswitch
    {
        Slot slot;
        std::unique_ptr<LivePerformanceButton> button;
    };

    void rebuildPresets();
    void loadPresets();
    void appendPreset(int program, juce::String title, juce::String description);
    void refreshPresets();
    void layoutPresets();
    void revealPreset(const juce::Component& item);
    /// Recreate the live switch controls for the current rig.
    void rebuildFootswitches(const RackChain& chain);
    void recallPreset(int program);
    void recallSetlistPreset(int position);
    /// Move through the active list in the requested direction.
    void stepPreset(int direction);
    /// Resolve the neighboring entry in the factory and MIDI list, which wraps at its ends.
    std::optional<int> adjacentProgram(int direction) const;
    /// Request one preset of lookahead and describe the navigation and MIDI controls.
    void refreshNavigationButtons(bool canGoBack, bool canGoForward, std::optional<PresetReference> upcoming);
    /// Enable and poll the Live MIDI session while the workspace is visible.
    void updateMidiSession();
    /// Apply queued MIDI actions in arrival order, limiting message-thread work per tick.
    void timerCallback() override;
    void layoutLists();
    /// Offer transition and preset navigation MIDI settings from the performance toolbar.
    void showSettings();

    Processor& processor;
    TunerView tuner;
    AbyControls aby;
    LiveSetlistControls setlists;
    LiveScenesPanel scenes;
    juce::Label presetName, currentCue, tempo, notice, nextAssets;
    MidiMenuButton previous { "Previous", IconButton::Icon::chevronLeft }, next { "Next", IconButton::Icon::chevronRight };
    juce::TextButton tap { "Tap tempo" };
    IconButton tunerButton { "Tuner", IconButton::Icon::tuner }, mute { "Mute output", IconButton::Icon::speaker };
    IconButton settings { "Live settings", IconButton::Icon::settings };
    juce::Component presetList, switchGrid;
    juce::Viewport presetScroll, switchScroll;
    std::vector<PresetButton> presets;
    std::vector<Footswitch> footswitches;
    std::optional<RackChain> displayedChain;
    juce::Rectangle<int> header, presetPanel, switchPanel;
    int selectedProgram = -1;
    int setlistPosition = -1;
    bool presetsLoaded = false;
    juce::String setlistNotice;
};
} // namespace cyfrin::ui
