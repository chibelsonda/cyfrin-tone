#include "ui/controls/IconButton.h"
#include "ui/theme/StudioTheme.h"

#include <CyfrinIconData.h>

#include <algorithm>

namespace cyfrin::ui
{
namespace
{
using Icon = IconButton::Icon;

std::unique_ptr<juce::Drawable> loadSvg(const char* data, int length)
{
    auto xml = juce::XmlDocument::parse(juce::String::fromUTF8(data, length));
    if (!xml)
        return {};
    xml->setAttribute("stroke", "black");
    return juce::Drawable::createFromSVG(*xml);
}

std::unique_ptr<juce::Drawable> iconArtwork(Icon icon)
{
    using namespace CyfrinIconData;
    switch (icon)
    {
        case Icon::settings: return loadSvg(settings_svg, settings_svgSize);
        case Icon::video: return loadSvg(video_svg, video_svgSize);
        case Icon::videoOff: return loadSvg(video_off_svg, video_off_svgSize);
        case Icon::folder: return loadSvg(folder_open_svg, folder_open_svgSize);
        default: return {};
    }
}

bool isBuiltInIcon(Icon icon)
{
    return icon == Icon::record || icon == Icon::play || icon == Icon::pause || icon == Icon::stop
        || icon == Icon::panelLeft;
}

void drawBuiltInIcon(juce::Graphics& graphics, Icon icon, juce::Rectangle<float> bounds)
{
    const auto shape = bounds.reduced(bounds.getWidth() * 0.17f);
    if (icon == Icon::record)
        graphics.fillEllipse(shape);
    else if (icon == Icon::stop)
        graphics.fillRoundedRectangle(shape, 0.8f);
    else if (icon == Icon::pause)
    {
        const auto bar = shape.withWidth(shape.getWidth() * 0.33f);
        graphics.fillRoundedRectangle(bar, 0.6f);
        graphics.fillRoundedRectangle(bar.withRightX(shape.getRight()), 0.6f);
    }
    else if (icon == Icon::panelLeft)
    {
        const auto frame = bounds.reduced(1.5f, 2.5f);
        const auto divider = frame.getX() + frame.getWidth() * 0.32f;
        graphics.drawRoundedRectangle(frame, 1.5f, 1.25f);
        graphics.drawLine(divider, frame.getY(), divider, frame.getBottom(), 1.25f);
    }
    else if (icon == Icon::play)
    {
        juce::Path triangle;
        triangle.addTriangle(shape.getX() + 1.0f, shape.getY(), shape.getRight(), shape.getCentreY(),
                             shape.getX() + 1.0f, shape.getBottom());
        graphics.fillPath(triangle);
    }
}
} // namespace

IconButton::IconButton(const juce::String& label, Icon initial, bool labelVisible)
    : juce::TextButton(label), showLabel(labelVisible)
{
    setIcon(initial);
}

void IconButton::setIcon(Icon next)
{
    if (icon == next)
        return;
    icon = next;
    artwork = iconArtwork(next);
    artworkColour = juce::Colours::black;
    repaint();
}

void IconButton::setIconColour(juce::Colour colour)
{
    if (iconColour != colour)
    {
        iconColour = colour;
        repaint();
    }
}

void IconButton::paintButton(juce::Graphics& graphics, bool highlighted, bool pressed)
{
    if (!artwork && !isBuiltInIcon(icon))
    {
        juce::TextButton::paintButton(graphics, highlighted, pressed);
        return;
    }

    auto& look = getLookAndFeel();
    const auto on = getToggleState();
    look.drawButtonBackground(graphics, *this, findColour(on ? buttonOnColourId : buttonColourId), highlighted, pressed);
    const auto opacity = isEnabled() ? 1.0f : 0.5f;
    const auto textColour = findColour(on ? textColourOnId : textColourOffId).withMultipliedAlpha(opacity);
    const auto ink = iconColour.isTransparent() ? textColour : iconColour;
    auto area = getLocalBounds().reduced(6, 2);
    const auto glyphSize = std::min({ iconSize, area.getWidth(), area.getHeight() });
    if (glyphSize <= 0)
        return;

    if (showLabel)
    {
        constexpr int gap = 6;
        const auto labelFont = look.getTextButtonFont(*this, getHeight());
        const auto textWidth = juce::GlyphArrangement::getStringWidthInt(labelFont, getButtonText());
        area = area.withSizeKeepingCentre(std::min(area.getWidth(), glyphSize + gap + textWidth), area.getHeight());
        auto label = area.withTrimmedLeft(glyphSize + gap);
        graphics.setFont(labelFont);
        graphics.setColour(textColour);
        graphics.drawFittedText(getButtonText(), label, juce::Justification::centredLeft, 1);
        area = area.withWidth(glyphSize);
    }

    const auto bounds = area.withSizeKeepingCentre(glyphSize, glyphSize).toFloat();
    if (artwork)
    {
        if (artworkColour != ink)
        {
            artwork->replaceColour(artworkColour, ink);
            artworkColour = ink;
        }
        artwork->drawWithin(graphics, bounds, juce::RectanglePlacement::centred, 1.0f);
    }
    else
    {
        graphics.setColour(ink);
        drawBuiltInIcon(graphics, icon, bounds);
    }
}
} // namespace cyfrin::ui
