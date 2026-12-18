#include "ui/theme/StudioTheme.h"
#include "ui/hardware/PedalHardwareDetails.h"

#include <BinaryData.h>
#include <CyfrinIconData.h>

#include <algorithm>
#include <array>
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

constexpr int tooltipPaddingX = 7;
constexpr int tooltipPaddingY = 3;

juce::TextLayout layoutTooltip(const String& text, Colour colour, int maxWidth)
{
    juce::AttributedString content;
    content.setWordWrap(juce::AttributedString::WordWrap::byChar);
    content.setJustification(juce::Justification::centred);
    content.append(text, font(13.0f), colour);
    juce::TextLayout layout;
    layout.createLayout(content, static_cast<float>(std::max(1, maxWidth)));
    return layout;
}
} // namespace

juce::Font font(float height, bool emphasized)
{
    static const auto typeface = findStudioTypeface();
    return juce::Font(juce::FontOptions(typeface.family, emphasized ? typeface.mediumStyle : "Regular", height));
}

void centreTextInput(juce::TextEditor& editor, int leftIndent, juce::Justification alignment)
{
    editor.setIndents(leftIndent, 0);
    editor.setJustification(alignment);
}

void centreEditableLabel(juce::Label& label)
{
    label.onEditorShow = [&label]
    {
        if (auto* editor = label.getCurrentTextEditor())
            centreTextInput(*editor, 4, label.getJustificationType());
    };
}

void drawText(Graphics& graphics, String content, Rectangle<int> bounds, float size,
              Colour colour, int justification, bool emphasized)
{
    graphics.setColour(colour);
    graphics.setFont(font(size, emphasized));
    graphics.drawFittedText(content, bounds, justification, 1);
}

const juce::Image& appIcon()
{
    using namespace CyfrinIconData;
    static const auto icon = juce::ImageCache::getFromMemory(cyfrin_tone_png, cyfrin_tone_pngSize)
                                 .rescaled(128, 128, Graphics::highResamplingQuality);
    return icon;
}

juce::Image hardwareImage(const char* id)
{
    int size = 0;
    const auto* data = BinaryData::getNamedResource(id, size);
    if (data != nullptr)
        return juce::ImageCache::getFromMemory(data, size);
    return {};
}

const juce::var& hardwareManifest()
{
    static const auto manifest = []
    {
        int bytes = 0;
        const auto* data = BinaryData::getNamedResource("manifest_json", bytes);
        return data != nullptr ? juce::JSON::parse(String::fromUTF8(data, bytes)) : juce::var{};
    }();
    return manifest;
}

juce::var hardwareManifestEntry(const String& id)
{
    const auto hardware = hardwareManifest().getProperty("hardware", {});
    if (const auto* entries = hardware.getArray())
        for (const auto& entry : *entries)
            if (entry.getProperty("id", {}).toString() == id)
                return entry;
    return {};
}

juce::Image assembledHardwareImage(const char* id)
{
    const auto file = hardwareManifestEntry(id).getProperty("image", String(id) + ".png").toString();
    return hardwareImage(file.replaceCharacter('.', '_').toRawUTF8());
}

juce::Image HardwareArtwork::forDisplay(const juce::Image& source, bool enabled)
{
    if (cachedSource != source)
    {
        cachedSource = source;
        bypassed = {};
    }
    if (enabled || !source.isValid())
        return source;

    if (!bypassed.isValid())
    {
        bypassed = source.getFormat() == juce::Image::ARGB ? source.createCopy() : source.convertedToFormat(juce::Image::ARGB);
        const juce::Image::BitmapData pixels(bypassed, juce::Image::BitmapData::readWrite);
        const auto dim = [](juce::uint8 channel) { return static_cast<juce::uint8>(juce::roundToInt(channel * 0.68f)); };
        for (int y = 0; y < pixels.height; ++y)
            for (int x = 0; x < pixels.width; ++x)
            {
                // Scale the premultiplied colour channels without changing their coverage of the scene.
                auto& pixel = *reinterpret_cast<juce::PixelARGB*>(pixels.getPixelPointer(x, y));
                pixel.setARGB(pixel.getAlpha(), dim(pixel.getRed()), dim(pixel.getGreen()), dim(pixel.getBlue()));
            }
    }
    return bypassed;
}

