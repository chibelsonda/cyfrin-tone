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
        || icon == Icon::chevronLeft || icon == Icon::chevronRight || icon == Icon::chevronUp || icon == Icon::chevronDown
        || icon == Icon::skipToStart || icon == Icon::skipToEnd
        || icon == Icon::mixer || icon == Icon::speaker || icon == Icon::speakerOff || icon == Icon::metronome
        || icon == Icon::undo || icon == Icon::redo || icon == Icon::listView || icon == Icon::tileView
        || icon == Icon::allGear || icon == Icon::ampHead || icon == Icon::stompbox || icon == Icon::speakerCabinet
        || icon == Icon::verticalEllipsis;
}

/// Build distinct Gear view and category silhouettes on the shared 16-unit grid.
juce::Path gearIconPath(Icon icon)
{
    juce::Path path;
    switch (icon)
    {
        case Icon::listView:
            for (const auto y : { 3.5f, 8.0f, 12.5f })
            {
                path.startNewSubPath(2.0f, y);
                path.lineTo(2.6f, y);
                path.startNewSubPath(5.7f, y);
                path.lineTo(14.0f, y);
            }
            break;
        case Icon::tileView:
            for (const auto x : { 2.0f, 9.5f })
                for (const auto y : { 2.0f, 9.5f })
                    path.addRoundedRectangle(x, y, 4.5f, 4.5f, 0.65f);
            break;
        case Icon::allGear:
            path.startNewSubPath(1.5f, 5.5f);
            path.lineTo(8.0f, 2.0f);
            path.lineTo(14.5f, 5.5f);
            path.lineTo(8.0f, 9.0f);
            path.closeSubPath();
            path.startNewSubPath(1.5f, 9.0f);
            path.lineTo(8.0f, 12.5f);
            path.lineTo(14.5f, 9.0f);
            break;
        case Icon::ampHead:
            path.addRoundedRectangle(1.1f, 4.8f, 13.8f, 7.8f, 1.3f);
            path.startNewSubPath(5.4f, 4.7f);
            path.lineTo(5.4f, 3.0f);
            path.lineTo(10.6f, 3.0f);
            path.lineTo(10.6f, 4.7f);
            for (const auto x : { 4.1f, 8.0f, 11.9f })
            {
                path.startNewSubPath(x, 9.0f);
                path.lineTo(x, 9.6f);
            }
            break;
        case Icon::stompbox:
            path.addRoundedRectangle(3.4f, 1.5f, 9.2f, 13.0f, 1.25f);
            path.startNewSubPath(6.1f, 5.1f);
            path.lineTo(6.1f, 5.7f);
            path.startNewSubPath(9.9f, 5.1f);
            path.lineTo(9.9f, 5.7f);
            path.addEllipse(6.9f, 9.0f, 2.2f, 2.2f);
            break;
        case Icon::speakerCabinet:
            path.addRoundedRectangle(2.4f, 1.8f, 11.2f, 12.4f, 1.2f);
            path.addEllipse(5.1f, 5.1f, 5.8f, 5.8f);
            break;
        default:
            break;
    }
    return path;
}

/// Paint utility strokes on a 16-unit grid so they scale with the shared icon bounds.
void drawLineIcon(juce::Graphics& graphics, Icon icon, juce::Rectangle<float> bounds)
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
    else if (icon == Icon::speaker || icon == Icon::speakerOff)
    {
        path.startNewSubPath(1.5f, 6.0f);
        path.lineTo(4.5f, 6.0f);
        path.lineTo(8.5f, 2.7f);
        path.lineTo(8.5f, 13.3f);
        path.lineTo(4.5f, 10.0f);
        path.lineTo(1.5f, 10.0f);
        path.closeSubPath();
        if (icon == Icon::speakerOff)
        {
            path.startNewSubPath(11.0f, 6.0f);
            path.lineTo(15.0f, 10.0f);
            path.startNewSubPath(15.0f, 6.0f);
            path.lineTo(11.0f, 10.0f);
        }
        else
        {
            path.startNewSubPath(11.7f, 4.0f);
            path.quadraticTo(15.7f, 8.0f, 11.7f, 12.0f);
        }
    }
    else if (icon == Icon::metronome)
    {
        path.startNewSubPath(2.8f, 14.0f);
        path.lineTo(6.1f, 2.1f);
        path.lineTo(9.9f, 2.1f);
        path.lineTo(13.2f, 14.0f);
        path.closeSubPath();
        path.startNewSubPath(8.0f, 10.4f);
        path.lineTo(13.0f, 4.1f);
    }
    else if (icon == Icon::undo || icon == Icon::redo)
    {
        path.startNewSubPath(5.5f, 2.8f);
        path.lineTo(2.0f, 6.3f);
        path.lineTo(5.5f, 9.8f);
        path.startNewSubPath(2.0f, 6.3f);
        path.lineTo(9.5f, 6.3f);
        path.cubicTo(15.2f, 6.3f, 15.2f, 13.4f, 9.5f, 13.4f);
    }
    else
        path = gearIconPath(icon);

    auto transform = juce::AffineTransform::scale(bounds.getWidth() / 16.0f).translated(bounds.getPosition());
    if (icon == Icon::redo)
        transform = juce::AffineTransform::scale(-1.0f, 1.0f).translated(16.0f, 0.0f).followedBy(transform);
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
    else if (icon == Icon::verticalEllipsis)
    {
        const auto diameter = bounds.getWidth() * 0.17f;
        const auto dot = juce::Rectangle<float>(diameter, diameter);
        for (const auto position : { 0.25f, 0.5f, 0.75f })
            graphics.fillEllipse(dot.withCentre({ bounds.getCentreX(), bounds.getY() + bounds.getHeight() * position }));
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
    else if (icon == Icon::chevronLeft || icon == Icon::chevronRight || icon == Icon::chevronUp || icon == Icon::chevronDown)
    {
        const auto centre = bounds.getCentre();
        const auto left = icon == Icon::chevronLeft || icon == Icon::chevronUp;
        const auto offset = bounds.getWidth() * (left ? 0.15f : -0.15f);
        const auto halfHeight = bounds.getHeight() * 0.23f;
        juce::Path chevron;
        chevron.startNewSubPath(centre.x + offset, centre.y - halfHeight);
        chevron.lineTo(centre.x - offset, centre.y);
        chevron.lineTo(centre.x + offset, centre.y + halfHeight);
        if (icon == Icon::chevronUp || icon == Icon::chevronDown)
            chevron.applyTransform(juce::AffineTransform::rotation(juce::MathConstants<float>::halfPi, centre.x, centre.y));
        graphics.strokePath(chevron, juce::PathStrokeType(1.55f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
    }
    else
        drawLineIcon(graphics, icon, bounds);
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
