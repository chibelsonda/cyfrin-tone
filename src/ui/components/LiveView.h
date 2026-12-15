#pragma once

#include "core/graph/SignalRouting.h"
#include "ui/components/LiveScenesPanel.h"
#include "ui/components/LiveSetlistControls.h"
#include "ui/components/TunerView.h"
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
    explicit LiveView(Processor& processor);
    ~LiveView() override;

    /// Reload the visible controls from the current routing and preset selection.
    void refresh(const RackChain& chain);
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
    void refreshNavigationButtons(bool canGoBack, bool canGoForward);
    /// Consume pending live navigation commands on the message thread.
    void updateMidiNavigation();
    void timerCallback() override;
    void layoutLists();

    Processor& processor;
    TunerView tuner;
    AbyControls aby;
    LiveSetlistControls setlists;
    LiveScenesPanel scenes;
    juce::Label presetName, currentCue, tempo, notice;
    MidiMenuButton previous { "Previous" }, next { "Next" };
    juce::TextButton tap { "Tap tempo" };
    juce::TextButton tunerButton { "Tuner" }, mute { "Mute output" };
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
