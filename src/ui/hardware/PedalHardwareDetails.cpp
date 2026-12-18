#include "ui/hardware/PedalHardwareDetails.h"
#include "ui/theme/StudioTheme.h"

#include <array>
#include <cmath>
#include <map>

namespace cyfrin::ui
{
namespace
{
using Bounds = Rectangle<float>;

/// Retain the finite control library on the painting thread across JUCE image cache timeouts.
const juce::Image& layer(const String& key)
{
    static thread_local std::map<String, juce::Image> layers;
    auto [it, inserted] = layers.try_emplace(key);
    if (inserted)
        it->second = hardwareImage(key.toRawUTF8());
    return it->second;
}

/// Cast the shadow down and right regardless of shaft angle. Coordinates are local to the fitted control.
void contact(Graphics& g, Bounds bounds)
{
    const auto d = bounds.getWidth();
    const auto c = bounds.getCentre().translated(.018f * d, .042f * d);
    juce::ColourGradient shade(juce::Colours::black.withAlpha(.8f), c, juce::Colours::transparentBlack,
                               c.translated(.49f * d, 0), true);
    shade.addColour(.76, juce::Colours::black.withAlpha(.60f));
    g.setGradientFill(shade);
    g.fillRect(bounds);
}

/// Rotate the inlay in the plane of the panel. The cap and its printed scale
/// share a centre and a circular sweep for amps and pedals.
void indicator(Graphics& g, Bounds area, const String& sprite, float angle)
{
    const auto cream = sprite == "dial_top_chicken_png";
    const auto pointer = sprite == "dial_top_pointer_png";
    const auto recess = sprite == "dial_top_recess_png";
    const auto metal = sprite == "dial_top_cap_png";
    const auto trim = sprite == "dial_top_trim_png";
    const auto fluted = sprite == "dial_top_fluted_png";
    const auto acrylic = sprite == "dial_top_acrylic_png";
    const auto darkInk = cream || metal || acrylic || sprite == "dial_top_ivory_png" || sprite == "dial_top_silver_png";
    const auto c = area.getCentre();
    const auto r = area.getWidth() * .5f;
    const auto transform = juce::AffineTransform::rotation(angle).scaled(r).translated(c.x, c.y);
    const auto pixel = 1.0f / r;
    if (cream || pointer)
    {
        const auto width = cream ? .212f : .086f;
        constexpr auto tip = .825f;
        juce::Path fin;
        fin.startNewSubPath(-.043f, -tip);
        fin.lineTo(.043f, -tip);
        fin.lineTo(width, cream ? -.12f : -.319f);
        if (cream)
        {
            fin.lineTo(.15f, .525f);
            fin.quadraticTo(0, .66f, -.15f, .525f);
        }
        fin.lineTo(-width, cream ? -.12f : -.319f);
        fin.closeSubPath();
        fin = fin.createPathWithRoundedCorners(.04f);
        fin.applyTransform(transform);
        g.setColour(juce::Colours::black.withAlpha(.6f));
        g.fillPath(fin, juce::AffineTransform::translation(.018f * r, .066f * r));
        g.setGradientFill(juce::ColourGradient(Colour(0xfffff6d8), fin.getBounds().getTopLeft(), Colour(0xffac9268),
                                               fin.getBounds().getBottomRight(), false));
        g.fillPath(fin);
        if (pointer)
        {
            g.setColour(Colour(0xe02a1c12));
            g.strokePath(fin, juce::PathStrokeType(std::max(1.2f, r * .074f)));
        }
        g.setColour(Colour(0xffffefd0));
        g.strokePath(fin, juce::PathStrokeType(r * .019f));
        if (!cream)
            return;
    }
    const auto width = std::max(pixel * 1.35f, cream ? .055f : .09f);
    // Stop the inlay on the machined face, inside the raised grip or trim ring.
    const auto tip = cream ? .624f : trim ? .61f : (metal || fluted || recess) ? .55f : .775f;
    juce::Path slot;
    slot.addRoundedRectangle(-width * .5f, -tip, width, cream ? .57f : .335f, width * .28f);
    slot.applyTransform(transform);
    g.setColour(juce::Colours::white.withAlpha(.40f));
    g.fillPath(slot, juce::AffineTransform::translation(.012f * r, .031f * r));
    if (acrylic)
    {
        g.setColour(Colour(0xffffeed7));
        g.strokePath(slot, juce::PathStrokeType(.138f * r));
    }
    g.setColour(juce::Colours::black.withAlpha(.86f));
    g.strokePath(slot, juce::PathStrokeType(std::max(.55f, r * (recess ? .066f : .032f))));
    g.setColour(darkInk ? Colour(0xff231d18) : recess ? Colour(0xffffad50) : Colour(0xfff8ebc7));
    g.fillPath(slot);
}
} // namespace

void drawMountedDial(Graphics& g, Bounds area, const String& sprite, float angle, float position)
{
    const auto key = sprite.isEmpty() ? String("dial_top_knurled_png") : sprite;
    const auto& body = layer(key);
    if (!body.isValid())
        return;
    // A vertical strip supplies complete, consistently lit square frames from minimum to maximum.
    if (body.getHeight() > body.getWidth() && body.getHeight() % body.getWidth() == 0)
    {
        const auto size = body.getWidth();
        const auto last = body.getHeight() / size - 1;
        const auto frame = juce::roundToInt(juce::jlimit(0.0f, 1.0f, position) * static_cast<float>(last));
        g.drawImage(body.getClippedImage({0, frame * size, size, size}), area);
        return;
    }
    // Reuse three sizes of the fixed, shadowed cap. The indicator remains subpixel accurate
    // even when a host changes its editor scale while a gesture is in progress.
    static thread_local std::map<String, std::array<juce::Image, 3>> dials;
    auto [it, inserted] = dials.try_emplace(key);
    auto& levels = it->second;
    if (inserted)
    {
        auto& master = levels.back();
        master = juce::Image(juce::Image::ARGB, 256, 256, true);
        juce::Graphics fixed(master);
        contact(fixed, master.getBounds().toFloat());
        fixed.drawImageAt(body, 0, 0);
        levels[0] = master.rescaled(64, 64, juce::Graphics::highResamplingQuality);
        levels[1] = master.rescaled(128, 128, juce::Graphics::highResamplingQuality);
    }
    const auto pixels = area.getWidth() * g.getInternalContext().getPhysicalPixelScaleFactor();
    g.drawImage(levels[pixels <= 64 ? 0 : pixels <= 128 ? 1 : 2], area);
    indicator(g, area, key, angle);
}

void drawPedalFootswitch(Graphics& g, Bounds area, float travel)
{
    contact(g, area);
    const auto mount = area.reduced(area.getWidth() * .063f);
    g.drawImage(layer("mount_top_seat_png"), mount);
    // Pressing reduces the gap under the plunger and shortens its cast shadow.
    const auto d = mount.getWidth() * (.618f - .045f * travel);
    const auto button = Bounds(d, d).withCentre(mount.getCentre());
    const auto offset = d * (.09f - .065f * travel);
    g.setColour(juce::Colours::black.withAlpha(.65f));
    g.fillEllipse(button.translated(offset * .6f, offset));
    g.drawImage(layer("mount_top_button_png"), button);
}

void drawPedalLens(Graphics& g, Bounds area, bool lit)
{
    if (lit)
    {
        const auto halo = area.expanded(area.getWidth() * .52f);
        g.setGradientFill(juce::ColourGradient(Colour(0x88ff6512), area.getCentre(), Colour(0x00ff7412),
                                               halo.getCentre().withX(halo.getRight()), true));
        g.fillEllipse(halo);
    }
    g.drawImage(layer("mount_top_lens_png"), area);
    // Leave the bezel and glass reflection visible in both states.
    const auto glass = area.reduced(area.getWidth() * .092f);
    juce::ColourGradient glow(Colour(0xfffff6b8), glass.getCentre(), Colour(0x00ff8010),
                              glass.getCentre().withX(glass.getRight()), true);
    glow.addColour(.52, Colour(0xffffa32b));
    if (lit)
        g.setGradientFill(glow);
    else
        g.setColour(juce::Colours::black.withAlpha(.56f));
    g.fillEllipse(glass);
}

void drawPedalLever(Graphics& g, Bounds area, bool up)
{
    // Register the nut, not the bounding box of the lever. In the two cropped
    // photographs the nut spans the lower 81% and upper 86% respectively.
    const auto width = area.getWidth() * .79f;
    const auto nutHeight = width * .866f;
    const auto height = nutHeight / (up ? .81f : .86f);
    const auto nut = Bounds(width, nutHeight).withCentre(area.getCentre());
    const auto top = up ? nut.getBottom() - height : nut.getY();
    g.drawImage(layer(up ? "mount_lever_up_png" : "mount_lever_down_png"),
                Bounds(nut.getX(), top, width, height), juce::RectanglePlacement::stretchToFit);
}

void drawPedalFader(Graphics& g, Bounds area)
{
    g.setColour(juce::Colours::black.withAlpha(.52f));
    g.fillRoundedRectangle(area.translated(0, area.getHeight() * .18f), area.getHeight() * .12f);
    g.drawImage(layer("mount_fader_png"), area, juce::RectanglePlacement::stretchToFit);
}
} // namespace cyfrin::ui
