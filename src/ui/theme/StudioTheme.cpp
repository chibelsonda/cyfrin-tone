#include "ui/theme/StudioTheme.h"

#include <BinaryData.h>

#include <algorithm>
#include <cmath>

namespace cyfrin::ui
{
namespace
{
struct StudioTypeface
{
    String family, mediumStyle;
};

StudioTypeface findStudioTypeface()
{
    const auto families = juce::Font::findAllTypefaceNames();
    for (const auto* family : { "Roboto", "Helvetica Neue", "Segoe UI", "Noto Sans", "Liberation Sans" })
    {
        if (!families.contains(family, true))
            continue;
        const auto styles = juce::Font::findAllTypefaceStyles(family);
        return { family, styles.contains("Medium", true) ? "Medium" : "Regular" };
    }
    return { juce::Font::getDefaultSansSerifFontName(), "Regular" };
}
} // namespace

juce::Font font(float height, bool emphasized)
{
    static const auto typeface = findStudioTypeface();
    return juce::Font(juce::FontOptions(typeface.family, emphasized ? typeface.mediumStyle : "Regular", height));
}

void drawText(Graphics& graphics, String content, Rectangle<int> bounds, float size,
              Colour colour, int justification, bool emphasized)
{
    graphics.setColour(colour);
    graphics.setFont(font(size, emphasized));
    graphics.drawFittedText(content, bounds, justification, 1);
}

juce::Image hardwareImage(const char* id)
{
    int size = 0;
    const auto* data = BinaryData::getNamedResource(id, size);
    if (data != nullptr)
        return juce::ImageCache::getFromMemory(data, size);
    return {};
}

void drawPanel(Graphics& graphics, Rectangle<int> bounds)
{
    graphics.setColour(panel);
    graphics.fillRoundedRectangle(bounds.toFloat(), 8.0f);
    graphics.setColour(border);
    graphics.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 8.0f, 1.0f);
}

void drawChrome(Graphics& graphics, Rectangle<int> bounds)
{
    graphics.setGradientFill(juce::ColourGradient(raised, bounds.getTopLeft().toFloat(),
                                                 panel, bounds.getBottomLeft().toFloat(), false));
    graphics.fillRect(bounds);
}

StudioLook::StudioLook() : knob(hardwareImage("knob_png")), wahTreadle(hardwareImage("wah_treadle_png"))
{
    setColour(juce::TextButton::buttonColourId, raised);
    setColour(juce::TextButton::buttonOnColourId, amberDark);
    setColour(juce::TextButton::textColourOffId, foreground);
    setColour(juce::TextButton::textColourOnId, accent);
    setColour(juce::ComboBox::backgroundColourId, raised);
    setColour(juce::ComboBox::outlineColourId, border);
    setColour(juce::ComboBox::textColourId, foreground);
    setColour(juce::ComboBox::arrowColourId, secondary);
    setColour(juce::PopupMenu::backgroundColourId, panel);
    setColour(juce::PopupMenu::textColourId, foreground);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, amberDark);
    setColour(juce::PopupMenu::highlightedTextColourId, accent);
    setColour(juce::ScrollBar::thumbColourId, copperEdge.brighter(0.27f));
    setColour(juce::ScrollBar::trackColourId, recessed);
    setColour(juce::TextEditor::backgroundColourId, background);
    setColour(juce::TextEditor::textColourId, foreground);
    setColour(juce::TextEditor::outlineColourId, border);
    setColour(juce::TextEditor::focusedOutlineColourId, accent);
    setColour(juce::Slider::textBoxTextColourId, foreground);
    setColour(juce::Slider::textBoxBackgroundColourId, background);
    setColour(juce::Slider::textBoxOutlineColourId, border);
    setColour(juce::AlertWindow::backgroundColourId, panel);
    setColour(juce::AlertWindow::textColourId, foreground);
    setColour(juce::AlertWindow::outlineColourId, border);
}

void StudioLook::drawButtonBackground(Graphics& graphics, juce::Button& button, const Colour& colour,
                          bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const auto base = down ? colour.brighter(0.13f) : highlighted ? colour.brighter(0.08f) : colour;
    graphics.setColour(base);
    graphics.fillRoundedRectangle(bounds, 5.0f);
    graphics.setColour(button.hasKeyboardFocus(true) ? accent : border);
    graphics.drawRoundedRectangle(bounds, 5.0f, 1.0f);
}

juce::Font StudioLook::getTextButtonFont(juce::TextButton&, int height) { return font(height < 23 ? 11.0f : 13.0f); }
juce::Font StudioLook::getComboBoxFont(juce::ComboBox&) { return font(14.0f); }
juce::Font StudioLook::getPopupMenuFont() { return font(14.0f); }

juce::Label* StudioLook::createSliderTextBox(juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox(slider);
    label->setFont(font(13.0f));
    return label;
}

int StudioLook::getSliderThumbRadius(juce::Slider& slider)
{
    return static_cast<bool>(slider.getProperties()["panelFader"])
        ? panelFaderHalfHeight(static_cast<float>(slider.getWidth())) : LookAndFeel_V4::getSliderThumbRadius(slider);
}

