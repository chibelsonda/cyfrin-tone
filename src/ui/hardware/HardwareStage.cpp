#include "ui/hardware/HardwareStage.h"
#include "ui/hardware/PedalArtwork.h"
#include "ui/hardware/PedalHardwareDetails.h"

#include "apps/plugin/Processor.h"
#include "features/effects/pitch/DiatonicHarmony.h"
#include "ui/hardware/StudioDevices.h"
#include "ui/components/analyzer/EqResponse.h"
#include "ui/controls/DelayTimingControls.h"
#include "ui/controls/StudioControl.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>

namespace cyfrin::ui
{
namespace
{
constexpr int harmonyKeyWidth = 92;
constexpr int freezeStateWidth = 120;

/// Opaque chassis edges, handle top and foot contacts as fractions of the full
/// source image. Cables and transparent margins are outside the measured case.
struct AmpMount
{
    float left, right, top;
    HardwareFootprint feet;
};

// In AmpModel order. Use the straight sidewalls above the jacks to avoid
// counting cables and protruding plugs as part of the chassis width.
constexpr std::array ampMounts {
    AmpMount { .036f, .964f, .043f, { .105f, .895f, .913f } }, // Vesper
    AmpMount { .049f, .953f, .001f, { .178f, .820f, .982f } }, // Harbor
    AmpMount { .049f, .953f, .083f, { .121f, .876f, .903f } }, // Sterling
    AmpMount { .036f, .963f, .131f, { .118f, .878f, .858f } }, // Fieldnote
    AmpMount { .048f, .952f, .073f, { .102f, .898f, .879f } }, // Ironwake
    AmpMount { .042f, .956f, .071f, { .123f, .876f, .898f } }, // Crownline
    AmpMount { .042f, .957f, .071f, { .106f, .888f, .900f } }, // Rookwell
    AmpMount { .045f, .955f, .064f, { .125f, .875f, .899f } }, // Northwick
    AmpMount { .039f, .959f, .097f, { .125f, .876f, .884f } }, // Loxley
    AmpMount { .042f, .957f, .089f, { .139f, .860f, .890f } }, // Juniper
    AmpMount { .043f, .957f, .074f, { .125f, .876f, .897f } }, // Orison
    AmpMount { .025f, .975f, .147f, { .146f, .853f, .899f } }, // Strata
    AmpMount { .043f, .957f, .086f, { .135f, .865f, .897f } }, // Marlow
    AmpMount { .069f, .931f, .287f, { .186f, .814f, .889f } }, // Alder
    AmpMount { .042f, .958f, .076f, { .136f, .863f, .899f } }, // Trestle
    AmpMount { .010f, .992f, .001f, { .092f, .909f, .992f } }  // Redvale
};
static_assert(ampMounts.size() == ampDevices.size());

/// Rack and panel rectangles share a scale in the 2060 × 763 frame photograph.
/// Only the length of the perforated rails adapts to the model's height.
struct AmpRack
{
    static constexpr float width = 2060.0f, height = 763.0f, shelf = 614.0f;
    static constexpr float innerLeft = 107.0f, innerRight = 1954.0f;
    Rectangle<float> frame, panel;

    /// Centre the visible chassis with 2.5% of the opening clear on either side.
    /// Keep the full source rectangle for the original control and cable anchors.
    static AmpRack fit(Rectangle<float> stage, float aspect, const AmpMount& mount)
    {
        constexpr float opening = innerRight - innerLeft;
        constexpr float gap = opening * .025f;
        constexpr float handleTop = 85.0f + 26.0f;
        const auto panelWidth = (opening - 2.0f * gap) / (mount.right - mount.left);
        const auto panelHeight = panelWidth / aspect;
        const auto rackHeight = handleTop + panelHeight * (mount.feet.base - mount.top) + height - shelf;
        const auto scale = std::min(stage.getWidth() / width, stage.getHeight() / rackHeight);
        const auto left = stage.getCentreX() - width * scale * .5f;
        const auto bottom = stage.getBottom();
        const auto seat = bottom - (height - shelf) * scale;
        const auto panelX = left + (innerLeft + gap - mount.left * panelWidth) * scale;
        return { { left, bottom - rackHeight * scale, width * scale, rackHeight * scale },
                 { panelX, seat - mount.feet.base * panelHeight * scale, panelWidth * scale, panelHeight * scale } };
    }

    /// Repeat a complete mounting hole at its original aspect ratio. Adjust the
    /// spacing by trimming plain metal on either side of the hole, never the aperture.
    void paintPosts(Graphics& g, const juce::Image& rack, float top, float bottom) const
    {
        if (bottom <= top)
            return;
        const auto scale = frame.getWidth() / width;
        constexpr float pitch = 42.0f;
        const auto count = std::max(1, juce::roundToInt((bottom - top) / (pitch * scale)));
        const auto spacing = (bottom - top) / count;
        const auto half = juce::roundToInt(spacing * .5f / scale);
        // Row 172 centres a complete pair, clear of the partly punched hole near the shelf screw.
        const auto pair = rack.getClippedImage({ 0, 172 - half, rack.getWidth(), 2 * half });
        for (int i = 0; i < count; ++i)
        {
            const auto y = std::round(top + spacing * i);
            const auto next = std::round(top + spacing * (i + 1));
            g.drawImage(pair, { frame.getX(), y, frame.getWidth(), next - y }, juce::RectanglePlacement::stretchToFit);
        }
    }

    /// Darken the recessed sides of the bay and the space behind its through-holes.
    /// The top lip casts a short shadow inside the opening, clear of the handle.
    void paintRecess(Graphics& g, float scale) const
    {
        const auto top = frame.getY() + 80.0f * scale;
        const auto bottom = frame.getBottom() - (height - shelf) * scale;
        const auto x = frame.getX() + innerLeft * scale;
        const auto right = frame.getX() + innerRight * scale;
        const auto dark = juce::Colours::black.withAlpha(.76f);
        const auto clear = juce::Colours::transparentBlack;
        for (const auto edge : { x, right })
        {
            const auto direction = edge == x ? 1.0f : -1.0f;
            const auto depth = 44.0f * scale;
            g.setGradientFill(juce::ColourGradient(dark, edge, top, clear, edge + direction * depth, top, false));
            g.fillRect(edge - depth, top, 2.0f * depth, bottom - top);
        }
        g.setGradientFill(juce::ColourGradient(dark, x, top, clear, x, top + 36.0f * scale, false));
        g.fillRect(x, top, right - x, 36.0f * scale);
    }

    /// Seat the amp on the shelf and keep the upper, middle and lower fasteners
    /// at the same scale. Shared strip boundaries prevent seams at fractional zoom.
    void paint(Graphics& g, const AmpMount& mount) const
    {
        static const auto rack = hardwareImage("amp_rack_png");
        const auto scale = frame.getWidth() / width;
        drawHardwareShadow(g, frame, { .055f, .945f, 1.0f - 34.0f * scale / frame.getHeight() });
        paintRecess(g, scale);
        const auto strip = [&](int start, int end, float y)
        {
            const auto part = rack.getClippedImage({ 0, start, rack.getWidth(), end - start });
            const auto next = std::round(y + (end - start) * scale);
            g.drawImage(part, { frame.getX(), y, frame.getWidth(), next - y }, juce::RectanglePlacement::stretchToFit);
            return next;
        };
        const auto upper = strip(0, 110, frame.getY());
        const auto lower = std::round(frame.getBottom() - (height - 584.0f) * scale);
        const auto centre = std::round((upper + lower) * .5f - 24.0f * scale);
        const auto middle = strip(312, 360, centre);
        strip(584, 763, lower);
        paintPosts(g, rack, upper, centre);
        paintPosts(g, rack, middle, lower);
        drawHardwareShadow(g, panel, mount.feet);
    }
};

/// One lead leaving the lower edge of a panel or the separate input photo.
/// Only the crop and exit tangent are retained so bypass uses the dimmed texture.
struct AmpLead
{
    Rectangle<int> section;
    float slope = 0.0f;

