#include "ui/hardware/PedalArtwork.h"

#include "ui/hardware/PedalHardwareDetails.h"
#include "ui/hardware/StudioDevices.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <cmath>

namespace cyfrin::ui
{
namespace
{
using Bounds = Rectangle<float>;
using Point = juce::Point<float>;

/// Read a normalized manifest coordinate. Optional dimensions default to zero.
float coordinate(const juce::var& entry, const char* key)
{
    return static_cast<float>(entry.getProperty(key, 0.0f));
}

/// Map the projected centre to the full plate, even when only its cable-free crop is visible.
Bounds mount(Bounds art, const juce::var& anchor)
{
    const auto width = art.getWidth() * coordinate(anchor, "diameter");
    const auto height = art.getHeight() * coordinate(anchor, "height");
    return Bounds(width, height > 0 ? height : width)
        .withCentre(art.getRelativePoint(coordinate(anchor, "x"), coordinate(anchor, "y")));
}

/// Align actual ink instead of font metrics. Long names condense within their print area.
void print(Graphics& g, const String& label, Point centre, float height, float width, Colour colour, float tracking = 0.0f,
           bool italic = false, float rotate = 0.0f)
{
    if (label.isEmpty())
        return;
    auto type = font(height, true).boldened().withExtraKerningFactor(tracking);
    if (italic)
        type = type.italicised();
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText(type, label, 0, 0);
    juce::Path text;
    glyphs.createPath(text);
    const auto ink = text.getBounds();
    if (ink.isEmpty())
        return;
    g.setColour(colour);
    g.fillPath(text, juce::AffineTransform::translation(-ink.getCentreX(), -ink.getCentreY())
                         .scaled(std::min(1.0f, width / ink.getWidth()), 1.0f)
                         .rotated(rotate)
                         .translated(centre.x, centre.y));
}

/// Screen printing follows the fitted photographic plate so catalog crops keep the same registration.
struct Face
{
    Graphics& g;
    Bounds art;
    const juce::var& entry;
    const float h = art.getHeight(), w = art.getWidth() * coordinate(entry, "face_width");
    const Colour ink = static_cast<bool>(entry["dark_ink"]) ? Colour(0xff161923) : Colour(0xfffff6e6);
    const Colour spot = Colour::fromString("ff" + entry["accent"].toString());
    Point at(float x, float y) const { return {art.getCentreX() + x * w, art.getY() + y * h}; }

    /// Print the model and wordmark directly on the finish. Dense panels reserve a
    /// header for the model and place the wordmark beside the plunger and pilot light.
    void identity(const StudioDevice& device) const
    {
        const auto y = coordinate(entry, "title_y");
        const auto low = y > .5f;
        const auto single = low && y < .6f;
        const auto vintage = device.category == DeviceCategory::distortion || device.category == DeviceCategory::modulation;
        const auto spatial = device.category == DeviceCategory::delay || device.category == DeviceCategory::reverb;
        const auto width = w * .722f;
        const auto title = String::fromUTF8(device.title).toUpperCase();
        const auto centre = at(0, y);
        if (spatial)
        {
            // The two crossing waveforms stop at the edge of the name's clear space.
            g.setColour(spot);
            for (float side : {-1.0f, 1.0f})
            {
                for (float phase : {-1.0f, 1.0f})
                {
                    juce::Path wave;
                    wave.startNewSubPath(at(side * .265f, y));
                    wave.cubicTo(at(side * .31f, y - .046f * phase), at(side * .34f, y + .043f * phase), at(side * .38f, y));
                    g.strokePath(wave, juce::PathStrokeType(.0034f * h));
                }
            }
        }
        print(g, title, centre, (low ? .074f : .057f) * h, spatial ? w * .5f : width * .93f, ink, vintage ? -.018f : .045f,
              vintage || spatial);
        const auto description = String::fromUTF8(device.gearDescription).toUpperCase();
        if (!single)
            print(g, description, at(0, y + (low ? .062f : .049f)), .027f * h, width, ink, .08f);
        else
            print(g, description, at(0, .881f), .029f * h, width * .81f, ink, .065f);
        const auto wordmark = at(single ? 0 : -.228f, single ? .483f : coordinate(entry["switch"], "y"));
        print(g, "CYFRIN", wordmark, .033f * h, w * (single ? .288f : .179f), ink, .043f, true);
        if (device.effect == Effect::freeze)
            print(g, "HOLD", at(.23f, .81f), .029f * h, .18f * w, ink, .105f);
    }

