#include "juce/ui/StudioKnob.h"

#include "juce/ui/StudioTheme.h"

namespace cyfrin::ui
{
Knob::Knob(const Parameter& parameter)
{
    title.setText(parameter.name, juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centred);
    title.setFont(font(12, true));
    title.setColour(juce::Label::textColourId, secondary);
    slider.setTitle(parameter.name);
    slider.setTooltip(String(parameter.name) + " · Drag, scroll, use arrow keys, or type a value. Double-click to reset.");
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 20);
    slider.setDoubleClickReturnValue(true, parameter.initial);
}

void Knob::place(Rectangle<int> area)
{
    setMounted(false);
    title.setBounds(area.removeFromTop(20));
    slider.setBounds(area.reduced(2, 1));
}

void Knob::mount(Rectangle<int> area, bool enabled)
{
    setMounted(true);
    title.setVisible(false);
    slider.setVisible(true);
    slider.setAlpha(enabled ? 1.0f : 0.48f);
    slider.setBounds(area);
}

void Knob::setMounted(bool mounted)
{
    if (static_cast<bool>(slider.getProperties()["mounted"]) == mounted)
        return;
    slider.getProperties().set("mounted", mounted);
    slider.setTextBoxStyle(mounted ? juce::Slider::NoTextBox : juce::Slider::TextBoxBelow, false, 68, 20);
    if (!mounted)
        slider.setAlpha(1.0f);
}

void Knob::show(bool visible)
{
    title.setVisible(visible);
    slider.setVisible(visible);
}
} // namespace cyfrin::ui
