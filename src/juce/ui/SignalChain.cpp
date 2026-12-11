#include "juce/ui/SignalChain.h"

#include "juce/ui/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
namespace
{
void drawEndpoint(Graphics& graphics, Rectangle<int> bounds, const char* name)
{
    const auto shape = bounds.toFloat().reduced(0.5f);
    graphics.setColour(raised);
    graphics.fillRoundedRectangle(shape, 4.0f);
    graphics.setColour(border);
    graphics.drawRoundedRectangle(shape, 4.0f, 1.0f);
    drawText(graphics, name, bounds, 11, secondary, juce::Justification::centred);
}
} // namespace

SignalChain::SignalChain()
{
    for (auto& tile : tiles)
    {
        const auto effect = tile.effect();
        tile.onClick = [this, effect] { if (onSelect) onSelect(effect); };
        addAndMakeVisible(tile);
    }
}

void SignalChain::setOrder(const Order& order)
{
    if (activeOrder != order)
    {
        activeOrder = order;
        resized();
    }
}

void SignalChain::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    drawText(graphics, "Signal chain", getLocalBounds().reduced(12, 5).removeFromTop(14),
             10.0f, secondary, juce::Justification::centredLeft, true);
    graphics.setColour(accent.withAlpha(0.6f));
    const auto y = static_cast<float>(input.getCentreY());
    graphics.drawHorizontalLine(static_cast<int>(y), static_cast<float>(input.getRight()),
                                static_cast<float>(output.getX()));
    drawEndpoint(graphics, input, "Input");
    drawEndpoint(graphics, output, "Output");
}

void SignalChain::resized()
{
    auto lane = getLocalBounds().reduced(11, 7);
    lane.removeFromTop(15);
    input = lane.removeFromLeft(44).withSizeKeepingCentre(44, 30);
    output = lane.removeFromRight(44).withSizeKeepingCentre(44, 30);
    const auto slotWidth = lane.getWidth() / static_cast<int>(tiles.size());
    const auto tileWidth = std::clamp(slotWidth - 10, 0, 94);
    for (const auto effect : activeOrder)
    {
        const auto tile = std::find_if(tiles.begin(), tiles.end(),
                                       [effect](const auto& item) { return item.effect() == effect; });
        if (tile != tiles.end())
            tile->setBounds(lane.removeFromLeft(slotWidth).withSizeKeepingCentre(tileWidth, lane.getHeight()));
    }
}


void SignalChain::setSelected(Effect effect)
{
    for (auto& tile : tiles)
        tile.setToggleState(effect == tile.effect(), juce::dontSendNotification);
}

void SignalChain::setActive(Effect effect, bool active)
{
    for (auto& tile : tiles)
        if (effect == tile.effect())
            tile.setActive(active);
}
} // namespace cyfrin::ui
