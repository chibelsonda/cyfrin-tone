#pragma once

#include "core/graph/SignalRouting.h"
#include "ui/components/GearTile.h"
#include "ui/hardware/StudioDevices.h"

#include <array>
#include <functional>
#include <memory>

namespace cyfrin::ui
{
class GearBrowser final : public juce::Component
{
public:
    GearBrowser();
    void setIncluded(SlotMask mask);
    void setSelected(Slot slot);
    void setActive(Slot slot, bool active);
    void setAmpModel(Slot slot, AmpModel model);
    void setAmpTarget(AmpModel model, bool installed, bool active);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(Slot)> onSelect;
    std::function<void(AmpModel)> onAmpSelect;

private:
    enum class Filter { all, amps, pedals };
    void setFilter(Filter filter);
    void refreshCards();
    void revealSelection();

    std::array<std::unique_ptr<GearTile>, slotCount> tiles;
    std::array<std::unique_ptr<GearTile>, ampModelNames.size()> ampTiles;
    std::array<juce::Label, deviceCategoryNames.size()> sectionLabels;
    juce::Component cards;
    juce::Viewport scroller;
    std::array<juce::TextButton, 3> tabs { juce::TextButton { "All" }, juce::TextButton { "Amps" },
                                          juce::TextButton { "Pedals" } };
    juce::ComboBox pedalTypes;
    SlotMask included = studioEffects;
    Filter filter = Filter::all;
};
} // namespace cyfrin::ui