    /// Measure the cable centre on two nearby scan lines once on the message thread.
    /// Each half of the asset contains at most one cable reaching the bottom edge.
    static AmpLead measure(const juce::Image& source, bool right)
    {
        constexpr int distance = 11;
        if (source.getHeight() <= distance)
            return {};
        const juce::Image::BitmapData pixels(source, juce::Image::BitmapData::readOnly);
        const auto mid = pixels.width / 2;
        const auto span = [&](int row)
        {
            int first = right ? mid : 0, end = right ? pixels.width : mid;
            while (first < end && pixels.getPixelColour(first, row).getAlpha() < 128)
                ++first;
            while (end > first && pixels.getPixelColour(end - 1, row).getAlpha() < 128)
                --end;
            return Rectangle<int>(first, row, end - first, 1);
        };
        const auto tip = span(pixels.height - 1);
        const auto previous = span(pixels.height - 1 - distance);
        if (tip.isEmpty() || previous.isEmpty())
            return {};
        const auto tangent = (tip.toFloat().getCentreX() - previous.toFloat().getCentreX()) / distance;
        return { tip.expanded(3, 0).getIntersection(source.getBounds()), tangent };
    }

    /// Continue the photographed cross-section down to the stage edge. The
    /// quadratic starts tangent to the lead and ends vertical under gravity.
    void paint(Graphics& g, const juce::Image& source, Rectangle<float> bounds, float bottom) const
    {
        const auto y = bounds.getBottom() - .5f;
        if (section.isEmpty() || y >= bottom)
            return;
        const auto strip = source.getClippedImage(section);
        const auto scale = bounds.getWidth() / source.getWidth();
        const auto length = bottom - y;
        const auto x = bounds.getX() + section.getX() * scale;
        // Use short affine spans along the curve. Overlap by half a pixel to
        // cover antialiased joins at fractional editor scales.
        const auto count = std::clamp(static_cast<int>(std::ceil(std::abs(slope) * length / 5.0f)), 1, 12);
        const auto step = length / count;
        for (int i = 0; i < count; ++i)
        {
            const auto d = step * i;
            const auto offset = slope * d * (1.0f - .5f * d / length);
            const auto tangent = slope * (1.0f - (i + .5f) / count);
            const Graphics::ScopedSaveState state(g);
            g.addTransform(juce::AffineTransform::shear(tangent, 0.0f).translated(x + offset, y + d));
            g.drawImage(strip, { 0.0f, 0.0f, section.getWidth() * scale, step + .5f },
                        juce::RectanglePlacement::stretchToFit);
        }
    }
};

/// Finish of a fitted toggle lever. Shared switches use their existing sprites.
enum class LeverTip { shared, black, nickel };

/// Normalized panel position and optional sprite and legend for mounted hardware.
struct Anchor
{
    float x = 0, y = 0, width = 0, travel = 0, height = 0;
    String sprite;
    String legend;
    float legendY = 0.0f;
    LeverTip leverTip = LeverTip::shared;
    bool valid() const noexcept { return width > 0; }
    StudioControl::Style style() const noexcept
    {
        if (travel > 0)
            return StudioControl::Style::fader;
        return height > 0 ? StudioControl::Style::treadle : StudioControl::Style::rotary;
    }
    Rectangle<float> bounds(Rectangle<float> image) const noexcept
    {
        const auto pixelWidth = width * image.getWidth();
        auto pixelHeight = pixelWidth;
        if (travel > 0)
            pixelHeight = travel * image.getHeight() + static_cast<float>(2 * panelFaderHalfHeight(pixelWidth));
        else if (height > 0)
            pixelHeight = height * image.getHeight();
        return Rectangle<float>(pixelWidth, pixelHeight).withCentre({ image.getX() + x * image.getWidth(),
                                                                     image.getY() + y * image.getHeight() });
    }
};

/// Fitted panel metadata shared by the device artwork, mounted controls and input overlay.
struct PanelLayout
{
    std::array<Anchor, parameterCount> controls {};
    Anchor footswitch, indicator, inputLegend;
    String panelAsset;
    juce::Image poweredPanel;
    juce::Image toggleCollar;
    juce::Image inputConnection;
    std::array<AmpLead, 2> leads;
    juce::Point<float> plugCentre;
    float connectionWidth = 0.0f;
    bool mounted = false;
    bool drawLegends = false;
    bool numberedDials = false;
};

/// Decode a normalized panel anchor and its optional control sprite from the manifest.
Anchor readAnchor(const juce::var& value)
{
    const auto boundedCoordinate = [](const juce::var& number)
    {
        if (!number.isDouble() && !number.isInt())
            return -1.0f;
        return static_cast<float>(number);
    };
    const auto x = boundedCoordinate(value.getProperty("x", {}));
    const auto y = boundedCoordinate(value.getProperty("y", {}));
    const auto width = boundedCoordinate(value.getProperty("diameter", {}));
    const auto type = value.getProperty("type", {}).toString();
    const auto fader = type == "vertical_fader";
    const auto treadle = type == "treadle";
    const auto travel = fader ? boundedCoordinate(value.getProperty("travel", {})) : 0.0f;
    const auto height = treadle ? boundedCoordinate(value.getProperty("height", {})) : 0.0f;
    const auto fits = [](float centre, float extent) { return extent > 0 && extent * 0.5f < std::min(centre, 1 - centre); };
    if ((fader && !fits(y, travel)) || (treadle && !fits(y, height)))
        return {};
    const auto sprite = value.getProperty("sprite", {}).toString();
    const auto validWidth = treadle ? fits(x, width) : width > 0 && width < 0.3f;
    const auto legendY = boundedCoordinate(value.getProperty("legendY", {}));
    const auto tip = value.getProperty("lever_tip", {}).toString();
    auto leverTip = LeverTip::shared;
    if (tip == "black")
        leverTip = LeverTip::black;
    else if (tip == "nickel")
        leverTip = LeverTip::nickel;
    return x > 0 && x < 1 && y > 0 && y < 1 && validWidth
        ? Anchor { x, y, width, travel, height, sprite.replaceCharacter('.', '_'), value.getProperty("label", {}).toString(),
                   legendY > 0.0f && legendY < 1.0f ? legendY : 0.0f, leverTip } : Anchor {};
}

/// Load panel artwork, mounted control finishes and normalized input connection geometry.
PanelLayout readLayout(const char* assetId)
{
    PanelLayout panel;
    const auto item = hardwareManifestEntry(assetId);
    panel.drawLegends = item.getProperty("draw_legends", false);
    panel.numberedDials = item.getProperty("numbered_dials", false);
    panel.inputLegend = readAnchor(item.getProperty("input_legend", {}));
    const auto connection = item.getProperty("input_connection", {});
    if (panel.inputLegend.valid() && connection.isObject())
    {
        const auto asset = connection.getProperty("sprite", {}).toString().replaceCharacter('.', '_');
        panel.connectionWidth = static_cast<float>(connection.getProperty("width", 0.0));
        panel.plugCentre = { static_cast<float>(connection.getProperty("plugX", 0.0)),
                             static_cast<float>(connection.getProperty("plugY", 0.0)) };
        if (asset.isNotEmpty() && panel.connectionWidth > 0.0f)
            panel.inputConnection = hardwareImage(asset.toRawUTF8());
    }
    panel.indicator = readAnchor(item.getProperty("indicator", {}));
    panel.footswitch = readAnchor(item.getProperty("switch", {}));
    panel.panelAsset = item.getProperty("panel", {}).toString().replaceCharacter('.', '_');
    const auto poweredPanel = item.getProperty("powered_panel", {}).toString();
    if (poweredPanel.isNotEmpty())
        panel.poweredPanel = hardwareImage(poweredPanel.replaceCharacter('.', '_').toRawUTF8());
    const auto toggleCollar = item.getProperty("toggle_collar", {}).toString();
    if (toggleCollar.isNotEmpty())
        panel.toggleCollar = hardwareImage(toggleCollar.replaceCharacter('.', '_').toRawUTF8());
    const auto controls = item.getProperty("controls", {});
    if (const auto* mountedControls = controls.getArray())
    {
        for (const auto& control : *mountedControls)
        {
            const auto parameter = control.getProperty("parameter", {}).toString();
            const auto found = std::find_if(parameters.begin(), parameters.end(),
                [&parameter](const Parameter& entry) { return parameter == entry.id; });
            if (found != parameters.end() && (!found->toggle || control.getProperty("type", {}).toString() == "toggle"))
            {
                auto& target = panel.controls[static_cast<std::size_t>(found - parameters.begin())];
                target = readAnchor(control);
                panel.mounted = panel.mounted || target.valid();
            }
        }
    }
    return panel;
}

/// Print the registered control legends on the photographed faceplate at the current artwork scale.
void paintPanelLegends(Graphics& graphics, const PanelLayout& panel, Rectangle<float> image)
{
    const auto ink = Colour(0xff30221a);
    const auto fontHeight = image.getHeight() * 0.032f;
    const auto paint = [&](const Anchor& anchor)
    {
        if (anchor.legend.isEmpty() || anchor.legendY <= 0.0f)
            return;
        const auto width = image.getWidth() * 0.073f;
        const auto text = Rectangle<float>(width, fontHeight * 1.45f)
            .withCentre({ image.getX() + anchor.x * image.getWidth(), image.getY() + anchor.legendY * image.getHeight() });
        drawText(graphics, anchor.legend, text.toNearestInt(), fontHeight, ink, juce::Justification::centred, true);
    };
    paint(panel.inputLegend);
    for (const auto& anchor : panel.controls)
        paint(anchor);
}

/// Engrave a 0–10 scale in normalized travel using the live pointer's centre and rotation angles.
void paintNumberedDial(Graphics& graphics, juce::Slider& slider)
{
    const auto dial = slider.getLookAndFeel().getSliderLayout(slider).sliderBounds.toFloat()
        .translated(static_cast<float>(slider.getX()), static_cast<float>(slider.getY()));
    const auto centre = dial.getCentre();
    const auto diameter = std::min(dial.getWidth(), dial.getHeight());
    const auto numeralHeight = diameter * 0.19f;
    const auto stroke = std::max(0.55f, diameter * 0.020f);
    const auto angles = slider.getRotaryParameters();
    constexpr int maximumLevel = 10;
    graphics.setColour(Colour(0xff30221a));
    graphics.setFont(font(numeralHeight, true));
    for (int level = 0; level <= maximumLevel; ++level)
    {
        const auto proportion = static_cast<float>(level) / static_cast<float>(maximumLevel);
        const auto angle = juce::jmap(proportion, angles.startAngleRadians, angles.endAngleRadians);
        const juce::Point<float> radial { std::sin(angle), -std::cos(angle) };
        const auto inner = level % 5 == 0 ? 0.46f : 0.49f;
        graphics.drawLine({ centre + radial * (diameter * inner), centre + radial * (diameter * 0.55f) }, stroke);
        const auto label = Rectangle<float>(numeralHeight * 1.55f, numeralHeight * 1.25f)
            .withCentre(centre + radial * (diameter * 0.64f));
        graphics.drawText(String(level), label, juce::Justification::centred, false);
    }
}

/// Load a panel on the message thread and register cable ends against their actual source layer.
juce::Image panelArtwork(const StudioDevice& device, PanelLayout& layout)
{
    if (auto image = renderPedalArtwork(device, PedalArtwork::panel); image.isValid())
        return image;
    const auto asset = layout.panelAsset.isNotEmpty() ? layout.panelAsset : String(device.assetId) + "_panel_png";
    auto panel = hardwareImage(asset.toRawUTF8());
    if (device.effect == Effect::amp)
    {
        const auto& source = layout.inputConnection.isValid() ? layout.inputConnection : panel;
        layout.leads = { AmpLead::measure(source, false), AmpLead::measure(source, true) };
    }
    return panel;
}

/// Interactive stage switch whose fitted artwork follows the bound button state.
class PhysicalSwitch final : public juce::Button, private juce::Timer
{
public:
    /// Set up an accessible toggle and load the shared lever artwork when needed.
    PhysicalSwitch(String label, String tooltip, bool isLever = false)
        : Button(label), lever(isLever)
    {
        setClickingTogglesState(true);
        setWantsKeyboardFocus(true);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTitle(label);
        setTooltip(tooltip);
        if (lever)
        {
            off = hardwareImage("amp_toggle_off_png");
            on = hardwareImage("amp_toggle_on_png");
        }
    }

