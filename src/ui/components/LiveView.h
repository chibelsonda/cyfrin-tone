#pragma once

#include "core/graph/SignalRouting.h"
#include "ui/components/TunerView.h"
#include "ui/controls/AbyControls.h"

#include <memory>
#include <optional>
#include <vector>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class LiveView final : public juce::Component
{
public:
    explicit LiveView(Processor& processor);
    ~LiveView() override;

    void refresh(const RackChain& chain);
    void visibilityChanged() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    class PerformanceButton;
    struct PresetButton;
    struct Footswitch;

    void rebuildPresets();
    void rebuildFootswitches(const RackChain& chain);
    void recallPreset(int program);
    void stepPreset(int direction);
    void layoutLists();

    Processor& processor;
    TunerView tuner;
    AbyControls aby;
    juce::Label presetName, tempo, notice;
    juce::TextButton previous { "Previous" }, next { "Next" }, tap { "Tap tempo" };
    juce::TextButton tunerButton { "Tuner" }, mute { "Mute output" };
    juce::Component presetList, switchGrid;
    juce::Viewport presetScroll, switchScroll;
    std::vector<PresetButton> presets;
    std::vector<Footswitch> footswitches;
    std::optional<RackChain> displayedChain;
    juce::Rectangle<int> header, presetPanel, switchPanel;
    int selectedProgram = -1;
};
} // namespace cyfrin::ui
