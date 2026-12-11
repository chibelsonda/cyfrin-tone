#pragma once

#include "juce/ui/GearTile.h"

#include <array>
#include <functional>

namespace cyfrin::ui
{
class GearBrowser final : public juce::Component
{
public:
    GearBrowser();
    void setSelected(Effect effect);
    void setActive(Effect effect, bool active);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(Effect)> onSelect;

private:
    enum class Filter { all, amps, pedals };
    void setFilter(Filter filter);

    GearTile ampTile { vesper, GearTile::Style::browser };
    GearTile pedalTile { ember, GearTile::Style::browser };
    std::array<juce::TextButton, 3> tabs { juce::TextButton { "All" }, juce::TextButton { "Amps" },
                                          juce::TextButton { "Pedals" } };
};
} // namespace cyfrin::ui