    /// Fit the switch to the panel while maintaining a hit target outside the visible hardware.
    void positionOnPanel(Rectangle<float> mount, const juce::Image& panelCollar, LeverTip tip, bool onPedal)
    {
        pedal = onPedal;
        const auto padding = static_cast<int>(hardwareManifest()["studio"]["switch_hit_padding"]);
        const auto hitBounds = mount.toNearestInt().expanded(padding);
        leverBounds = mount - hitBounds.getPosition().toFloat();
        collar = panelCollar;
        leverTip = tip;
        setBounds(hitBounds);
        repaint();
    }

    /// Paint the fitted or shared lever in its current detent and show mouse and keyboard feedback.
    void paintButton(Graphics& graphics, bool, bool down) override
    {
        const auto area = getLocalBounds().toFloat().reduced(1.5f);
        if (pedal && !lever)
            drawPedalFootswitch(graphics, leverBounds, travel);
        else if (pedal)
            drawPedalLever(graphics, leverBounds, getToggleState());
        else if (lever && leverTip != LeverTip::shared && collar.isValid())
            drawFittedLever(graphics);
        else if (lever)
        {
            drawBallPivot(graphics, leverBounds);
            graphics.drawImage(getToggleState() ? on : off, leverBounds, juce::RectanglePlacement::stretchToFit);
        }
        if (down && !pedal)
        {
            graphics.setColour(juce::Colours::black.withAlpha(0.18f));
            graphics.fillEllipse(area);
        }
        if (hasKeyboardFocus(true))
            drawHardwareFocus(graphics, area);
    }
private:
    /// Keep the steel ball centered on the bushing in both detents.
    static void drawBallPivot(Graphics& graphics, Rectangle<float> mount)
    {
        const auto diameter = mount.getWidth() * 0.24f;
        const auto ball = mount.withSizeKeepingCentre(diameter, diameter);
        const auto highlight = ball.getPosition() + juce::Point<float>(diameter * 0.34f, diameter * 0.27f);
        juce::ColourGradient steel(Colour(0xffcccdd0), highlight, Colour(0xff242529),
                                   ball.getBottomRight(), true);
        steel.addColour(0.48, Colour(0xff767a7e));
        graphics.setGradientFill(steel);
        graphics.fillEllipse(ball);
    }

    /// Composite the fixed nickel collar with a movable shaft and tip lit from the upper left.
    void drawFittedLever(Graphics& graphics) const
    {
        const auto blackTip = leverTip == LeverTip::black;
        const auto size = leverBounds.getWidth() * (blackTip ? 0.52f : 0.64f);
        const auto centre = leverBounds.getCentre();
        const auto mount = leverBounds.withSizeKeepingCentre(size, size);
        const auto shadow = mount.reduced(size * 0.10f).translated(size * 0.04f, size * 0.08f);
        juce::ColourGradient contact(juce::Colours::black.withAlpha(0.40f), shadow.getCentre(),
                                     juce::Colours::transparentBlack, shadow.getBottomRight(), true);
        graphics.setGradientFill(contact);
        graphics.fillEllipse(shadow);
        graphics.drawImage(collar, mount);
        drawBallPivot(graphics, mount);

        const auto tipCentre = centre.translated(0.0f, size * (getToggleState() ? -0.36f : 0.36f));
        const auto shaftWidth = size * 0.16f;
        const auto shaft = Rectangle<float>(centre, tipCentre).withSizeKeepingCentre(
            shaftWidth, std::abs(tipCentre.y - centre.y) + shaftWidth);
        juce::ColourGradient steel(Colour(0xff746d64), shaft.getTopLeft(), Colour(0xff3a3632), shaft.getTopRight(), false);
        steel.addColour(0.37, Colour(0xfff5eee3));
        graphics.setGradientFill(steel);
        graphics.fillRoundedRectangle(shaft, shaftWidth * 0.5f);

        const auto cap = Rectangle<float>(size * 0.27f, size * 0.20f).withCentre(tipCentre);
        juce::ColourGradient finish(blackTip ? Colour(0xff827e77) : Colour(0xfffaf2e4), cap.getTopLeft(),
                                    blackTip ? Colour(0xff171618) : Colour(0xff625950), cap.getBottomRight(), false);
        graphics.setGradientFill(finish);
        graphics.fillRoundedRectangle(cap, cap.getHeight() * 0.42f);
    }

    /// Depress the spring while held. Only user gestures move the momentary plunger.
    void buttonStateChanged() override
    {
        if (!pedal || lever)
            return;
        if (isDown())
        {
            stopTimer();
            travel = 1.0f;
            repaint();
        }
        else if (travel > 0.0f && !isTimerRunning())
            startTimerHz(60);
    }

    /// Animate the return on the message thread, independently of the latched parameter.
    void timerCallback() override
    {
        travel = std::max(0.0f, travel - 0.2f);
        if (travel == 0.0f)
            stopTimer();
        repaint();
    }