void drawPanel(Graphics& graphics, Rectangle<int> bounds)
{
    graphics.setColour(panel);
    graphics.fillRect(bounds);
}

void drawDivider(Graphics& graphics, float left, float right, float y)
{
    graphics.setColour(border);
    graphics.fillRect(left, y, std::max(0.0f, right - left), dividerThickness);
}

void drawVerticalDivider(Graphics& graphics, float x, float top, float bottom)
{
    graphics.setColour(border);
    graphics.fillRect(x, top, dividerThickness, std::max(0.0f, bottom - top));
}

void drawOutline(Graphics& graphics, Rectangle<float> bounds, float radius, Colour colour, float thickness)
{
    graphics.setColour(colour);
    graphics.drawRoundedRectangle(bounds.reduced(thickness * 0.5f), radius, thickness);
}

void drawChrome(Graphics& graphics, Rectangle<int> bounds, bool dividerAtTop)
{
    graphics.setColour(raised);
    graphics.fillRect(bounds);
    const auto strip = bounds.toFloat();
    drawDivider(graphics, strip.getX(), strip.getRight(), dividerAtTop ? strip.getY() : strip.getBottom() - dividerThickness);
}

void drawHardwareBackdrop(Graphics& graphics, Rectangle<float> bounds)
{
    graphics.setColour(stageBackdrop);
    graphics.fillRect(bounds);
    static const auto backdrop = hardwareImage("cabinet_floor_png");
    if (!backdrop.isValid())
        return;
    const Graphics::ScopedSaveState saved(graphics);
    graphics.reduceClipRegion(bounds.toNearestInt());
    graphics.drawImage(backdrop, bounds, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
}

/// Project the soft shadow away from the left-hand light, with short, denser
/// contact shadows at the feet. Flatten the gradients in the plane of the floor.
void drawHardwareShadow(Graphics& g, Rectangle<float> art, HardwareFootprint footprint)
{
    const auto base = art.getY() + art.getHeight() * footprint.base;
    const auto shade = [&](float x, float y, float width, float depth, float opacity)
    {
        const Graphics::ScopedSaveState state(g);
        g.addTransform(juce::AffineTransform::scale(width, depth).translated(art.getX() + x * art.getWidth(), base + y));
        juce::ColourGradient gradient(juce::Colours::black.withAlpha(opacity), 0.0f, 0.0f,
                                      juce::Colours::transparentBlack, 1.0f, 0.0f, true);
        gradient.addColour(0.56, juce::Colours::black.withAlpha(opacity * 0.82f));
        g.setGradientFill(gradient);
        g.fillRect(-1.0f, -1.0f, 2.0f, 2.0f);
    };
    const auto width = art.getWidth();
    const auto height = art.getHeight();
    shade(0.59f, -height * 0.062f, width * 0.66f, height * 0.115f, 0.57f);
    shade(0.50f, -height * 0.014f, width * 0.56f, height * 0.049f, 0.85f);
    for (const auto x : { footprint.leftFoot, footprint.rightFoot })
        shade(x, 0.0f, width * 0.093f, height * 0.017f, 0.95f);
}

void drawHardwareFocus(Graphics& graphics, Rectangle<float> bounds)
{
    const auto width = std::clamp(bounds.getWidth() * 0.28f, 3.0f, 12.0f);
    graphics.setColour(juce::Colours::white.withAlpha(0.68f));
    graphics.fillRoundedRectangle(bounds.getCentreX() - width * 0.5f, bounds.getBottom() - 1.8f, width, 1.2f, 0.6f);
}

juce::LookAndFeel& modalLook()
{
    static StudioLook look;
    return look;
}

/// Install the Studio palette for JUCE defaults and apply the shared control colors.
StudioLook::StudioLook()
    : LookAndFeel_V4(ColourScheme(background, panel, raised, border, foreground, accent, foreground, amberDark, foreground)),
      knob(hardwareImage("knob_png"))
{
    setColour(juce::TextButton::buttonColourId, raised);
    setColour(juce::TextButton::buttonOnColourId, amberDark);
    setColour(juce::TextButton::textColourOffId, foreground);
    setColour(juce::TextButton::textColourOnId, accent);
    setColour(juce::ComboBox::backgroundColourId, raised);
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
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::backgroundColourId, inactive);
    setColour(juce::Slider::trackColourId, copperEdge);
    setColour(juce::Slider::thumbColourId, accent);
    setColour(juce::AlertWindow::backgroundColourId, panel);
    setColour(juce::AlertWindow::textColourId, foreground);
    setColour(juce::AlertWindow::outlineColourId, border);
}

