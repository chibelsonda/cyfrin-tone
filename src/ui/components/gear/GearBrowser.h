#pragma once

#include "core/graph/SignalRouting.h"
#include "ui/components/gear/GearTile.h"
#include "ui/controls/IconButton.h"
#include "ui/hardware/StudioDevices.h"

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace cyfrin::ui
{
/// Filters catalog and installed gear. Selection requests go through Studio to the processor.
class GearBrowser final : public juce::Component, public juce::DragAndDropContainer
{
public:
    /// Available list and tile presentations of the catalog.
    enum class View { list, tiles };

    GearBrowser();
    /// Change the catalog presentation between list and tiles.
    void setView(View choice);
    /// Refresh membership markers from the installed slot mask.
    void setIncluded(SlotMask mask);
    /// Show the catalog selection associated with the current editor slot.
    void setSelected(Slot slot);
    /// Update the bypass feedback for the given slot.
    void setActive(Slot slot, bool active);
    void setAmpModel(Slot slot, AmpModel model, bool custom = false);
    /// Mark the catalog model corresponding to the current amp target and show its installed and bypass states.
    void setAmpTarget(AmpModel model, bool installed, bool active);
    void setCabinetModel(Slot slot, CabinetModel model, bool custom);
    /// Mark the catalog model corresponding to the current cabinet target and show its installed and bypass states.
    void setCabinetTarget(CabinetModel model, bool installed, bool active);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(Slot)> onSelect;
    std::function<void(AmpModel)> onAmpSelect;
    std::function<void(CabinetModel)> onCabinetSelect;
    std::function<void(View)> onViewChange;

private:
    /// Catalog category shown by the four filter buttons.
    enum class Filter { all, amps, pedals, cabinets };
    /// Select the catalog category, reset the scroll position, and refresh visible cards.
    void setFilter(Filter filter);
    void setCustomAsset(Slot slot, bool custom);
    /// Update card presentation for the catalog and current rack state.
    void refreshCards();
    /// Scroll the current selection into the visible region if available.
    void revealSelection();

    std::array<std::unique_ptr<GearTile>, slotCount> tiles;
    std::array<std::unique_ptr<GearTile>, ampModelNames.size()> ampTiles;
    std::array<std::unique_ptr<GearTile>, cabinetModels.size()> cabinetTiles;
    std::array<std::vector<GearTile*>, deviceCategoryNames.size()> tilesByCategory;
    std::array<juce::Label, deviceCategoryNames.size()> sectionLabels;
    juce::Component cards;
    juce::Viewport scroller;
    IconButton listView { "List", IconButton::Icon::listView };
    IconButton tilesView { "Tiles", IconButton::Icon::tileView };
    std::array<IconButton, 4> tabs { IconButton { "All", IconButton::Icon::allGear },
                                     IconButton { "Amps", IconButton::Icon::ampHead },
                                     IconButton { "Pedals", IconButton::Icon::stompbox },
                                     IconButton { "Cabs", IconButton::Icon::speakerCabinet } };
    juce::TextEditor search;
    juce::TextButton clearSearch { "Clear" };
    juce::Label noResults;
    juce::ComboBox pedalTypes;
    SlotMask included = studioEffects;
    SlotMask customAssets;
    Filter filter = Filter::all;
    View view = View::list;
};
} // namespace cyfrin::ui
