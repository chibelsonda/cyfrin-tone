#pragma once

#include "core/graph/SignalRouting.h"
#include "ui/components/GearTile.h"
#include "ui/hardware/StudioDevices.h"

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace cyfrin::ui
{
class GearBrowser final : public juce::Component
{
public:
    enum class View { list, tiles };

    GearBrowser();
    void setView(View choice);
    void setIncluded(SlotMask mask);
    void setSelected(Slot slot);
    void setActive(Slot slot, bool active);
    void setAmpModel(Slot slot, AmpModel model, bool custom = false);
    void setAmpTarget(AmpModel model, bool installed, bool active);
    void setCabinetModel(Slot slot, CabinetModel model, bool custom);
    void setCabinetTarget(CabinetModel model, bool installed, bool active);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(Slot)> onSelect;
    std::function<void(AmpModel)> onAmpSelect;
    std::function<void(CabinetModel)> onCabinetSelect;
    std::function<void(View)> onViewChange;

private:
    enum class Filter { all, amps, pedals, cabinets };
    void setFilter(Filter filter);
    void setCustomAsset(Slot slot, bool custom);
    void refreshCards();
    void revealSelection();

    std::array<std::unique_ptr<GearTile>, slotCount> tiles;
    std::array<std::unique_ptr<GearTile>, ampModelNames.size()> ampTiles;
    std::array<std::unique_ptr<GearTile>, cabinetModels.size()> cabinetTiles;
    std::array<std::vector<GearTile*>, deviceCategoryNames.size()> tilesByCategory;
    std::array<juce::Label, deviceCategoryNames.size()> sectionLabels;
    juce::Component cards;
    juce::Viewport scroller;
    juce::TextButton listView { "List" }, tilesView { "Tiles" };
    std::array<juce::TextButton, 4> tabs { juce::TextButton { "All" }, juce::TextButton { "Amps" },
                                          juce::TextButton { "Pedals" }, juce::TextButton { "Cabs" } };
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