juce::AlertWindow* StudioLook::createAlertWindow(const String& title, const String& message, const String& button1,
                                               const String& button2, const String& button3, juce::MessageBoxIconType icon,
                                               int buttonCount, juce::Component* associatedComponent)
{
    auto* alert = new StudioAlertWindow(title, message, icon, associatedComponent);
    using Key = juce::KeyPress;
    if (buttonCount == 1)
    {
        alert->addButton(button1, 0, Key(Key::escapeKey), Key(Key::returnKey));
        return alert;
    }

    // Match JUCE's result IDs and shortcuts so existing alert callbacks keep their meaning.
    const std::array captions { button1, button2, button3 };
    const auto shortcutFor = [](const String& caption)
    {
        return caption.isNotEmpty() ? Key(static_cast<int>(juce::CharacterFunctions::toLowerCase(caption[0]))) : Key {};
    };
    const auto firstShortcut = shortcutFor(button1);
    const auto secondShortcut = shortcutFor(button2);
    const auto distinctSecond = secondShortcut != firstShortcut ? secondShortcut : Key {};
    for (int index = 0; index < std::min(buttonCount, 3); ++index)
    {
        const auto last = index + 1 == buttonCount;
        const auto result = last ? 0 : index + 1;
        const auto letter = index == 0 ? firstShortcut : index == 1 ? distinctSecond : Key {};
        const auto& caption = captions[static_cast<std::size_t>(index)];
        if (icon == juce::MessageBoxIconType::WarningIcon && index == 0)
        {
            alert->addDestructiveButton(caption, result, buttonCount == 2 ? Key(Key::returnKey) : letter);
            if (buttonCount == 2)
                alert->getButton(0)->addShortcut(letter);
        }
        else
        {
            alert->addButton(caption, result, last ? Key(Key::escapeKey) : buttonCount == 2 ? Key(Key::returnKey) : Key {},
                             letter);
        }
    }
    return alert;
}

/// Keep control faces flat, with a separate high-contrast keyboard focus outline.
void StudioLook::drawButtonBackground(Graphics& graphics, juce::Button& button, const Colour& colour,
                          bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat();
    if (colour.isTransparent())
    {
        if (highlighted || down)
        {
            graphics.setColour(foreground.withAlpha(down ? 0.11f : 0.065f));
            graphics.fillRoundedRectangle(bounds, controlRadius);
        }
    }
    else
    {
        const auto base = down ? colour.brighter(0.13f) : highlighted ? colour.brighter(0.08f) : colour;
        graphics.setColour(base);
        graphics.fillRoundedRectangle(bounds, controlRadius);
    }
    if (button.hasKeyboardFocus(true))
        drawOutline(graphics, bounds, controlRadius, accent, focusThickness);
}

