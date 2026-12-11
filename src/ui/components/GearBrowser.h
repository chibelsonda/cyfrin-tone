#pragma once

#include "core/graph/SignalRouting.h"
#include "ui/components/GearTile.h"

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
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(Slot)> onSelect;

private:
    enum class Filter { all, amps, pedals };
    void setFilter(Filter filter);
    void refreshCards();
    void revealSelection();

    std::array<std::unique_ptr<GearTile>, slotCount> tiles;
    juce::Component cards;
    juce::Viewport scroller;
    std::array<juce::TextButton, 3> tabs { juce::TextButton { "All" }, juce::TextButton { "Amps" },
                                          juce::TextButton { "Pedals" } };
    SlotMask included = studioEffects;
    Filter filter = Filter::all;
};
} // namespace cyfrin::ui