void StudioLook::drawLinearSlider(Graphics& graphics, int x, int y, int width, int height, float position,
                                   float minimum, float maximum, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (!static_cast<bool>(slider.getProperties()["panelFader"]))
    {
        LookAndFeel_V4::drawLinearSlider(graphics, x, y, width, height, position, minimum, maximum, style, slider);
        return;
    }

    const auto capWidth = static_cast<float>(width) * 0.78f;
    const auto capHeight = static_cast<float>(2 * panelFaderHalfHeight(static_cast<float>(width)));
    const auto cap = Rectangle<float>(capWidth, capHeight).withCentre({ static_cast<float>(x) + static_cast<float>(width) * 0.5f, position });
    graphics.setColour(juce::Colours::black.withAlpha(0.45f));
    graphics.fillRoundedRectangle(cap.translated(0.0f, 1.0f), 2.0f);
    graphics.setGradientFill(juce::ColourGradient(Colour(0xff69676a), cap.getTopLeft(), Colour(0xff222124),
                                                  cap.getBottomLeft(), false));
    graphics.fillRoundedRectangle(cap, 2.0f);
    graphics.setColour(slider.hasKeyboardFocus(true) ? accent : Colour(0xff807b77));
    graphics.drawRoundedRectangle(cap.reduced(0.35f), 1.7f, 0.7f);
    graphics.setColour(foreground.withAlpha(0.82f));
    graphics.fillRect(cap.withSizeKeepingCentre(capWidth * 0.66f, std::max(1.0f, capHeight * 0.12f)));
}

void StudioLook::drawRotarySlider(Graphics& graphics, int x, int y, int width, int height, float position,
                      float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = Rectangle<int>(x, y, width, height).toFloat();
    const auto centre = area.getCentre();
    if (static_cast<bool>(slider.getProperties()["panelTreadle"]) && wahTreadle.isValid())
    {
        const auto tilt = 2.0f * position - 1.0f;
        const auto depth = area.getHeight();
        const auto pedal = area.reduced(0.0f, 0.06f * depth * std::abs(tilt))
                               .translated(0.0f, 0.05f * depth * tilt);
        graphics.drawImage(wahTreadle, pedal, juce::RectanglePlacement::stretchToFit);
        auto face = juce::Path();
        face.addRoundedRectangle(pedal.reduced(pedal.getWidth() * 0.039f, depth * 0.024f), 5.0f);
        const juce::Graphics::ScopedSaveState saved(graphics);
        graphics.reduceClipRegion(face);
        const auto shade = juce::Colours::black.withAlpha(0.28f * std::abs(tilt));
        const auto near = tilt > 0 ? pedal.getBottomLeft() : pedal.getTopLeft();
        const auto far = tilt > 0 ? pedal.getTopLeft() : pedal.getBottomLeft();
        graphics.setGradientFill(juce::ColourGradient(shade, far, shade.withAlpha(0.0f), near, false));
        graphics.fillPath(face);
        if (slider.hasKeyboardFocus(true))
        {
            graphics.setColour(accent);
            graphics.strokePath(face, juce::PathStrokeType(1.5f));
        }
        return;
    }
    const auto mounted = static_cast<bool>(slider.getProperties()["mounted"]);
    const auto radius = std::max(3.0f, juce::jmin(static_cast<float>(width), static_cast<float>(height))
                                              * (mounted ? 0.49f : 0.46f));
    const auto angle = juce::jmap(position, startAngle, endAngle);
    const auto colour = slider.isEnabled() ? accent : muted;
    const auto alpha = slider.isEnabled() ? 1.0f : 0.5f;

    if (!mounted || slider.hasKeyboardFocus(true))
    {
        juce::Path track;
        track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
        const juce::PathStrokeType stroke(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        graphics.setColour(border);
        graphics.strokePath(track, stroke);
        juce::Path value;
        value.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
        graphics.setColour(colour);
        graphics.strokePath(value, stroke);
    }

    const auto scale = mounted ? 1.99f : 1.64f;
    const auto knobBounds = Rectangle<float>(radius * scale, radius * scale).withCentre(centre);
    if (knob.isValid())
    {
        graphics.setOpacity(alpha);
        graphics.drawImage(knob, knobBounds);
        graphics.setOpacity(1);
    }
    else
    {
        graphics.setGradientFill(juce::ColourGradient(raised.brighter(0.4f), knobBounds.getTopLeft(),
            background, knobBounds.getBottomRight(), false));
        graphics.fillEllipse(knobBounds);
        graphics.setColour(border);
        graphics.drawEllipse(knobBounds, 1.0f);
    }
    juce::Path pointer;
    pointer.addRoundedRectangle(-0.9f, -radius * 0.64f, 1.8f, radius * 0.30f, 0.9f);
    graphics.setColour(foreground.withAlpha(alpha));
    graphics.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
}
} // namespace cyfrin::ui