    /// Match JUCE's default 1.2π–2.8π rotary travel. Retain discrete choice names and step counts.
    void legends(const juce::var& control, Bounds bounds, float space) const
    {
        const auto centre = bounds.getCentre();
        const float d = bounds.getWidth();
        const auto type = control["type"].toString();
        if (type == "vertical_fader")
        {
            const auto travel = h * coordinate(control, "travel");
            static const auto slot = hardwareImage("mount_track_png");
            g.drawImage(slot, Bounds(d * .27f, travel + d * .38f).withCentre(centre), juce::RectanglePlacement::stretchToFit);
            for (int i = -6; i <= 6; ++i)
            {
                const auto major = i % 3 == 0;
                g.setColour(i == 0 ? spot : ink.withAlpha(.72f));
                for (const float side : {-1.0f, 1.0f})
                    g.fillRect(Bounds(d * (major ? .22f : .10f), h * (major ? .003f : .0015f))
                                   .withCentre(centre.translated(side * d * .315f, i * travel / 12)));
            }
            print(g, control["label"].toString(), centre.translated(0, travel * .698f), .034f * h, d * .96f, ink);
            return;
        }
        if (type == "treadle")
            return;
        const bool compact = coordinate(entry, "title_y") > .5f;
        const auto offset = d * .493f + h * .024f;
        print(g, control["label"].toString(), centre.translated(0, compact ? offset : -offset), h * (compact ? .036f : .032f),
              space, ink, .012f);
        if (type != "rotary")
            return;
        const auto* options = control["options"].getArray();
        const auto ticks = options ? options->size() : compact ? 5 : 11;
        for (int i = 0; i < ticks; ++i)
        {
            const auto angle = (.8f * (2.0f * i / (ticks - 1) - 1.0f)) * juce::MathConstants<float>::pi;
            const auto major = options != nullptr || i % (compact ? 2 : 5) == 0;
            g.setColour(major ? ink : ink.withAlpha(.83f));
            g.drawLine(juce::Line<float>(centre.getPointOnCircumference(d * .452f, angle),
                                         centre.getPointOnCircumference(d * (major ? .496f : .476f), angle)),
                       h * (major ? .003f : .0018f));
        }
        if (options)
        {
            juce::StringArray labels;
            for (const auto& option : *options)
                labels.add(option.toString());
            print(g, labels.joinIntoString(" / "), centre.translated(0, compact ? -d * .496f - h * .013f : d * .542f),
                  h * .019f, space, ink);
        }
    }
};

/// Follow the original stage photograph vertically. Seat each plug under the
/// new sidewall, accounting for rounded edges and raised guards at the jack.
void drawConnections(Graphics& graphics, Bounds art, const juce::var& entry, const juce::Image& shell)
{
    const auto* sockets = entry["jacks"].getArray();
    if (sockets == nullptr)
        return;
    for (const auto& jack : *sockets)
    {
        const auto name = jack["sprite"].toString().replaceCharacter('.', '_');
        const auto cable = hardwareImage(name.toRawUTF8());
        if (!cable.isValid())
            continue;
        const auto x = coordinate(jack, "x");
        const auto y = coordinate(jack, "y");
        const auto left = x < .5f;
        const auto row = juce::roundToInt(y * shell.getHeight());
        const auto step = left ? 1 : -1;
        int pixel = juce::roundToInt(x * shell.getWidth());
        // Scan from just outside the nominal face up to a fully opaque side pixel.
        while (pixel >= 0 && pixel < shell.getWidth() && shell.getPixelAt(pixel, row).getAlpha() < 245)
            pixel += step;
        if (pixel < 0 || pixel >= shell.getWidth())
            continue;
        const auto edge = art.getRelativePoint(static_cast<float>(pixel) / shell.getWidth(), y);
        const auto height = art.getHeight();
        const auto width = height * cable.getBounds().toFloat().getAspectRatio() * coordinate(jack, "scale");
        const auto seat = edge.x + step * height * .006f;
        const auto sourceY = static_cast<float>(jack.getProperty("source_y", y));
        const auto top = art.getY() + (y - sourceY) * height;
        // The shadow follows the actual alpha of the elbow, strain relief and wire.
        // It is cached with the static panel and never regenerated by a knob turn.
        const Bounds lead(left ? seat - width : seat, top, width, height);
        const auto scaled =
            cable.rescaled(juce::roundToInt(width), juce::roundToInt(height), juce::Graphics::highResamplingQuality);
        {
            const juce::Graphics::ScopedSaveState state(graphics);
            graphics.setOrigin(lead.getPosition().roundToInt());
            juce::DropShadow(juce::Colours::black.withAlpha(.65f), 9, {5, 9}).drawForImage(graphics, scaled);
            graphics.drawImageAt(scaled, 0, 0);
        }
        // Cover only the barrel at the shell seam. Mirror the washer onto the opposite jack,
        // retaining the original left and right cable photographs and their vertical axes.
        {
            static const auto washer = hardwareImage("washer_jack_png");
            const juce::Graphics::ScopedSaveState state(graphics);
            if (!left)
                graphics.addTransform(juce::AffineTransform::scale(-1, 1).translated(edge.x * 2, 0));
            const auto diameter = height * .070f * coordinate(jack, "scale");
            graphics.drawImage(washer, Bounds(edge.x - diameter * .565f, edge.y - diameter * .5f, diameter * .66f, diameter),
                               juce::RectanglePlacement::stretchToFit);
        }
        if (top < art.getY())
        {
            const auto end = cable.getClippedImage(cable.getBounds().withTop(cable.getHeight() - 12));
            const auto cut = top + height - 1;
            graphics.drawImage(end, Bounds(left ? seat - width : seat, cut, width, art.getBottom() - cut),
                               juce::RectanglePlacement::stretchToFit);
        }
    }
}

/// Use the live control renderer on thumbnails, keeping neutral positions independent of presets.
void previewControl(Graphics& g, Bounds bounds, const juce::var& control)
{
    const auto type = control["type"].toString();
    const auto key = control["sprite"].toString().replaceCharacter('.', '_');
    if (type == "rotary")
        drawMountedDial(g, bounds, key, juce::MathConstants<float>::twoPi, .5f);
    else if (type == "toggle")
        drawPedalLever(g, bounds, false);
    else if (type == "treadle")
        g.drawImage(hardwareImage(key.toRawUTF8()), bounds, juce::RectanglePlacement::stretchToFit);
    else if (type == "vertical_fader")
        drawPedalFader(g, bounds.withSizeKeepingCentre(bounds.getWidth() * .78f, bounds.getWidth() * .32f));
}
} // namespace

juce::Image renderAmpPreview(const char* assetId)
{
    const auto entry = hardwareManifestEntry(assetId);
    const auto* controls = entry["controls"].getArray();
    const auto panel = hardwareImage(entry["panel"].toString().replaceCharacter('.', '_').toRawUTF8());
    if (!panel.isValid() || controls == nullptr)
        return {};
    const auto height = juce::roundToInt(360.0f / panel.getBounds().toFloat().getAspectRatio());
    auto preview = panel.rescaled(360, height, juce::Graphics::highResamplingQuality);
    Graphics g(preview);
    for (const auto& control : *controls)
    {
        const auto bounds = mount(preview.getBounds().toFloat(), control);
        if (control["type"].toString() == "toggle")
            g.drawImage(hardwareImage("amp_toggle_on_png"), bounds);
        else
            previewControl(g, bounds, control);
    }
    return preview;
}

juce::Image renderPedalArtwork(const StudioDevice& device, PedalArtwork kind, int previewHeight)
{
    if (!isPedalCategory(device.category) || device.assetId == nullptr)
        return {};
    const auto entry = hardwareManifestEntry(device.assetId);
    const bool preview = kind == PedalArtwork::preview;
    const auto file = entry[preview ? "thumbnail" : "panel"].toString();
    const auto source = hardwareImage(file.replaceCharacter('.', '_').toRawUTF8());
    const auto* crop = entry["photo_crop"].getArray();
    const auto* controls = entry["controls"].getArray();
    if (!source.isValid() || !controls || !crop || crop->size() != 4)
        return {};
    const auto resolution = static_cast<int>(hardwareManifest()["studio"]["editor_height"]);
    juce::Rectangle<int> size(
        juce::roundToInt(static_cast<float>(resolution) * source.getBounds().toFloat().getAspectRatio()), resolution);
    auto art = size.toFloat();
    if (preview)
    {
        const auto left = static_cast<float>((*crop)[0]);
        const auto top = static_cast<float>((*crop)[1]);
        const auto height = previewHeight / (static_cast<float>((*crop)[3]) - top);
        const auto width = height * static_cast<float>(entry["width"]) / static_cast<float>(entry["height"]);
        size = {0, 0, juce::roundToInt(width * (static_cast<float>((*crop)[2]) - left)), previewHeight};
        art = {-left * width, -top * height, width, height};
    }
    juce::Image composed(juce::Image::ARGB, size.getWidth(), size.getHeight(), true);
    Graphics g(composed);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    if (!preview)
    {
        // Bake a soft bench shadow once around the true silhouette, before seating the jacks.
        juce::DropShadow(juce::Colours::black.withAlpha(.85f), 17, {7, 14})
            .drawForImage(g, source.rescaled(size.getWidth(), size.getHeight(), juce::Graphics::highResamplingQuality));
        drawConnections(g, art, entry, source);
    }
    g.drawImage(source, art, juce::RectanglePlacement::stretchToFit);
    if (!preview)
    {
        for (const auto& control : *controls)
            if (control["type"].toString() == "rotary")
            {
                const auto bounds = mount(art, control);
                const auto d = bounds.getWidth();
                juce::Path base;
                base.addEllipse(bounds.reduced(.105f * d));
                juce::DropShadow(juce::Colours::black.withAlpha(.88f), juce::roundToInt(.125f * d),
                                 {juce::roundToInt(.07f * d), juce::roundToInt(.117f * d)})
                    .drawForPath(g, base);
            }
    }
    const Face plate{g, art, entry};
    plate.identity(device);
    for (const auto& control : *controls)
    {
        const auto bounds = mount(art, control);
        auto width = bounds.getWidth() * 1.23f;
        for (const auto& other : *controls)
        {
            const auto gap = std::abs(coordinate(control, "x") - coordinate(other, "x"));
            if (gap > 0 && coordinate(control, "y") == coordinate(other, "y"))
                width = std::min(width, art.getWidth() * gap * .865f);
        }
        plate.legends(control, bounds, width);
        if (preview)
            previewControl(g, bounds, control);
    }
    if (preview)
    {
        drawPedalFootswitch(g, mount(art, entry["switch"]), 0);
        drawPedalLens(g, mount(art, entry["indicator"]), false);
    }
    return composed;
}
} // namespace cyfrin::ui