void StudioLook::drawComboBox(Graphics& graphics, int width, int height, bool pressed,
                              int, int, int, int, juce::ComboBox& box)
{
    const Rectangle<float> bounds(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    const auto fill = box.findColour(juce::ComboBox::backgroundColourId);
    auto surface = pressed ? fill.brighter(0.12f) : fill;
    if (fill.isTransparent() && (pressed || box.isPopupActive()))
        surface = foreground.withAlpha(0.065f);
    graphics.setColour(surface);
    graphics.fillRoundedRectangle(bounds, controlRadius);
    const auto focused = box.hasKeyboardFocus(true) || box.isPopupActive();
    if (focused || box.isColourSpecified(juce::ComboBox::outlineColourId))
        drawOutline(graphics, bounds, controlRadius, focused ? accent : box.findColour(juce::ComboBox::outlineColourId),
                    focused ? focusThickness : dividerThickness);

    const auto x = bounds.getRight() - 20.0f;
    const auto y = bounds.getCentreY();
    juce::Path arrow;
    arrow.startNewSubPath(x - 6.0f, y - 2.0f);
    arrow.lineTo(x, y + 2.5f);
    arrow.lineTo(x + 6.0f, y - 2.0f);
    graphics.setColour(box.findColour(juce::ComboBox::arrowColourId).withMultipliedAlpha(box.isEnabled() ? 1.0f : 0.4f));
    graphics.strokePath(arrow, juce::PathStrokeType(1.35f));
}

void StudioLook::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    LookAndFeel_V4::positionComboBoxText(box, label);
    if (box.findColour(juce::ComboBox::arrowColourId).isTransparent())
        label.setBounds(box.getLocalBounds().reduced(8, 1));
}

void StudioLook::drawTextEditorOutline(Graphics& graphics, int width, int height, juce::TextEditor& editor)
{
    if (!editor.isEnabled())
        return;
    const auto focused = editor.hasKeyboardFocus(true) && !editor.isReadOnly();
    const Rectangle<float> bounds(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    drawOutline(graphics, bounds, 0.0f,
                editor.findColour(focused ? juce::TextEditor::focusedOutlineColourId : juce::TextEditor::outlineColourId),
                focused ? focusThickness : dividerThickness);
}

void StudioLook::drawPopupMenuBackground(Graphics& graphics, int width, int height)
{
    graphics.fillAll(findColour(juce::PopupMenu::backgroundColourId));
    drawOutline(graphics, { 0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height) }, 0.0f, border);
}

Rectangle<int> StudioLook::getTooltipBounds(const String& text, juce::Point<int> cursor, Rectangle<int> parentArea)
{
    const auto layout = layoutTooltip(text, foreground, std::min(400, parentArea.getWidth() - 2 * tooltipPaddingX));
    const auto width = static_cast<int>(std::ceil(layout.getWidth())) + 2 * tooltipPaddingX;
    const auto height = static_cast<int>(std::ceil(layout.getHeight())) + 2 * tooltipPaddingY;
    const auto x = cursor.x > parentArea.getCentreX() ? cursor.x - width - 12 : cursor.x + 24;
    const auto y = cursor.y > parentArea.getCentreY() ? cursor.y - height - 6 : cursor.y + 6;
    return Rectangle<int> { x, y, width, height }.constrainedWithin(parentArea);
}

void StudioLook::drawTooltip(Graphics& graphics, const String& text, int width, int height)
{
    const auto bounds = Rectangle<int> { width, height }.toFloat();
    graphics.setColour(findColour(juce::TooltipWindow::backgroundColourId));
    graphics.fillRoundedRectangle(bounds, panelRadius);
    drawOutline(graphics, bounds, panelRadius, findColour(juce::TooltipWindow::outlineColourId), 1.0f);
    layoutTooltip(text, findColour(juce::TooltipWindow::textColourId), width - 2 * tooltipPaddingX).draw(graphics, bounds);
}

void StudioLook::drawCallOutBoxBackground(juce::CallOutBox&, Graphics& graphics, const juce::Path& outline, juce::Image&)
{
    graphics.setColour(background);
    graphics.fillPath(outline);
    graphics.setColour(border);
    graphics.strokePath(outline, juce::PathStrokeType(dividerThickness));
}

juce::Font StudioLook::getTextButtonFont(juce::TextButton&, int height) { return font(height < 23 ? 11.0f : 13.0f); }
juce::Font StudioLook::getComboBoxFont(juce::ComboBox&) { return font(14.0f); }
juce::Font StudioLook::getPopupMenuFont() { return font(14.0f); }