    float travel = 0.0f;
    bool pedal = false;
    bool lever;
    LeverTip leverTip = LeverTip::shared;
    juce::Image off, on, collar;
    Rectangle<float> leverBounds;
};

class NumericField final : public juce::Component
{
public:
    NumericField(const Parameter& definition, juce::RangedAudioParameter& control, const char* captionText = nullptr,
                 std::optional<float> maximum = {})
        : parameter(control), editableMaximum(maximum)
    {
        caption.setText(captionText != nullptr ? captionText : definition.name, juce::dontSendNotification);
        caption.setJustificationType(juce::Justification::centred);
        caption.setFont(font(12));
        caption.setColour(juce::Label::textColourId, secondary);
        addAndMakeVisible(caption);

        value.setTitle(String(definition.name) + " numeric value");
        value.setTooltip("Click to enter a value");
        value.setJustificationType(juce::Justification::centred);
        value.setFont(font(13));
        value.setEditable(true);
        centreEditableLabel(value);
        value.setWantsKeyboardFocus(true);
        value.setColour(juce::Label::backgroundColourId, background);
        value.setColour(juce::Label::textColourId, foreground);
        value.onTextChange = [this]
        {
            const auto entry = value.getText().trim();
            const auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&parameter);
            auto option = choice != nullptr ? choice->choices.indexOf(entry, true) : -1;
            if (dynamic_cast<const juce::AudioParameterBool*>(&parameter) != nullptr)
                option = juce::StringArray { "Off", "On" }.indexOf(entry, true);
            if (option >= 0 || (entry.containsAnyOf("0123456789") && entry.containsOnly("0123456789+-.")))
            {
                const auto parsed = option >= 0 ? static_cast<float>(option) : static_cast<float>(entry.getDoubleValue());
                if (std::isfinite(parsed))
                {
                    parameter.beginChangeGesture();
                    const auto bounded = parameter.getNormalisableRange().snapToLegalValue(editableValue(parsed));
                    parameter.setValueNotifyingHost(parameter.convertTo0to1(bounded));
                    parameter.endChangeGesture();
                }
            }
            refresh();
        };
        addAndMakeVisible(value);
        refresh();
    }

    void refresh()
    {
        if (value.isBeingEdited())
            return;
        const auto text = editableMaximum
            ? parameter.getText(parameter.convertTo0to1(editableValue(parameter.convertFrom0to1(parameter.getValue()))), 0)
            : parameter.getCurrentValueAsText();
        value.setText(text, juce::dontSendNotification);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(4, 4);
        caption.setBounds(area.removeFromTop(20));
        area.removeFromTop(4);
        value.setBounds(area.removeFromTop(25));
    }

private:
    float editableValue(float realValue) const noexcept { return std::min(realValue, editableMaximum.value_or(realValue)); }

    juce::RangedAudioParameter& parameter;
    std::optional<float> editableMaximum;
    juce::Label caption, value;
};

using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

class CaptureCalibrationPanel final : public juce::Component
{
    class Channel final : public juce::Component
    {
    public:
        Channel(Processor& processor, Slot slot, Param enabled, Param referenceLevel, const char* label)
            : toggle(parameters[index(enabled)].name),
              referenceParameter(*processor.automation().getParameter(Processor::parameterId(slot, referenceLevel))),
              reference(parameters[index(referenceLevel)], referenceParameter, label)
        {
            toggle.setClickingTogglesState(true);
            link = std::make_unique<ButtonAttachment>(processor.automation(), Processor::parameterId(slot, enabled), toggle);
            captured.setFont(font(12.0f));
            captured.setColour(juce::Label::textColourId, secondary);
            captured.setJustificationType(juce::Justification::centred);
            addAndMakeVisible(toggle);
            addAndMakeVisible(captured);
            addAndMakeVisible(reference);
        }

        float referenceDbu() const noexcept
        {
            return referenceParameter.convertFrom0to1(referenceParameter.getValue());
        }

        void refresh(std::optional<float> measurement, float offset)
        {
            toggle.setEnabled(measurement.has_value());
            reference.setEnabled(measurement.has_value());
            reference.refresh();
            const auto text = measurement
                ? "Capture " + String(*measurement, 1) + " dBu"
                    + (toggle.getToggleState() ? String::fromUTF8(" · ") + (offset > 0 ? "+" : "") + String(offset, 1) + " dB" : String())
                : String("No capture calibration");
            if (captured.getText() != text)
                captured.setText(text, juce::dontSendNotification);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(6, 0);
            toggle.setBounds(area.removeFromTop(25).reduced(7, 0));
            captured.setBounds(area.removeFromTop(19));
            reference.setBounds(area.removeFromTop(53));
        }

    private:
        juce::TextButton toggle;
        juce::Label captured;
        juce::RangedAudioParameter& referenceParameter;
        NumericField reference;
        std::unique_ptr<ButtonAttachment> link;
    };

public:
    CaptureCalibrationPanel(Processor& processor, Slot slot)
        : input(processor, slot, Param::namCalibrateInput, Param::namInputReference, "Input reference (dBu)"),
          output(processor, slot, Param::namCalibrateOutput, Param::namOutputReference, "Output reference (dBu)")
    {
        setTitle("Capture calibration");
        setOpaque(true);
        addAndMakeVisible(input);
        addAndMakeVisible(output);
        close.onClick = [this] { setVisible(false); };
        addAndMakeVisible(close);
    }

    void refresh(const NamCalibration& calibration)
    {
        input.refresh(calibration.inputDbu, calibration.inputOffset(input.referenceDbu()));
        output.refresh(calibration.outputDbu, calibration.outputOffset(output.referenceDbu()));
    }

    void paint(Graphics& graphics) override
    {
        graphics.fillAll(background);
        drawPanel(graphics, getLocalBounds());
        auto title = getLocalBounds().reduced(12, 6).removeFromTop(25);
        title.removeFromRight(70);
        drawText(graphics, "Capture calibration", title, 15.0f, foreground, juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(12, 6);
        close.setBounds(area.removeFromTop(25).removeFromRight(60));
        area.removeFromTop(5);
        input.setBounds(area.removeFromLeft(area.getWidth() / 2));
        output.setBounds(area);
    }

private:
    Channel input, output;
    juce::TextButton close { "Done" };
};
} // namespace

/// Projects the selected device's artwork and binds its controls to the slot's automation state.
class HardwareStage::DeviceView final : public juce::Component
{
    struct MountedToggle
    {
        MountedToggle(Param id, const char* label, const char* tooltip) : param(id), button(label, tooltip, true) {}

