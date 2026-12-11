#pragma once

#include "juce/ui/GearTile.h"

#include <array>
#include <functional>

namespace cyfrin::ui
{
class SignalChain final : public juce::Component
{
public:
    SignalChain();
    void setOrder(const Order& order);
    void setSelected(Effect effect);
    void setActive(Effect effect, bool active);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(Effect)> onSelect;

private:
    std::array<GearTile, 3> tiles { GearTile { ember, GearTile::Style::chain },
                                   GearTile { vesper, GearTile::Style::chain },
                                   GearTile { foundry, GearTile::Style::chain } };
    juce::Rectangle<int> input, output;
    Order activeOrder = serialOrder;
};
} // namespace cyfrin::ui