juce::Label* StudioLook::createSliderTextBox(juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox(slider);
    label->setFont(font(13.0f));
    centreEditableLabel(*label);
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
    drawPedalFader(graphics, cap);
    if (slider.hasKeyboardFocus(true))
        drawHardwareFocus(graphics, cap);
}

void StudioLook::drawRotarySlider(Graphics& graphics, int x, int y, int width, int height, float position,
                      float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = Rectangle<int>(x, y, width, height).toFloat();
    const auto centre = area.getCentre();
    const auto sprite = slider.getProperties()["panelTreadle"].toString();
    if (const auto treadle = sprite.isNotEmpty() ? hardwareImage(sprite.toRawUTF8()) : juce::Image {}; treadle.isValid())
    {
        const auto tilt = 2.0f * position - 1.0f;
        const auto depth = area.getHeight();
        const auto pedal = area.reduced(0.0f, 0.06f * depth * std::abs(tilt))
                               .translated(0.0f, 0.05f * depth * tilt);
        graphics.drawImage(treadle, pedal, juce::RectanglePlacement::stretchToFit);
        auto face = juce::Path();
        face.addRoundedRectangle(pedal.reduced(pedal.getWidth() * 0.039f, depth * 0.024f), 5.0f);
        {
            const juce::Graphics::ScopedSaveState saved(graphics);
            graphics.reduceClipRegion(face);
            const auto shade = juce::Colours::black.withAlpha(0.28f * std::abs(tilt));
            const auto near = tilt > 0 ? pedal.getBottomLeft() : pedal.getTopLeft();
            const auto far = tilt > 0 ? pedal.getTopLeft() : pedal.getBottomLeft();
            graphics.setGradientFill(juce::ColourGradient(shade, far, shade.withAlpha(0.0f), near, false));
            graphics.fillPath(face);
        }
        if (slider.hasKeyboardFocus(true))
            drawHardwareFocus(graphics, pedal);
        return;
    }
    const auto mounted = static_cast<bool>(slider.getProperties()["mounted"]);
    const auto flat = static_cast<bool>(slider.getProperties()["flatDial"]);
    const auto scale = mounted ? 0.49f : flat ? 0.40f : 0.46f;
    const auto radius = std::max(3.0f, static_cast<float>(juce::jmin(width, height)) * scale);
    const auto angle = juce::jmap(position, startAngle, endAngle);
    const auto colour = slider.isEnabled() ? accent : muted;
    const auto alpha = slider.isEnabled() ? 1.0f : 0.5f;

    if (mounted)
    {
        const auto size = radius * 2.0f;
        const auto key = slider.getProperties()["panelKnob"].toString();
        drawMountedDial(graphics, Rectangle<float>(size, size).withCentre(centre), key, angle, position);
        if (slider.hasKeyboardFocus(true))
            drawHardwareFocus(graphics, area);
        return;
    }
    {
        juce::Path track;
        track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
        const juce::PathStrokeType stroke(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        graphics.setColour(flat && slider.hasKeyboardFocus(true) ? secondary : border);
        graphics.strokePath(track, stroke);
        juce::Path value;
        // Pan and mic delay read outwards from neutral. Use the parameter's
        // mapping so zero stays aligned even if the range is asymmetric.
        const auto bipolar = flat && slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
        const auto origin = bipolar ? juce::jmap(static_cast<float>(slider.valueToProportionOfLength(0.0)),
                                                  startAngle, endAngle) : startAngle;
        value.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, origin, angle, true);
        graphics.setColour(colour);
        graphics.strokePath(value, stroke);
    }

    const auto knobBounds = Rectangle<float>(radius * 1.64f, radius * 1.64f).withCentre(centre);
    if (flat)
    {
        graphics.setColour(slider.isMouseOverOrDragging() && slider.isEnabled() ? border : raised);
        graphics.fillEllipse(knobBounds);
    }
    else if (knob.isValid())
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
