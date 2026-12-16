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

/// Identify icons painted directly from logical coordinates.
bool isBuiltInIcon(Icon icon)
{
    return icon == Icon::record || icon == Icon::play || icon == Icon::pause || icon == Icon::stop
        || icon == Icon::panelLeft || icon == Icon::panelRight || icon == Icon::spectrum || icon == Icon::scope || icon == Icon::tuner
        || icon == Icon::chevronLeft || icon == Icon::chevronRight || icon == Icon::skipToStart || icon == Icon::skipToEnd
        || icon == Icon::mixer;
}

void drawAnalysisIcon(juce::Graphics& graphics, Icon icon, juce::Rectangle<float> bounds)
{
    juce::Path path;
    if (icon == Icon::spectrum)
    {
        path.startNewSubPath(1.5f, 13.5f);
        path.lineTo(14.5f, 13.5f);
        path.startNewSubPath(3.0f, 10.5f);
        path.lineTo(3.0f, 6.5f);
        path.startNewSubPath(6.3f, 10.5f);
        path.lineTo(6.3f, 2.5f);
        path.startNewSubPath(9.7f, 10.5f);
        path.lineTo(9.7f, 4.5f);
        path.startNewSubPath(13.0f, 10.5f);
        path.lineTo(13.0f, 7.5f);
    }
    else if (icon == Icon::scope)
    {
        path.startNewSubPath(1.0f, 8.0f);
        path.cubicTo(3.5f, 2.0f, 5.5f, 2.0f, 8.0f, 8.0f);
        path.cubicTo(10.5f, 14.0f, 12.5f, 14.0f, 15.0f, 8.0f);
    }
    else if (icon == Icon::tuner)
    {
        path.startNewSubPath(4.0f, 1.75f);
        path.lineTo(4.0f, 6.0f);
        path.quadraticTo(4.0f, 10.0f, 8.0f, 10.0f);
        path.quadraticTo(12.0f, 10.0f, 12.0f, 6.0f);
        path.lineTo(12.0f, 1.75f);
        path.startNewSubPath(8.0f, 10.0f);
        path.lineTo(8.0f, 14.25f);
    }
    const auto transform = juce::AffineTransform::scale(bounds.getWidth() / 16.0f).translated(bounds.getPosition());
    graphics.strokePath(path, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                        transform);
}

/// Paint the glyph inside the same logical bounds used for embedded artwork.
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
    else if (icon == Icon::panelLeft || icon == Icon::panelRight)
    {
        const auto frame = bounds.reduced(1.5f, 2.5f);
        const auto divider = frame.getX() + frame.getWidth() * (icon == Icon::panelLeft ? 0.32f : 0.68f);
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
    else if (icon == Icon::skipToStart || icon == Icon::skipToEnd)
    {
        const auto left = icon == Icon::skipToStart;
        const auto barWidth = shape.getWidth() * 0.16f;
        const auto bar = shape.withWidth(barWidth);
        graphics.fillRoundedRectangle(left ? bar : bar.withRightX(shape.getRight()), 0.45f);
        const auto tip = left ? shape.getX() + barWidth + 1.0f : shape.getRight() - barWidth - 1.0f;
        const auto base = left ? shape.getRight() : shape.getX();
        juce::Path triangle;
        triangle.addTriangle(tip, shape.getCentreY(), base, shape.getY(), base, shape.getBottom());
        graphics.fillPath(triangle);
    }
    else if (icon == Icon::mixer)
    {
        const auto frame = bounds.reduced(2.0f);
        for (int channel = 0; channel < 3; ++channel)
        {
            const auto x = frame.getX() + channel * frame.getWidth() * 0.5f;
            const auto handle = frame.getY() + frame.getHeight() * (channel == 1 ? 0.35f : 0.68f);
            graphics.drawVerticalLine(juce::roundToInt(x), frame.getY(), frame.getBottom());
            graphics.fillRoundedRectangle(x - 1.6f, handle - 1.1f, 4.2f, 2.2f, 0.65f);
        }
    }
    else if (icon == Icon::chevronLeft || icon == Icon::chevronRight)
    {
        const auto centre = bounds.getCentre();
        const auto left = icon == Icon::chevronLeft;
        const auto offset = bounds.getWidth() * (left ? 0.15f : -0.15f);
        const auto halfHeight = bounds.getHeight() * 0.23f;
        juce::Path chevron;
        chevron.startNewSubPath(centre.x + offset, centre.y - halfHeight);
        chevron.lineTo(centre.x - offset, centre.y);
        chevron.lineTo(centre.x + offset, centre.y + halfHeight);
        graphics.strokePath(chevron, juce::PathStrokeType(1.55f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
    }
    else
        drawAnalysisIcon(graphics, icon, bounds);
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
