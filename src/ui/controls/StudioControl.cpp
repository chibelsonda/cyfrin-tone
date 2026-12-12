#include "ui/controls/StudioControl.h"

#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
StudioControl::StudioControl(const Parameter& parameter, Style style, const String& treadleSprite)
{
    title.setText(parameter.name, juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centred);
    title.setFont(font(12));
    title.setColour(juce::Label::textColourId, secondary);
    slider.setTitle(parameter.name);
    slider.setTooltip(String(parameter.name) + " · Drag, scroll, use arrow keys, or type a value. Double-click to reset.");
    const auto fader = style == Style::fader;
    slider.getProperties().set("panelFader", fader);
    if (style == Style::treadle)
    {
        slider.getProperties().set("panelTreadle", treadleSprite);
        slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        slider.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
        slider.setWantsKeyboardFocus(true);
        slider.setMouseDragSensitivity(145);
    }
    else
    {
        slider.setSliderStyle(fader ? juce::Slider::LinearVertical : juce::Slider::RotaryHorizontalVerticalDrag);
        const auto span = parameter.maximum - parameter.minimum;
        if (!fader && parameter.step > 0 && span > 0 && span <= 3 * parameter.step)
            slider.setMouseDragSensitivity(juce::roundToInt(32 * span / parameter.step));
    }
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 20);
    slider.setDoubleClickReturnValue(true, parameter.initial);
}

void StudioControl::place(Rectangle<int> area)
{
    setMounted(false);
    title.setBounds(area.removeFromTop(20));
    slider.setBounds(area.reduced(2, 1));
}

void StudioControl::mount(Rectangle<int> area, bool enabled)
{
    setMounted(true);
    title.setVisible(false);
    slider.setVisible(true);
    slider.setAlpha(enabled ? 1.0f : 0.48f);
    slider.setBounds(area);
}

void StudioControl::setMounted(bool mounted)
{
    if (static_cast<bool>(slider.getProperties()["mounted"]) == mounted)
        return;
    slider.getProperties().set("mounted", mounted);
    slider.setTextBoxStyle(mounted ? juce::Slider::NoTextBox : juce::Slider::TextBoxBelow, false, 68, 20);
    if (!mounted)
        slider.setAlpha(1.0f);
}

void StudioControl::show(bool visible)
{
    title.setVisible(visible);
    slider.setVisible(visible);
}
} // namespace cyfrin::ui
