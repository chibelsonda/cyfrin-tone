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
    /// Reserve board height for the chosen workspace mode and available editor space.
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
        /// Lane labels open the corresponding mixer and branch actions.
        void mouseDown(const juce::MouseEvent& event) override;

    private:
        SignalChain& chain;
    };

    class ChainViewport final : public juce::Viewport
    {
    public:
        explicit ChainViewport(SignalChain& parent) : chain(parent) {}
        /// Keep the fixed jacks aligned with the scrolling graph midline.
        void visibleAreaChanged(const juce::Rectangle<int>&) override
        {
            if (chain.activeChain.graph.active())
            {
                const auto y = chain.lane.getY() + chain.laneContent.getHeight() / 2
                             + juce::roundToInt(GearTile::chainArtworkCentreOffset) - getViewPositionY();
                chain.input.setCentre(chain.input.getCentreX(), y);
                chain.output.setCentre(chain.output.getCentreX(), y);
            }
            chain.repaint();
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

    /// Cached lane connections in content coordinates, also used for drag hit testing.
    struct PathBounds
    {
        juce::Rectangle<int> bounds, label;
        int startY = 0, rowY = 0;
        unsigned group = 0;
    };
    /// Lay out nested lanes in two passes so siblings share a merge coordinate.
    void layoutPaths();
    /// Draw cables from the validated playback order and current lane bounds.
    void paintPaths(juce::Graphics& graphics);
    /// Present insert, template and workspace actions for the selected slot.
    void routingMenu();
    /// Present structural and mixer actions for a stable path ID.
    void pathMenu(unsigned port);
    /// Build asset choices for an additional amp and cabinet pair on the JUCE message thread.
    void rigMenu(juce::PopupMenu& menu, unsigned rig);
    /// Keep the platform picker alive until its async completion or editor destruction.
    std::unique_ptr<juce::FileChooser> rigPicker;
    /// Open continuous gain, pan, send, return and group controls for one path.
    void pathMixer(unsigned port);
    /// Resolve a screen point to the innermost expanded destination.
    int portAt(juce::Point<int> point) const;
    /// Commit a control-side graph change and report a rejected connection.
    bool apply(const PathGraph& graph);
    /// Move or copy installed equipment or place a browser model at a cable destination.
    void dropGear(const SourceDetails& details, const GearTile& source, GearTile* target);
    /// One horizontal span, with the owning path ID selecting its highlight colour.
    struct Cable { int x1, x2, y; unsigned port; };
    std::vector<Cable> cables;
    std::array<std::unique_ptr<GearTile>, 4> circuitTiles;
    std::array<PathBounds, PathGraph::maxPaths> pathBounds {};
    int dropPort = -1, zoom = 100, panelPercent = 36;
    bool fit = true, expanded = false;
    unsigned selectedPort = 0;
    Processor& processor;
    std::array<std::unique_ptr<GearTile>, slotCount> tiles;
    std::vector<GearTile*> orderedTiles;
    LaneContent laneContent { *this };
    ChainViewport scroller { *this };
    juce::TextButton add { "Add effect" };
    juce::TextButton parallel { "Split" };
    juce::TextButton mixer { "Mixer" };
    std::unique_ptr<BranchMixerView> mixerPanel;
    std::unique_ptr<juce::Component> pathPanel;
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