        Param param;
        PhysicalSwitch button;
        std::unique_ptr<juce::ParameterAttachment> attachment;
    };

public:
    /// Construct the device controls and their message-thread attachments for one rack slot.
    DeviceView(HardwareStage& parent, Slot slot)
        : processor(parent.processor), artwork(parent.artwork), deviceSlot(slot), name(slotTitle(slot)), description(studioDevice(slot).stageDescription),
          layout(readLayout(studioDevice(slot).assetId)),
          panelArt(panelArtwork(studioDevice(slot), layout))
    {
        setTitle(name + " " + description);
        parametersButton.setTitle("Show precise numeric parameter controls");
        parametersButton.setClickingTogglesState(true);
        parametersButton.onClick = [&parent, this] { parent.setPrecision(parametersButton.getToggleState()); };
        addAndMakeVisible(parametersButton);
        addAndMakeVisible(enable);
        enable.setTitle("Enable or bypass " + name);
        enable.setTooltip("Enable or bypass " + name);
        enable.setClickingTogglesState(true);
        const auto effect = static_cast<std::size_t>(effectOf(slot));
        const auto switchId = Processor::parameterId(slot, effectSwitches[effect]);
        enableLink = std::make_unique<ButtonAttachment>(processor.automation(), switchId, enable);
        const auto control = oversamplingParameterFor(effectOf(slot));
        if (const auto choices = oversamplingChoicesFor(control); !choices.empty())
        {
            oversampling.setTitle(effectOf(slot) == Effect::amp ? "Circuit amp oversampling"
                                                               : slotTitle(primarySlot(effectOf(slot))) + " oversampling");
            oversampling.setTooltip("Choose the nonlinear processing rate for this slot.");
            for (std::size_t i = 0; i < choices.size(); ++i)
                oversampling.addItem(String::fromUTF8(choices[i]), static_cast<int>(i + 1));
            addChildComponent(oversampling);
            oversamplingLink = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                processor.automation(), Processor::parameterId(slot, control), oversampling);
        }
        const auto showsBoost = effectOf(slot) == Effect::guitarSustainer;
        const auto showsHiss = effectOf(slot) == Effect::noiseSuppressor;
        const auto showsExpansion = effectOf(slot) == Effect::expander;
        const auto showsLimiting = effectOf(slot) == Effect::limiter;
        if (showsBoost || showsHiss || showsExpansion || showsLimiting
            || effectOf(slot) == Effect::opticalCompressor || effectOf(slot) == Effect::fetCompressor)
        {
            if (showsBoost)
            {
                dynamicsReading.setTitle("Sustain boost");
                dynamicsReading.setTooltip("Sustain boost before Level");
                dynamicsUnit = " dB Boost";
            }
            else if (showsHiss)
            {
                dynamicsReading.setTitle("Hiss reduction");
                dynamicsReading.setTooltip("Attenuation in the high-frequency shelf");
                dynamicsUnit = " dB Hiss";
            }
            else
            {
                dynamicsReading.setTitle("Gain reduction");
                if (showsExpansion)
                    dynamicsReading.setTooltip("Attenuation applied to quiet signals");
                else if (showsLimiting)
                    dynamicsReading.setTooltip("Stereo peak gain reduction");
                else
                    dynamicsReading.setTooltip("Gain reduction before Mix and Makeup");
            }
            dynamicsReading.setColour(juce::Label::textColourId, secondary);
            dynamicsReading.setFont(font(11.0f));
            dynamicsReading.setJustificationType(juce::Justification::centred);
            dynamicsReading.setText(String("0.0") + dynamicsUnit, juce::dontSendNotification);
            addAndMakeVisible(dynamicsReading);
        }
        const auto isAmp = effectOf(slot) == Effect::amp;
        if (isAmp || effectOf(slot) == Effect::convolutionReverb)
        {
            assetButton.setButtonText(isAmp ? "Capture" : "IR");
            assetButton.setTitle((isAmp ? "Neural capture options for " : "Impulse response options for ") + name);
            assetButton.onClick = [&parent, this]
            {
                if (parent.onAssetMenu)
                    parent.onAssetMenu(deviceSlot, assetButton);
            };
            addAndMakeVisible(assetButton);
            assetStatus.setTitle(isAmp ? "Current amp model" : "Current reverb impulse response");
            assetStatus.setColour(juce::Label::textColourId, secondary);
            assetStatus.setFont(font(12.0f));
            assetStatus.setMinimumHorizontalScale(0.8f);
            addAndMakeVisible(assetStatus);
        }
        if (isAmp)
        {
            addChildComponent(ampPower);
            powerLink = std::make_unique<ButtonAttachment>(processor.automation(), switchId, ampPower);
        }
        else if (layout.footswitch.valid())
        {
            addChildComponent(footswitch);
            const auto holdsAudio = effectOf(slot) == Effect::freeze;
            powerLink = std::make_unique<ButtonAttachment>(processor.automation(),
                holdsAudio ? Processor::parameterId(slot, Param::freezeHold) : switchId, footswitch);
            if (holdsAudio)
            {
                footswitch.setTitle("Freeze hold");
                footswitch.setTooltip("Capture a note or chord. Click again to release it.");
                freezeStatus.setTitle("Freeze status");
                freezeStatus.setFont(font(12.0f));
                freezeStatus.setJustificationType(juce::Justification::centredRight);
                freezeStatus.setColour(juce::Label::textColourId, secondary);
                addAndMakeVisible(freezeStatus);
            }
        }
        if (const auto delayTiming = delayTimingFor(effectOf(slot)))
        {
            timing = std::make_unique<DelayTimingControls>(processor, slot, *delayTiming);
            addAndMakeVisible(*timing);
        }
        if (effectOf(slot) == Effect::harmonizer)
        {
            harmonyKey.setTitle("Harmony key");
            for (std::size_t i = 0; i < harmonyKeys.size(); ++i)
                harmonyKey.addItem("Key " + String(harmonyKeys[i]), static_cast<int>(i) + 1);
            addAndMakeVisible(harmonyKey);
            harmonyKeyLink = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                processor.automation(), Processor::parameterId(slot, Param::harmonyKey), harmonyKey);
        }
        if (effectOf(slot) == Effect::equalizer || effectOf(slot) == Effect::toneStackEq
            || effectOf(slot) == Effect::highPass || effectOf(slot) == Effect::lowPass
            || effectOf(slot) == Effect::wah || effectOf(slot) == Effect::autoWah || effectOf(slot) == Effect::envelopeFilter
            || effectOf(slot) == Effect::resonantFilter || effectOf(slot) == Effect::acousticSimulator)
            response = std::make_unique<EqResponse>(processor, slot);
        else if (effectOf(slot) == Effect::graphicEq)
            response = std::make_unique<EqResponse>(processor, slot, GraphicEqualizer::bands, GraphicEqualizer::q,
                                                    EqResponse::Axis { 45.0, 10000.0, -24, 24 });
        else if (effectOf(slot) == Effect::tenBandEq)
            response = std::make_unique<EqResponse>(processor, slot, TenBandEqualizer::bands, TenBandEqualizer::q,
                                                    EqResponse::Axis { 22.0, 20000.0, -30, 30 });
        if (response != nullptr)
            addAndMakeVisible(*response);
        const auto controls = effectControls[effect];
        for (auto& toggle : mountedToggles)
        {
            const auto isAmpControl = isAmp && std::ranges::any_of(ampModelControls,
                [&toggle](const auto& binding) { return binding.first == toggle.param; });
            const auto isEffectControl = toggle.param >= controls.first && toggle.param <= controls.last;
            const auto wideChorus = effectOf(slot) == Effect::redvaleChorus && toggle.param == Param::redvaleChorusWide;
            if (!isAmpControl && !isEffectControl && !wideChorus)
                continue;

            addChildComponent(toggle.button);
            auto& parameter = *processor.automation().getParameter(Processor::parameterId(slot, toggle.param));
            toggle.attachment = std::make_unique<juce::ParameterAttachment>(parameter, [&toggle](float value)
            {
                toggle.button.setToggleState(value >= 0.5f, juce::dontSendNotification);
            });
            toggle.button.onClick = [&toggle]
            {
                toggle.attachment->setValueAsCompleteGesture(toggle.button.getToggleState() ? 1.0f : 0.0f);
            };
            toggle.attachment->sendInitialUpdate();
        }
        const auto addNumeric = [this, slot](Param param)
        {
            const auto i = index(param);
            auto field = std::make_unique<NumericField>(parameters[i],
                *processor.automation().getParameter(Processor::parameterId(slot, param)), nullptr,
                param == Param::adaptiveGateMode ? std::optional { 1.0f } : std::nullopt);
            addChildComponent(*field);
            numeric[i] = std::move(field);
        };
        if (isAmp)
        {
            for (const auto param : { Param::namInput, Param::namOutput })
                addNumeric(param);
            calibrationPanel = std::make_unique<CaptureCalibrationPanel>(processor, slot);
            addChildComponent(*calibrationPanel);
            calibrationButton.setTitle("Capture calibration");
            calibrationButton.onClick = [this]
            {
                calibrationPanel->setVisible(!calibrationPanel->isVisible());
                if (calibrationPanel->isVisible())
                {
                    calibrationPanel->toFront(false);
                    calibrationPanel->refresh(processor.assetStatus(deviceSlot).calibration);
                }
            };
            addChildComponent(calibrationButton);
            a2SizeLabel.setText("A2 size", juce::dontSendNotification);
            a2SizeLabel.setFont(font(12.0f));
            a2SizeLabel.setJustificationType(juce::Justification::centred);
            a2SizeLabel.setColour(juce::Label::textColourId, secondary);
            addChildComponent(a2SizeLabel);
            a2Size.setTitle("A2 capture size");
            a2Size.setTooltip("Choose the model used by this amp slot.");
            a2Size.addItem("Standard", 1);
            a2Size.addItem("Nano", 2);
            a2Size.onChange = [this]
            {
                processor.selectA2Size(deviceSlot, a2Size.getSelectedId() == 2 ? NamA2Size::nano : NamA2Size::standard);
            };
            addChildComponent(a2Size);
        }
        const auto addControl = [&](Param param)
        {
            if (mountedToggleFor(param) != nullptr)
            {
                addNumeric(param);
                return;
            }

            const auto i = index(param);
            const auto& anchor = layout.controls[i];
            const auto style = anchor.style();
            auto control = std::make_unique<StudioControl>(parameters[i], style,
                                                           style == StudioControl::Style::treadle ? anchor.sprite : String {});
            const auto id = Processor::parameterId(slot, param);
            addChildComponent(control->title);
            addChildComponent(control->slider);
            control->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.automation(), id, control->slider);
            mountedControls[i] = std::move(control);
            addNumeric(param);
        };
        for (auto i = index(controls.first); i <= index(controls.last); ++i)
            if (i != index(Param::harmonyKey) && i != index(Param::spectralSuppressorLearn))
            {
                addControl(static_cast<Param>(i));
                ++controlCount;
            }
        if (isAmp)
            for (const auto& [param, model] : ampModelControls)
                addControl(param);
        if (effectOf(slot) == Effect::redvaleChorus)
        {
            addControl(Param::redvaleChorusWide);
            ++controlCount;
        }
        if (effectOf(slot) == Effect::expander)
        {
            addControl(Param::expanderKnee);
            ++controlCount;
        }
        if (effectOf(slot) == Effect::pingPong)
        {
            addControl(Param::pingPongPairs);
            ++controlCount;
        }
        refresh();
    }

    /// Keep attachments alive across selections without retaining two full-size surfaces per visited pedal.
    void setPanelLoaded(bool loaded)
    {
        const auto& device = studioDevice(deviceSlot);
        if (!isPedalCategory(device.category))
            return;
        if (!loaded)
        {
            panelArt = {};
            artwork = {};
        }
        else if (!panelArt.isValid())
            panelArt = panelArtwork(device, layout);
    }

    void setPrecision(bool showValues)
    {
        parametersButton.setToggleState(showValues, juce::dontSendNotification);
        resized();
        repaint();
    }

    void refresh()
    {
        if (timing != nullptr)
            timing->refresh();
        if (assetButton.isVisible())
        {
            if (effectOf(deviceSlot) == Effect::amp)
            {
                const auto model = processor.ampModel(deviceSlot);
                if (model != shownAmp)
                {
                    shownAmp = model;
                    const auto& device = studioDevice(deviceSlot, model);
                    name = slotTitle(deviceSlot, model);
                    setTitle(name + " " + device.stageDescription);
                    layout = readLayout(device.assetId);
                    panelArt = panelArtwork(device, layout);
                    resized();
                    repaint();
                }
            }
            auto asset = processor.assetStatus(deviceSlot);
            auto& message = asset.message;
            if (message.startsWith("Circuit model"))
                message = name + String::fromUTF8(" · ") + message;
            if (assetStatus.getText() != message)
            {
                assetStatus.setText(message, juce::dontSendNotification);
                assetStatus.setTooltip(message);
            }
            const auto showCaptureTrims = asset.custom && effectOf(deviceSlot) == Effect::amp;
            const auto showA2Size = showCaptureTrims && asset.canSelectA2Size;
            if (showA2Size)
            {
                // Show the active model while the worker prepares the selection.
                a2Size.setSelectedId(asset.a2Size == NamA2Size::nano ? 2 : 1, juce::dontSendNotification);
                a2Size.setEnabled(!asset.loading);
            }
            if (usingCapture != showCaptureTrims || showingA2Size != showA2Size)
            {
                usingCapture = showCaptureTrims;
                showingA2Size = showA2Size;
                if (!usingCapture && calibrationPanel != nullptr)
                    calibrationPanel->setVisible(false);
                resized();
                repaint();
            }
            if (calibrationPanel != nullptr && calibrationPanel->isVisible())
                calibrationPanel->refresh(asset.calibration);
        }
        const auto enabled = enable.getToggleState();
        if (enabled != active)
        {
            active = enabled;
            enable.setButtonText(active ? "Enabled" : "Bypassed");
            repaint();
        }
        if (freezeStatus.isVisible())
        {
            const auto state = processor.freezeState(deviceSlot);
            const auto text = String(Freeze::stateName(state));
            if (freezeStatus.getText() != text)
            {
                freezeStatus.setText(text, juce::dontSendNotification);
                holdingFreeze = state == Freeze::State::holding;
                repaint();
            }
        }
        if (dynamicsReading.isVisible())
        {
            const auto measured = enabled ? processor.dynamicsMeterDb(deviceSlot) : 0.0f;
            const auto rounded = std::round(measured * 10.0f) * 0.1f;
            if (rounded != dynamicsDb)
            {
                dynamicsDb = rounded;
                dynamicsReading.setText(String(dynamicsDb, 1) + dynamicsUnit, juce::dontSendNotification);
                repaint(dynamicsTrack);
            }
        }
        if (response != nullptr)
            response->update(processor.displaySampleRate(), enabled);
        for (std::size_t i = 0; i < mountedControls.size(); ++i)
        {
            if (numeric[i] == nullptr)
                continue;
            const auto available = response == nullptr || response->available(static_cast<Param>(i));
            numeric[i]->setEnabled(available);
            if (numeric[i]->isVisible())
                numeric[i]->refresh();
            if (mountedControls[i] != nullptr && physical())
            {
                auto& slider = mountedControls[i]->slider;
                slider.setEnabled(available);
                slider.setAlpha(available ? 1.0f : 0.55f);
                slider.setTooltip(String(parameters[i].name) + (available
                    ? " · " + slider.getTextFromValue(slider.getValue())
                    : " · Unavailable at the current sample rate"));
            }
        }
    }

    /// Crop the walnut surface to the stage without stretching the grain or painting across the toolbar.
    void paintBackdrop(Graphics& graphics) const
    {
        if (!isPedalCategory(studioDevice(deviceSlot).category))
            return drawHardwareBackdrop(graphics, stage.toFloat());
        static const auto walnut = hardwareImage("walnut_png");
        const juce::Graphics::ScopedSaveState clip(graphics);
        graphics.reduceClipRegion(stage);
        graphics.drawImage(walnut, stage.toFloat(), juce::RectanglePlacement::centred
                                                       | juce::RectanglePlacement::fillDestination);
    }

    /// Paint the panel, fitted input connection, engraved scales and pilot light over the selected surface.
    void paint(Graphics& graphics) override
    {
        drawPanel(graphics, getLocalBounds());
        drawChrome(graphics, getLocalBounds().withHeight(stage.getY()), false);
        if (dynamicsReading.isVisible())
        {
            const auto track = dynamicsTrack.toFloat();
            graphics.setColour(inactive);
            graphics.fillRoundedRectangle(track, 1.5f);
            graphics.setColour(accent);
            graphics.fillRoundedRectangle(track.withWidth(track.getWidth() * std::min(dynamicsDb / 24.0f, 1.0f)), 1.5f);
        }
        drawText(graphics, name, titleBounds, 19.0f, foreground, juce::Justification::centredLeft, true);

        paintBackdrop(graphics);
        const auto art = artwork.forDisplay(displayedArt(), active);
        if (art.isValid())
        {
            const Graphics::ScopedSaveState stageClip(graphics);
            graphics.reduceClipRegion(stage);
            if (!rack.frame.isEmpty())
            {
                rack.paint(graphics, ampMounts[index(shownAmp)]);
                if (!layout.inputConnection.isValid())
                    for (const auto& lead : layout.leads)
                        lead.paint(graphics, art, imageBounds, stage.getBottom());
            }
            graphics.drawImage(art, imageBounds, juce::RectanglePlacement::stretchToFit);
            if (physical() && layout.inputConnection.isValid())
            {
                // Align the plug's centre in its transparent sprite to the socket on the faceplate.
                const auto plug = layout.inputLegend.bounds(imageBounds).getCentre();
                const auto width = imageBounds.getWidth() * layout.connectionWidth;
                const auto height = width / layout.inputConnection.getBounds().toFloat().getAspectRatio();
                const auto bounds = Rectangle<float>(plug.x - layout.plugCentre.x * width,
                                                     plug.y - layout.plugCentre.y * height, width, height);
                const auto cable = inputArtwork.forDisplay(layout.inputConnection, active);
                for (const auto& lead : layout.leads)
                    lead.paint(graphics, cable, bounds, stage.getBottom());
                graphics.drawImage(cable, bounds);
            }
            if (layout.drawLegends && physical())
                paintPanelLegends(graphics, layout, imageBounds);
            if (layout.numberedDials && physical())
                for (const auto& control : mountedControls)
                    if (control != nullptr && control->slider.isVisible()
                        && control->slider.getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag)
                        paintNumberedDial(graphics, control->slider);
            const auto lit = active && (!freezeStatus.isVisible() || holdingFreeze);
            if (layout.indicator.valid() && isPedalCategory(studioDevice(deviceSlot).category))
                drawPedalLens(graphics, layout.indicator.bounds(imageBounds), lit);
            else if (lit && layout.indicator.valid())
            {
                const auto light = layout.indicator.bounds(imageBounds);
                graphics.setGradientFill(juce::ColourGradient(Colour(0xffff943b).withAlpha(0.44f), light.getCentre(),
                    Colour(0xffff943b).withAlpha(0.0f), light.getTopLeft(), true));
                graphics.fillEllipse(light.expanded(light.getWidth() * 0.46f));
                graphics.setColour(Colour(0xffffc98c));
                graphics.fillEllipse(light.reduced(light.getWidth() * 0.20f));
            }
        }
    }

    /// Keep controls inset within the header and fit mounted hardware to the full-width stage.
    void resized() override
    {
        auto area = getLocalBounds();
        auto toolbar = area.removeFromTop(headerHeight()).reduced(7, 0);
        enable.setBounds(toolbar.removeFromRight(92).withSizeKeepingCentre(92, 30));
        if (assetButton.isVisible())
        {
            toolbar.removeFromRight(6);
            const auto buttonWidth = effectOf(deviceSlot) == Effect::amp ? 72 : 42;
            assetButton.setBounds(toolbar.removeFromRight(buttonWidth).withSizeKeepingCentre(buttonWidth, 30));
        }
        toolbar.removeFromRight(6);
        parametersButton.setBounds(toolbar.removeFromRight(88).withSizeKeepingCentre(88, 30));
        const auto showOversampling = oversamplingLink != nullptr && !usingCapture;
        oversampling.setVisible(showOversampling);
        if (showOversampling)
        {
            constexpr int choiceWidth = 128, gap = 6;
            const auto minimumTitleWidth = assetStatus.isVisible() ? 205 : 100;
            auto choiceRow = toolbar.getWidth() < choiceWidth + gap + minimumTitleWidth
                ? area.removeFromTop(headerHeight()).reduced(7, 0) : toolbar.removeFromRight(choiceWidth + gap);
            oversampling.setBounds(choiceRow.removeFromRight(choiceWidth).withSizeKeepingCentre(choiceWidth, 28));
        }
        if (timing != nullptr)
        {
            const auto timingWidth = timing->preferredWidth();
            constexpr int minimumTitleWidth = 112;
            constexpr int timingGap = 6;
            auto timingRow = toolbar.getWidth() < timingWidth + minimumTitleWidth + timingGap
                ? area.removeFromTop(headerHeight()) : toolbar.removeFromRight(timingWidth + timingGap);
            timing->setBounds(timingRow.removeFromRight(timingWidth));
        }
        if (harmonyKeyLink)
        {
            toolbar.removeFromRight(6);
            harmonyKey.setBounds(toolbar.removeFromRight(harmonyKeyWidth).withSizeKeepingCentre(harmonyKeyWidth, 28));
        }
        if (freezeStatus.isVisible())
        {
            toolbar.removeFromRight(6);
            freezeStatus.setBounds(toolbar.removeFromRight(freezeStateWidth));
        }
        if (dynamicsReading.isVisible())
        {
            toolbar.removeFromRight(8);
            auto meter = toolbar.removeFromRight(100).withSizeKeepingCentre(100, 24);
            dynamicsReading.setBounds(meter.removeFromTop(18));
            dynamicsTrack = meter.removeFromTop(3).reduced(16, 0);
        }
        titleBounds = toolbar.withTrimmedLeft(5).withTrimmedRight(9);
        if (assetStatus.isVisible())
        {
            auto statusBounds = titleBounds;
            titleBounds = statusBounds.removeFromLeft(128);
            assetStatus.setBounds(statusBounds);
        }
        const auto precision = parametersButton.getToggleState();
        const auto module = effectOf(deviceSlot);
        const auto wrappedControls = module >= Effect::standardGate && module <= Effect::spectralSuppressor
                                  && (precision || !physical());
        const auto rowCapacity = std::max(2, area.getWidth() / 78);
        const auto rowCount = wrappedControls ? (controlCount + rowCapacity - 1) / rowCapacity : 1;
        const auto controlsPerRow = (controlCount + rowCount - 1) / rowCount;
        const auto shelfRowHeight = isCompact() ? 58 : 65;
        auto shelf = (precision || !physical()) ? area.removeFromBottom(rowCount * shelfRowHeight).reduced(7, 0) : Rectangle<int>();
        const auto numericShelf = shelf;
        stage = area;
        auto hardwareBounds = stage;
        if (response != nullptr)
        {
            hardwareBounds = stage.withSizeKeepingCentre(std::min(stage.getWidth(), stage.getHeight() * 2 + 160),
                                                         stage.getHeight());
            auto plotBounds = hardwareBounds.removeFromRight(std::min(360, hardwareBounds.getWidth() * 44 / 100));
            plotBounds = plotBounds.reduced(9, 14);
            response->setBounds(plotBounds.withSizeKeepingCentre(plotBounds.getWidth(), std::min(226, plotBounds.getHeight())));
        }

        const auto& art = displayedArt();
        const auto insetX = static_cast<float>(std::clamp(stage.getWidth() / 80, 3, 16));
        const auto insetY = static_cast<float>(std::clamp(stage.getHeight() / 65, 2, 8));
        imageBounds = hardwareBounds.toFloat().reduced(insetX, 0.0f).withTrimmedTop(insetY);
        rack = {};
        if (art.isValid() && effectOf(deviceSlot) == Effect::amp && !stage.isEmpty())
        {
            rack = AmpRack::fit(stage.toFloat(), art.getBounds().toFloat().getAspectRatio(), ampMounts[index(shownAmp)]);
            imageBounds = rack.panel;
        }
        else if (art.isValid())
        {
            const auto dimensions = art.getBounds().toFloat();
            const juce::RectanglePlacement fit(juce::RectanglePlacement::xMid | juce::RectanglePlacement::yBottom);
            imageBounds = dimensions.transformedBy(fit.getTransformToFit(dimensions, imageBounds));
        }

        const auto placeSwitch = [&](PhysicalSwitch& control, const Anchor& anchor, bool visible)
        {
            control.setVisible(visible && anchor.valid());
            if (control.isVisible())
                control.positionOnPanel(anchor.bounds(imageBounds), layout.toggleCollar, anchor.leverTip,
                                        isPedalCategory(studioDevice(deviceSlot).category));
        };
        placeSwitch(footswitch, layout.footswitch, physical());
        placeSwitch(ampPower, layout.controls[index(Param::ampOn)], panelArt.isValid());
        for (auto& toggle : mountedToggles)
            placeSwitch(toggle.button, layout.controls[index(toggle.param)], physical() && toggle.attachment != nullptr);

        const auto isAmp = effectOf(deviceSlot) == Effect::amp;
        const auto extraCount = isAmp ? std::ranges::count_if(ampModelControls,
            [this](const auto& binding) { return ampModelUsesControl(binding, shownAmp); }) : 0;
        const auto visibleControls = usingCapture ? 3 + static_cast<int>(showingA2Size) : controlCount + static_cast<int>(extraCount);
        const auto width = std::min(104, shelf.getWidth() / visibleControls);
        shelf = shelf.withSizeKeepingCentre(width * visibleControls, shelf.getHeight());
        for (const auto param : { Param::namInput, Param::namOutput })
            if (auto* field = numeric[index(param)].get())
            {
                field->setVisible(usingCapture);
                if (usingCapture)
                    field->setBounds(shelf.removeFromLeft(width));
            }
        a2Size.setVisible(showingA2Size);
        a2SizeLabel.setVisible(showingA2Size);
        if (showingA2Size)
        {
            auto sizeRow = shelf.removeFromLeft(width).reduced(4, 4);
            a2SizeLabel.setBounds(sizeRow.removeFromTop(20));
            sizeRow.removeFromTop(4);
            a2Size.setBounds(sizeRow.removeFromTop(25));
        }
        if (calibrationPanel != nullptr)
        {
            calibrationButton.setVisible(usingCapture);
            if (usingCapture)
            {
                constexpr int calibrationHeight = 143;
                calibrationButton.setBounds(shelf.removeFromLeft(width).withSizeKeepingCentre(width - 8, 28));
                auto panelArea = stage;
                if (panelArea.getHeight() < calibrationHeight)
                    panelArea.setBottom(getHeight());
                calibrationPanel->setBounds(panelArea.withSizeKeepingCentre(std::min(panelArea.getWidth(), 404),
                                                                            std::min(panelArea.getHeight(), calibrationHeight)));
            }
        }
        auto numericPosition = 0;
        for (std::size_t i = 0; i < mountedControls.size(); ++i)
        {
            auto& control = mountedControls[i];
            const auto* toggle = mountedToggleFor(static_cast<Param>(i));
            if (numeric[i] == nullptr || (control == nullptr && toggle == nullptr))
                continue;
            const auto anchor = layout.controls[i];
            const auto relevant = !isAmp || i < index(Param::ampDepth)
                || std::ranges::any_of(ampModelControls, [i, this](const auto& binding)
                   { return index(binding.first) == i && ampModelUsesControl(binding, shownAmp); });
            const auto mounted = toggle != nullptr ? toggle->button.isVisible() : relevant && physical() && anchor.valid();
            if (control != nullptr)
            {
                control->show(mounted);
                if (mounted)
                {
                    // Amp model changes reuse these controls with new faceplate anchors.
                    if (control->slider.getProperties().set("panelKnob", anchor.sprite))
                        control->slider.repaint();
                    control->mount(anchor.bounds(imageBounds).toNearestInt());
                }
            }
            const auto showField = relevant && !usingCapture
                && (precision || (i == index(Param::pingPongPairs) ? !physical() : !mounted));
            numeric[i]->setVisible(showField);
            if (showField)
            {
                if (wrappedControls)
                {
                    const auto row = numericPosition / controlsPerRow;
                    const auto column = numericPosition % controlsPerRow;
                    const auto columns = std::min(controlsPerRow, controlCount - row * controlsPerRow);
                    const auto fieldWidth = std::min(104, numericShelf.getWidth() / columns);
                    const auto x = numericShelf.getCentreX() - (columns * fieldWidth) / 2 + column * fieldWidth;
                    numeric[i]->setBounds(x, numericShelf.getY() + row * shelfRowHeight, fieldWidth, shelfRowHeight);
                    ++numericPosition;
                }
                else
                    numeric[i]->setBounds(shelf.removeFromLeft(width));
            }
        }
    }

