#include "ui/hardware/PedalArtwork.h"

#include "ui/hardware/PedalHardwareDetails.h"
#include "ui/hardware/StudioDevices.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace cyfrin::ui
{
namespace
{
struct JackLabels
{
    const char* image;
    float left, right, axis, maxWidth = 0.043f, leftSocket = 0.0f;
};

// Normalized ink edges and jack centerline measured in each photograph.
constexpr std::array jackLabels {
    JackLabels { "pedal_chassis_narrow.png",   0.287f, 0.713f, 0.304f },
    JackLabels { "pedal_chassis_standard.png", 0.253f, 0.747f, 0.302f },
    JackLabels { "pedal_chassis_wide.png",     0.222f, 0.778f, 0.304f },
    JackLabels { "drive_panel.png",           0.284f, 0.716f, 0.305f },
    JackLabels { "drive.png",                 0.153f, 0.847f, 0.280f },
    JackLabels { "graphic_eq_panel.png",      0.240f, 0.760f, 0.304f },
    JackLabels { "ten_band_eq_panel.png",     0.171f, 0.829f, 0.305f },
    JackLabels { "wah_panel.png",             0.278f, 0.720f, 0.284f, 0.029f },
    JackLabels { "volume_pedal_panel.png",    0.265f, 0.735f, 0.282f, 0.030f },
    JackLabels { "limiter_panel.png",         0.158f, 0.844f, 0.383f },
    JackLabels { "limiter.png",               0.158f, 0.844f, 0.383f },
    JackLabels { "expression_pitch_panel.png", 0.282f, 0.717f, 0.240f, 0.035f, 0.240f }
};

float coordinate(const juce::var& entry, const char* key)
{
    return static_cast<float>(entry.getProperty(key, 0.0f));
}

juce::Path lettering(String text, float height, float maxWidth)
{
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText(font(height, true), std::move(text), 0.0f, 0.0f);
    juce::Path path;
    glyphs.createPath(path);
    const auto width = path.getBounds().getWidth();
    if (width > maxWidth)
        path.applyTransform(juce::AffineTransform::scale(maxWidth / width));
    return path;
}

void paintJackLabels(Graphics& graphics, Rectangle<float> art, const JackLabels& positions)
{
    const auto fontHeight = 0.024f * art.getHeight();
    const auto width = positions.maxWidth * art.getWidth();
    const auto out = lettering("OUT", fontHeight, width);
    const auto in = lettering("IN", fontHeight, width);
    const auto outBounds = out.getBounds();
    const auto inBounds = in.getBounds();
    const auto y = art.getY() + positions.axis * art.getHeight();
    graphics.setColour(foreground.withAlpha(0.92f));
    graphics.fillPath(out, juce::AffineTransform::translation(
        art.getX() + positions.left * art.getWidth() - outBounds.getX(), y - outBounds.getCentreY()));
    graphics.fillPath(in, juce::AffineTransform::translation(
        art.getX() + positions.right * art.getWidth() - inBounds.getRight(), y - inBounds.getCentreY()));
}

void paintNameplate(Graphics& graphics, const StudioDevice& device, Rectangle<float> art, const juce::var& layout)
{
    const auto width = art.getWidth();
    const auto height = art.getHeight();
    const auto centre = art.getCentreX();
    const auto y = [&](const char* key, float fallback)
    {
        return art.getY() + static_cast<float>(layout.getProperty(key, fallback)) * height;
    };
    const auto paint = [&](const juce::Path& text, float top)
    {
        const auto bounds = text.getBounds();
        graphics.fillPath(text, juce::AffineTransform::translation(centre - bounds.getCentreX(), top - bounds.getY()));
    };
    graphics.setColour(foreground.withAlpha(0.92f));
    const auto brand = lettering("CYFRIN", 0.026f * height, 0.20f * width);
    paint(brand, y("brand", 0.117f) - brand.getBounds().getHeight() * 0.5f);
    const auto title = lettering(String::fromUTF8(device.title).toUpperCase(), 0.058f * height, 0.41f * width);
    const auto subtitle = lettering(String::fromUTF8(device.gearDescription).toUpperCase(),
                                    0.019f * height, 0.40f * width);
    const auto gap = 0.012f * height;
    const auto titleHeight = title.getBounds().getHeight();
    const auto top = y("title", 0.194f) - (titleHeight + gap + subtitle.getBounds().getHeight()) * 0.5f;
    paint(title, top);
    paint(subtitle, top + titleHeight + gap);
    graphics.setColour(accent.withAlpha(0.64f));
    graphics.fillRect(Rectangle<float>(width * 0.40f, height * 0.0015f).withCentre({ centre, y("divider", 0.253f) }));

    const auto bypass = Rectangle<float>(width * 0.09f, height * 0.024f).withCentre({ centre, y("bypass", 0.883f) });
    const auto switchLabel = device.effect == Effect::freeze ? "HOLD" : "BYPASS";
    drawText(graphics, switchLabel, bypass.toNearestInt(), height * 0.018f, foreground.withAlpha(0.88f),
             juce::Justification::centred, true);
}

void paintAlignedLegend(Graphics& graphics, const juce::var& control, const juce::Array<juce::var>& controls,
                        Rectangle<float> art, juce::Point<float> centre, float diameter)
{
    const auto x = coordinate(control, "x");
    const auto y = coordinate(control, "y");
    auto width = 0.16f;
    for (const auto& neighbour : controls)
    {
        const auto gap = std::abs(x - coordinate(neighbour, "x"));
        if (gap > 0.0f && coordinate(neighbour, "y") == y)
            width = std::min(width, gap * 0.88f);
    }

    const auto text = lettering(control.getProperty("label", {}).toString(), art.getHeight() * 0.029f,
                                 art.getWidth() * width);
    const auto ink = text.getBounds();
    const auto bottom = centre.y - 0.555f * diameter - art.getHeight() * 0.009f;
    graphics.setColour(foreground);
    graphics.fillPath(text, juce::AffineTransform::translation(centre.x - ink.getCentreX(), bottom - ink.getBottom()));
}

void paintControls(Graphics& graphics, const juce::var& entry, Rectangle<float> art, Effect effect, bool labels, bool preview)
{
    const auto alignedLegends = isNoiseControl(effect);
    const auto controls = entry.getProperty("controls", {});
    if (const auto* items = controls.getArray())
    {
        for (const auto& control : *items)
        {
            const auto x = art.getX() + coordinate(control, "x") * art.getWidth();
            const auto y = art.getY() + coordinate(control, "y") * art.getHeight();
            const auto diameter = coordinate(control, "diameter") * art.getWidth();
            const juce::Point<float> centre { x, y };
            const auto style = control.getProperty("type", {}).toString();
            const auto labelHeight = (style == "toggle" ? 0.030f : 0.023f) * art.getHeight();
            if (labels && (style == "rotary" || style == "toggle"))
            {
                if (alignedLegends)
                    paintAlignedLegend(graphics, control, *items, art, centre, diameter);
                else
                {
                    const auto label = Rectangle<float>(diameter * 1.46f, labelHeight)
                        .withCentre({ x, y - 0.67f * diameter - labelHeight * 0.56f });
                    drawText(graphics, control.getProperty("label", {}).toString(), label.toNearestInt(),
                             labelHeight, foreground.withAlpha(0.88f), juce::Justification::centred, true);
                }
            }
            if (labels && style == "rotary")
            {
                graphics.setColour(foreground.withAlpha(0.78f));
                const auto choices = control.getProperty("options", {});
                const auto* options = choices.getArray();
                const auto steps = options != nullptr ? options->size() : 9;
                for (int tick = 0; tick < steps; ++tick)
                {
                    const auto fraction = static_cast<float>(tick) / static_cast<float>(steps - 1);
                    const auto angle = juce::jmap(fraction, -2.24f, 2.24f);
                    graphics.drawLine(juce::Line<float>(centre.getPointOnCircumference(diameter * 0.515f, angle),
                                                        centre.getPointOnCircumference(diameter * 0.555f, angle)),
                                      art.getHeight() * 0.00145f);
                    if (options != nullptr && !alignedLegends)
                    {
                        const auto choiceWidth = (1.46f * diameter) / static_cast<float>(steps);
                        const auto choiceX = x + choiceWidth * (static_cast<float>(tick) + 0.5f) - 0.73f * diameter;
                        const auto choice = Rectangle<float>(choiceWidth, labelHeight * 0.68f)
                            .withCentre({ choiceX, y + diameter * 0.57f });
                        drawText(graphics, (*options)[tick].toString(), choice.toNearestInt(), labelHeight * 0.68f,
                                 foreground.withAlpha(0.78f), juce::Justification::centred);
                    }
                }
            }
            if (preview && (style == "rotary" || style == "treadle"))
            {
                const auto sprite = control.getProperty("sprite", {}).toString().replaceCharacter('.', '_');
                const auto image = hardwareImage(sprite.toRawUTF8());
                const auto height = style == "treadle" ? coordinate(control, "height") * art.getHeight() : diameter;
                graphics.drawImage(image, Rectangle<float>(diameter, height).withCentre(centre),
                                   juce::RectanglePlacement::stretchToFit);
            }
            if (preview && style == "vertical_fader")
            {
                const auto cap = Rectangle<float>(diameter * 0.65f, diameter * 0.26f).withCentre(centre);
                graphics.setColour(Colour(0xff97928e));
                graphics.fillRoundedRectangle(cap, 1.0f);
                graphics.setColour(recessed);
                graphics.fillRect(cap.withSizeKeepingCentre(cap.getWidth() * 0.75f, 1.0f));
            }
            if (style == "toggle")
            {
                const auto lever = Rectangle<float>(diameter, diameter).withCentre(centre);
                if (labels)
                    drawPedalToggleCollar(graphics, lever.reduced(diameter * 0.28f));
                if (preview)
                    graphics.drawImage(hardwareImage("amp_toggle_off_png"), lever, juce::RectanglePlacement::stretchToFit);
            }
        }
    }
}
} // namespace

juce::Image renderPedalArtwork(const StudioDevice& device, PedalArtwork kind, int previewHeight)
{
    if (!isPedalCategory(device.category) || device.assetId == nullptr)
        return {};
    const auto entry = hardwareManifestEntry(device.assetId);
    const auto shell = entry.getProperty("photo_shell", {}).toString();
    const auto preview = kind == PedalArtwork::preview;
    const auto crop = entry.getProperty("photo_crop", {});
    const auto* edges = crop.getArray();
    const auto cropPreview = preview && edges != nullptr && edges->size() == 4;
    const auto file = shell.isEmpty() ? entry.getProperty(preview && !cropPreview ? "image" : "panel", {}).toString()
                                      : shell;
    const auto labels = std::ranges::find_if(jackLabels, [&file](const auto& layout) { return file == layout.image; });
    if (shell.isEmpty() && !cropPreview && labels == jackLabels.end())
        return {};

    const auto source = hardwareImage(file.replaceCharacter('.', '_').toRawUTF8());
    if (!source.isValid())
        return {};
    auto art = source.getBounds().toFloat();
    auto size = art.toNearestInt();
    if (cropPreview)
    {
        const auto edge = [&](int index) { return static_cast<float>((*edges)[index]); };
        const Rectangle<float> clip(edge(0), edge(1), edge(2) - edge(0), edge(3) - edge(1));
        if (clip.isEmpty())
            return {};
        const auto visible = clip * juce::Point<float>(art.getWidth(), art.getHeight());
        const auto height = static_cast<float>(previewHeight);
        const auto scale = height / visible.getHeight();
        size = Rectangle<float>(visible.getWidth() * scale, height).toNearestInt();
        art = art.translated(-visible.getX(), -visible.getY()) * scale;
    }
    else if (preview)
    {
        const auto scale = static_cast<float>(previewHeight) / art.getHeight();
        art *= scale;
        size = art.toNearestInt();
    }
    juce::Image composed(juce::Image::ARGB, size.getWidth(), size.getHeight(), true);
    Graphics graphics(composed);
    if (preview)
        graphics.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    graphics.drawImage(source, art, juce::RectanglePlacement::stretchToFit);
    if (shell.isNotEmpty())
    {
        paintNameplate(graphics, device, art, entry.getProperty("nameplate", {}));
        const auto accentHex = entry.getProperty("face_accent", {}).toString();
        if (accentHex.isNotEmpty())
        {
            const auto finish = juce::Colour::fromString("ff" + accentHex);
            const auto stripe = Rectangle<float>(art.getWidth() * 0.39f, art.getHeight() * 0.007f)
                .withCentre({ art.getCentreX(), art.getY() + art.getHeight() * 0.252f });
            graphics.setColour(finish.withAlpha(0.85f));
            graphics.fillRoundedRectangle(stripe, stripe.getHeight() * 0.4f);

            const auto indicator = entry.getProperty("indicator", {});
            const auto diameter = coordinate(indicator, "diameter") * art.getWidth();
            const auto lamp = Rectangle<float>(diameter, diameter).withCentre({
                art.getX() + coordinate(indicator, "x") * art.getWidth(),
                art.getY() + coordinate(indicator, "y") * art.getHeight() });
            graphics.setGradientFill(juce::ColourGradient(juce::Colour(0xffd2c4b4), lamp.getTopLeft(),
                                                          juce::Colour(0xff48443d), lamp.getBottomRight(), false));
            graphics.fillEllipse(lamp);
            graphics.setColour(juce::Colour(0xff492b25));
            graphics.fillEllipse(lamp.reduced(diameter * 0.18f));
        }
    }
    paintControls(graphics, entry, art, device.effect, shell.isNotEmpty(), cropPreview);
    if (labels != jackLabels.end())
    {
        if (!preview && labels->leftSocket > 0.0f)
            drawPedalConnections(graphics, art, labels->leftSocket, labels->axis);
        paintJackLabels(graphics, art, *labels);
    }
    else if (const auto inset = coordinate(entry, "jack_inset"); inset > 0.0f)
        paintJackLabels(graphics, art, JackLabels { nullptr, inset, 1.0f - inset, 0.303f });
    if (static_cast<bool>(entry.getProperty("draw_hardware", false)))
    {
        const auto bounds = [&](const char* key)
        {
            const auto anchor = entry.getProperty(key, {});
            const auto diameter = coordinate(anchor, "diameter") * art.getWidth();
            return Rectangle<float>(diameter, diameter).withCentre({
                art.getX() + coordinate(anchor, "x") * art.getWidth(), art.getY() + coordinate(anchor, "y") * art.getHeight() });
        };
        drawPedalFootswitch(graphics, bounds("switch"), bounds("indicator"));
    }
    return composed;
}
} // namespace cyfrin::ui
