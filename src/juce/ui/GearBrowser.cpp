#include "juce/ui/GearBrowser.h"

#include "juce/ui/StudioTheme.h"

namespace cyfrin::ui
{
GearBrowser::GearBrowser()
{
    ampTile.onClick = [this] { if (onSelect) onSelect(Effect::amp); };
    pedalTile.onClick = [this] { if (onSelect) onSelect(Effect::drive); };
    for (std::size_t i = 0; i < tabs.size(); ++i)
    {
        auto& tab = tabs[i];
        tab.setTitle("Show " + tab.getButtonText().toLowerCase() + " gear");
        tab.setRadioGroupId(1);
        tab.onClick = [this, i] { setFilter(static_cast<Filter>(i)); };
        addAndMakeVisible(tab);
    }
    addAndMakeVisible(ampTile);
    addAndMakeVisible(pedalTile);
    setFilter(Filter::all);
}

void GearBrowser::setFilter(Filter filter)
{
    tabs[static_cast<std::size_t>(filter)].setToggleState(true, juce::dontSendNotification);
    ampTile.setVisible(filter != Filter::pedals);
    pedalTile.setVisible(filter != Filter::amps);
    resized();
}

void GearBrowser::setSelected(Effect effect)
{
    ampTile.setToggleState(effect == Effect::amp, juce::dontSendNotification);
    pedalTile.setToggleState(effect == Effect::drive, juce::dontSendNotification);
}

void GearBrowser::setActive(Effect effect, bool active)
{
    (effect == Effect::amp ? ampTile : pedalTile).setActive(active);
}

void GearBrowser::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    auto header = getLocalBounds().reduced(12, 8).removeFromTop(30);
    drawText(graphics, "Gear", header, 19, foreground,
             juce::Justification::centredLeft, true);
}

void GearBrowser::resized()
{
    auto area = getLocalBounds().reduced(8, 8);
    area.removeFromTop(35);
    auto filters = area.removeFromTop(28);
    constexpr int gap = 4;
    for (std::size_t i = 0; i < tabs.size(); ++i)
    {
        const auto remaining = static_cast<int>(tabs.size() - i);
        tabs[i].setBounds(filters.removeFromLeft((filters.getWidth() - (remaining - 1) * gap) / remaining));
        filters.removeFromLeft(gap);
    }

    area.removeFromTop(9);
    for (auto* tile : { &ampTile, &pedalTile })
    {
        if (tile->isVisible())
        {
            tile->setBounds(area.removeFromTop(78));
            area.removeFromTop(6);
        }
    }
}
} // namespace cyfrin::ui