private:
    const MountedToggle* mountedToggleFor(Param param) const noexcept
    {
        const auto found = std::ranges::find(mountedToggles, param, &MountedToggle::param);
        return found == mountedToggles.end() ? nullptr : &*found;
    }

    bool isCompact() const noexcept { return getHeight() < 300; }
    int headerHeight() const noexcept { return isCompact() ? 34 : 38; }
    bool physical() const noexcept { return !usingCapture && layout.mounted && panelArt.isValid(); }
    /// The stage and preview share one faceplate. Only powered valves supply a second exposure.
    const juce::Image& displayedArt() const noexcept
    {
        if (active && layout.poweredPanel.isValid())
            return layout.poweredPanel;
        return panelArt;
    }

    Processor& processor;
    HardwareArtwork& artwork;
    HardwareArtwork inputArtwork;
    Slot deviceSlot;
    AmpModel shownAmp = AmpModel::vesper;
    String name, description;
    PanelLayout layout;
    juce::Image panelArt;
    juce::TextButton enable { "Enabled" };
    juce::TextButton parametersButton { "Parameters" };
    juce::TextButton assetButton;
    juce::TextButton calibrationButton { "Calibration" };
    juce::ComboBox a2Size;
    juce::Label a2SizeLabel;
    std::unique_ptr<CaptureCalibrationPanel> calibrationPanel;
    juce::Label assetStatus, dynamicsReading, freezeStatus;
    bool holdingFreeze = false;
    PhysicalSwitch footswitch { "Effect footswitch", "Enable or bypass this effect" };
    PhysicalSwitch ampPower { "Amp Power", "Switch this amplifier on or off", true };
    std::array<MountedToggle, 24> mountedToggles {{
        { Param::ampBright, "Bright", "Switch the Sterling Bright circuit on or off" },
        { Param::ampTight, "Tight", "Reduce low frequencies before the Ironwake gain stages" },
        { Param::ampChime, "Chime", "Lift high frequencies before the Crownline gain stage" },
        { Param::ampBoost, "Boost", "Increase drive after the Rookwell channel blend" },
        { Param::ampLead, "Lead", "Add preamp gain and tighten the bass on Northwick" },
        { Param::ampCascade, "Cascade", "Engage an additional preamp saturation stage on Loxley" },
        { Param::ampFat, "Fat", "Boost the low mids before the Juniper gain stage" },
        { Param::ampSilk, "Silk", "Soften the high frequencies before the Orison driver stage" },
        { Param::ampContour, "Contour", "Reduce low-mid frequencies after the Strata power stage" },
        { Param::ampPad, "Pad", "Attenuate the Marlow input by 6 dB" },
        { Param::ampNotch, "Notch", "Enable the Alder sweepable notch filter" },
        { Param::ampDeep, "Deep", "Boost the Trestle low end around 47 Hz" },
        { Param::redvaleOverdrive, "Overdrive channel", "Switch between Redvale Normal and Overdrive" },
        { Param::redvaleBright, "Normal bright", "Lift high frequencies on the Redvale Normal channel" },
        { Param::redvaleCrunch, "Normal crunch", "Add clipping to the Redvale Normal channel" },
        { Param::redvaleStandby, "Standby", "Mute the Redvale amplifier output while keeping it enabled" },
        { Param::redvaleChorusWide, "Wide", "Expand the depth range to 7.3 ms, leaving at least 1 ms of delay" },
        { Param::redvaleDriveTwoPeak, "Hi Peak", "Engage the Drive II peak voicing" },
        { Param::phaseInvertLeft, "Invert left polarity", "Reverse the polarity of the left channel" },
        { Param::phaseInvertRight, "Invert right polarity", "Reverse the polarity of the right channel" },
        { Param::studioGateLookahead, "3 ms Lookahead", "Delay audio by 3 ms so the gate can react before it arrives" },
        { Param::adaptiveGateFreeze, "Freeze floor", "Keep the current noise floor estimate" },
        { Param::adaptiveGateMode, "Adaptive mode", "Switch between the manual threshold and automatic noise tracking" },
        { Param::spectralSuppressorFreeze, "Freeze noise profile", "Keep the current four-band noise estimate" }
    }};
    std::unique_ptr<DelayTimingControls> timing;
    juce::ComboBox oversampling;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversamplingLink;
    juce::ComboBox harmonyKey;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> harmonyKeyLink;
    std::unique_ptr<EqResponse> response;
    std::array<std::unique_ptr<StudioControl>, parameterCount> mountedControls;
    std::array<std::unique_ptr<NumericField>, parameterCount> numeric;
    std::unique_ptr<ButtonAttachment> enableLink, powerLink;
    Rectangle<int> titleBounds, stage, dynamicsTrack;
    Rectangle<float> imageBounds;
    AmpRack rack;
    const char* dynamicsUnit = " dB GR";
    float dynamicsDb = 0.0f;
    int controlCount = 0;
    bool active = true, usingCapture = false, showingA2Size = false;
};

