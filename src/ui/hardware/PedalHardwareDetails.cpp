#include "ui/hardware/PedalHardwareDetails.h"

namespace cyfrin::ui
{
namespace
{
using juce::Colour;
using juce::ColourGradient;
using juce::Graphics;
using juce::Rectangle;

void metalBar(Graphics& graphics, Rectangle<float> area, float radius, Colour top, Colour bottom)
{
    auto finish = ColourGradient(top, area.getTopLeft(), bottom, area.getBottomLeft(), false);
    finish.addColour(0.38, top.interpolatedWith(juce::Colours::white, 0.2f));
    graphics.setGradientFill(finish);
    graphics.fillRoundedRectangle(area, radius);
}

void drawSwitchNut(Graphics& graphics, Rectangle<float> bounds)
{
    const auto size = bounds.getWidth();
    graphics.setColour(juce::Colours::black.withAlpha(0.5f));
    graphics.fillEllipse(bounds.translated(0.0f, size * 0.10f));
    juce::Path nut;
    nut.addPolygon(bounds.getCentre(), 6, size * 0.51f, juce::MathConstants<float>::pi / 6.0f);
    graphics.setGradientFill(ColourGradient(Colour(0xffddd7cd), bounds.getTopLeft(), Colour(0xff696463),
                                            bounds.getBottomRight(), false));
    graphics.fillPath(nut);
}
} // namespace

void drawPedalConnections(Graphics& graphics, Rectangle<float> panel, float leftSocket, float axis)
{
    const auto scale = panel.getWidth();
    const auto y = panel.getY() + axis * panel.getHeight();
    for (const auto direction : { -1.0f, 1.0f })
    {
        const auto edge = panel.getCentreX() + direction * (0.5f - leftSocket) * scale;
        const auto plug = edge + direction * 0.045f * scale;
        const auto wireWidth = 0.017f * scale;
        const juce::Point<float> top { plug, y + 0.028f * scale };
        const auto cable = Rectangle<float>(wireWidth, panel.getBottom() - top.y).withX(plug - wireWidth * 0.5f).withY(top.y);
        auto rubber = ColourGradient(Colour(0xff1a1718), cable.getTopLeft(), Colour(0xff1a1718), cable.getTopRight(), false);
        rubber.addColour(0.36, Colour(0xff6e6664));
        graphics.setGradientFill(rubber);
        graphics.fillRect(cable);

        const auto collar = Rectangle<float>(0.043f * scale, 0.030f * scale).withCentre({ edge, y });
        metalBar(graphics, collar, 0.003f * scale, Colour(0xff8c8073), Colour(0xff332d2d));
        const auto elbow = Rectangle<float>(0.047f * scale, 0.042f * scale).withCentre({ plug, y });
        metalBar(graphics, elbow, 0.006f * scale, Colour(0xff615a56), Colour(0xff211f21));
        for (int ring = 0; ring < 3; ++ring)
        {
            const auto rib = Rectangle<float>(0.024f * scale, 0.005f * scale)
                .withCentre({ plug, y + (0.022f + 0.0045f * static_cast<float>(ring)) * scale });
            metalBar(graphics, rib, 0.002f * scale, Colour(0xff4f4947), Colour(0xff242124));
        }
    }
}

void drawPedalFootswitch(Graphics& graphics, Rectangle<float> footswitch, Rectangle<float> indicator)
{
    const auto size = footswitch.getWidth();
    drawSwitchNut(graphics, footswitch);
    const auto cap = footswitch.reduced(size * 0.15f);
    graphics.setGradientFill(ColourGradient(Colour(0xff575152), cap.getTopRight(), Colour(0xffd4c9bc),
                                            cap.getBottomLeft(), false));
    graphics.fillEllipse(cap);
    graphics.setColour(Colour(0xffbfbbaf));
    graphics.drawEllipse(cap, size * 0.045f);

    graphics.setColour(Colour(0xffaaa094));
    graphics.fillEllipse(indicator);
    graphics.setColour(Colour(0xff4b211c));
    graphics.fillEllipse(indicator.reduced(indicator.getWidth() * 0.18f));
}

void drawPedalToggleCollar(Graphics& graphics, Rectangle<float> collar)
{
    drawSwitchNut(graphics, collar);
    const auto recess = collar.reduced(collar.getWidth() * 0.19f);
    graphics.setColour(Colour(0xff393735));
    graphics.fillEllipse(recess);
    graphics.setColour(Colour(0xffc4bcb0));
    graphics.drawEllipse(recess, collar.getWidth() * 0.045f);
}
} // namespace cyfrin::ui
