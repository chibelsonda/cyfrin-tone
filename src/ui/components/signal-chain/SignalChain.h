#pragma once

#include "core/graph/SignalRouting.h"
#include "ui/components/gear/GearTile.h"
#include "ui/controls/AbyControls.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class BranchMixerView;

/**
 * @brief Displays and edits the published rack on the message thread.
 *
 * Drag and menu actions use slot IDs. The processor validates edits and
 * publishes the new route, while this component rebuilds its visual lanes
 * from the control-side state.
 */
class SignalChain final : public juce::Component,
                          public juce::DragAndDropContainer,
                          public juce::DragAndDropTarget
{
public:
    explicit SignalChain(Processor& owner);
    ~SignalChain() override;
    /// Reconcile the visible signal chain with the processor's current route.
    void refresh();
    void setSelected(Slot slot);
    void setActive(Slot slot, bool active);
    void setAmpModel(Slot slot, AmpModel model);
    void setCabinetModel(Slot slot, CabinetModel model, bool custom);
    void paint(juce::Graphics& graphics) override;
    void paintOverChildren(juce::Graphics& graphics) override;
    void resized() override;
    void visibilityChanged() override;
    int preferredHeight(int workspaceHeight) const noexcept;

    std::function<void(Slot)> onSelect;
    std::function<void(Slot, bool forSave)> onEffectPresetFile;
    std::function<void()> onLayoutChange;

private:
    class LaneContent final : public juce::Component
    {
    public:
        explicit LaneContent(SignalChain& parent) : chain(parent) {}
        void paint(juce::Graphics& graphics) override { chain.paintLane(graphics); }

    private:
        SignalChain& chain;
    };

    class ChainViewport final : public juce::Viewport
    {
    public:
        explicit ChainViewport(SignalChain& parent) : chain(parent) {}
        void visibleAreaChanged(const juce::Rectangle<int>&) override
        {
            chain.repaint(chain.input);
            chain.repaint(chain.output);
        }

    private:
        SignalChain& chain;
    };

    enum class CatalogAction { append, insertBefore, insertAfter, replace };
    bool isInterestedInDragSource(const SourceDetails& details) override;
    /// Preview where a dragged device would land in the rack or parallel lane.
    void itemDragMove(const SourceDetails& details) override;
    void itemDragExit(const SourceDetails& details) override;
    /// Translate a drag target into a named rack edit.
    void itemDropped(const SourceDetails& details) override;
    GearTile* tileAt(juce::Point<int> point) const;
    std::optional<ChainSection> emptyBranchAt(juce::Point<int> point) const;
    GearTile* adjacentTile(Slot source, int delta) const;
    void highlight(GearTile* tile, std::optional<ChainSection> section = {});
    void move(Slot source, Slot target);
    juce::PopupMenu effectMenu(CatalogAction action, Slot anchor = Slot::count);
    juce::PopupMenu settingsMenu(Slot slot);
    void showActions(GearTile& tile);
    void revealSelection();
    void showMixer();
    /// Draw the route through a lane and connect its visible devices.
    void paintLane(juce::Graphics& graphics);
    /// Position the gear tiles for the current serial or split layout.
    void layoutTiles(int width, int height);
    juce::Rectangle<int> emptyBranchBounds(ChainSection section) const;

    Processor& processor;
    std::array<std::unique_ptr<GearTile>, slotCount> tiles;
    std::vector<GearTile*> orderedTiles;
    LaneContent laneContent { *this };
    ChainViewport scroller { *this };
    juce::TextButton add { "Add effect" };
    juce::TextButton parallel { "Split" };
    juce::TextButton mixer { "Mixer" };
    std::unique_ptr<BranchMixerView> mixerPanel;
    std::unique_ptr<juce::CallOutBox> mixerPopup;
    juce::TextButton undo { "Undo" }, redo { "Redo" };
    AbyControls aby;
    juce::Slider blend { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::AudioProcessorValueTreeState::SliderAttachment blendAttachment;
    juce::Rectangle<int> input, output, lane;
    int splitX = 0, joinX = 0;
    GearTile* dropTarget = nullptr;
    std::optional<ChainSection> dropBranch;
    RackChain activeChain;
};
} // namespace cyfrin::ui