HardwareStage::HardwareStage(Processor& owner) : processor(owner)
{
    show(Slot::amp);
}

HardwareStage::~HardwareStage() = default;

void HardwareStage::show(Slot slot)
{
    if (selected != nullptr)
    {
        selected->setVisible(false);
        if (index(slot) >= devices.size() || devices[index(slot)].get() != selected)
            selected->setPanelLoaded(false);
    }
    selected = nullptr;
    const auto position = index(slot);
    if (position < devices.size() && effectOf(slot) != Effect::cabinet)
    {
        auto& device = devices[position];
        if (device == nullptr)
        {
            device = std::make_unique<DeviceView>(*this, slot);
            addChildComponent(*device);
        }
        selected = device.get();
        selected->setPanelLoaded(true);
        selected->setPrecision(precision);
        selected->refresh();
        selected->setBounds(getLocalBounds());
        selected->setVisible(true);
    }
    repaint();
}

void HardwareStage::setPrecision(bool showValues)
{
    precision = showValues;
    if (selected != nullptr)
        selected->setPrecision(precision);
}

void HardwareStage::refresh()
{
    if (selected != nullptr)
        selected->refresh();
}

/// Fill the device workspace when the rack has no selected effect.
void HardwareStage::paint(Graphics& graphics)
{
    if (selected == nullptr)
    {
        drawPanel(graphics, getLocalBounds());
        drawText(graphics, "Add an effect to open its controls", getLocalBounds(), 15, secondary,
                 juce::Justification::centred);
    }
}

void HardwareStage::resized()
{
    if (selected != nullptr)
        selected->setBounds(getLocalBounds());
}
} // namespace cyfrin::ui
