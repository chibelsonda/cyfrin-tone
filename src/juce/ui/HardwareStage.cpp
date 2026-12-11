#include "juce/ui/HardwareStage.h"

#include "juce/Processor.h"
#include "juce/ui/StudioDevices.h"
#include "juce/ui/StudioKnob.h"
#include "juce/ui/StudioTheme.h"

#include <BinaryData.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace cyfrin::ui
{
namespace
{
struct Anchor
{
    float x = 0, y = 0, width = 0;
    bool valid() const noexcept { return width > 0; }
    Rectangle<float> bounds(Rectangle<float> image) const noexcept
    {
        const auto size = width * image.getWidth();
        return Rectangle<float>(size, size).withCentre({ image.getX() + x * image.getWidth(),
                                                        image.getY() + y * image.getHeight() });
    }
};

struct PanelLayout
{
    std::array<Anchor, parameterCount> knobs {};
    Anchor footswitch, indicator;
    bool mounted = false;
};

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
    const auto size = boundedCoordinate(value.getProperty("diameter", {}));
    return x > 0 && x < 1 && y > 0 && y < 1 && size > 0 && size < 0.3f ? Anchor { x, y, size } : Anchor {};
}

PanelLayout readLayout(std::string_view assetId)
{
    PanelLayout panel;
    int bytes = 0;
    const auto* resource = BinaryData::getNamedResource("manifest_json", bytes);
    if (resource == nullptr)
        return panel;
    const auto manifest = juce::JSON::parse(String::fromUTF8(resource, bytes));
    const auto hardware = manifest.getProperty("hardware", {});
    if (const auto* items = hardware.getArray())
    {
        for (const auto& item : *items)
        {
            if (item.getProperty("id", {}).toString().toStdString() != assetId)
                continue;
            panel.indicator = readAnchor(item.getProperty("indicator", {}));
            panel.footswitch = readAnchor(item.getProperty("switch", {}));
            const auto controls = item.getProperty("controls", {});
            if (const auto* knobs = controls.getArray())
            {
                for (const auto& control : *knobs)
                {
                    const auto parameter = control.getProperty("parameter", {}).toString();
                    const auto found = std::find_if(parameters.begin(), parameters.end(),
                        [&parameter](const Parameter& entry) { return parameter == entry.id; });
                    if (found != parameters.end() && !found->toggle)
                    {
                        auto& target = panel.knobs[static_cast<std::size_t>(found - parameters.begin())];
                        target = readAnchor(control);
                        panel.mounted = panel.mounted || target.valid();
                    }
                }
            }
            break;
        }
    }
    return panel;
}

class PhysicalSwitch final : public juce::Button
{
public:
    PhysicalSwitch() : Button("Effect footswitch")
    {
        setClickingTogglesState(true);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTitle("Enable or bypass selected effect");
        setTooltip("Click the footswitch to enable or bypass this effect");
    }

    void paintButton(Graphics& graphics, bool hovered, bool down) override
    {
        const auto area = getLocalBounds().toFloat().reduced(1.5f);
        if (down)
        {
            graphics.setColour(juce::Colours::black.withAlpha(0.18f));
            graphics.fillEllipse(area);
        }
        if (hovered || hasKeyboardFocus(true))
        {
            graphics.setColour(accent.withAlpha(hovered ? 0.56f : 0.82f));
            graphics.drawEllipse(area, 1.0f);
        }
    }
};

class NumericField final : public juce::Component
{
public:
    NumericField(const Parameter& definition, juce::RangedAudioParameter& control) : parameter(control)
    {
        caption.setText(definition.name, juce::dontSendNotification);
        caption.setJustificationType(juce::Justification::centred);
        caption.setFont(font(12, true));
        caption.setColour(juce::Label::textColourId, secondary);
        addAndMakeVisible(caption);

        value.setTitle(String(definition.name) + " numeric value");
        value.setTooltip("Click to enter a value");
        value.setJustificationType(juce::Justification::centred);
        value.setFont(font(13));
        value.setEditable(true);
        value.setWantsKeyboardFocus(true);
        value.setColour(juce::Label::backgroundColourId, background);
        value.setColour(juce::Label::outlineColourId, border);
        value.setColour(juce::Label::textColourId, foreground);
        value.onTextChange = [this]
        {
            const auto entry = value.getText().trim();
            if (entry.containsAnyOf("0123456789") && entry.containsOnly("0123456789+-."))
            {
                const auto parsed = static_cast<float>(entry.getDoubleValue());
                if (std::isfinite(parsed))
                {
                    parameter.beginChangeGesture();
                    const auto bounded = parameter.getNormalisableRange().snapToLegalValue(parsed);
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
        if (!value.isBeingEdited())
            value.setText(parameter.getCurrentValueAsText(), juce::dontSendNotification);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(4, 4);
        caption.setBounds(area.removeFromTop(20));
        area.removeFromTop(4);
        value.setBounds(area.removeFromTop(25));
    }

private:
    juce::RangedAudioParameter& parameter;
    juce::Label caption, value;
};

using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
} // namespace

class HardwareStage::DeviceView final : public juce::Component
{
public:
    DeviceView(Processor& owner, const StudioDevice& device)
        : name(device.title), description(device.stageDescription), layout(readLayout(device.assetId)),
          assembled(hardwareImage((String(device.assetId) + "_png").toRawUTF8())),
          panelArt(hardwareImage((String(device.assetId) + "_panel_png").toRawUTF8()))
    {
        setTitle(name + " " + description);
        addAndMakeVisible(enable);
        enable.setTitle("Enable or bypass " + name);
        enable.setTooltip("Enable or bypass " + name);
        enable.setClickingTogglesState(true);
        const auto enabled = effectSwitches[static_cast<std::size_t>(device.effect)];
        enableLink = std::make_unique<ButtonAttachment>(owner.automation(), parameters[index(enabled)].id, enable);
        if (layout.footswitch.valid())
        {
            addChildComponent(footswitch);
            footswitchLink = std::make_unique<ButtonAttachment>(owner.automation(), parameters[index(enabled)].id, footswitch);
        }
        for (auto i = index(device.firstControl); i <= index(device.lastControl); ++i)
        {
            auto control = std::make_unique<Knob>(parameters[i]);
            addChildComponent(control->title);
            addChildComponent(control->slider);
            control->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                owner.automation(), parameters[i].id, control->slider);
            knobs[i] = std::move(control);
            auto field = std::make_unique<NumericField>(parameters[i],
                *owner.automation().getParameter(parameters[i].id));
            addChildComponent(*field);
            numeric[i] = std::move(field);
            ++knobCount;
        }
        refresh();
    }

    bool isActive() const noexcept { return active; }

    void setPrecision(bool showValues)
    {
        precision = showValues;
        resized();
        repaint();
    }

    void refresh()
    {
        const auto enabled = enable.getToggleState();
        if (enabled != active)
        {
            active = enabled;
            enable.setButtonText(active ? "Enabled" : "Bypassed");
            repaint();
        }
        for (std::size_t i = 0; i < knobs.size(); ++i)
        {
            if (numeric[i] != nullptr && numeric[i]->isVisible())
                numeric[i]->refresh();
            if (knobs[i] != nullptr && physical())
            {
                auto& slider = knobs[i]->slider;
                slider.setAlpha(enabled ? 1.0f : 0.55f);
                slider.setTooltip(String(parameters[i].name) + " · " + slider.getTextFromValue(slider.getValue()));
            }
        }
    }

    void paint(Graphics& graphics) override
    {
        drawPanel(graphics, getLocalBounds());
        auto title = contentBounds().removeFromTop(headerHeight());
        title.removeFromLeft(5);
        title.removeFromRight(101);
        drawText(graphics, name, title, 19.0f, foreground, juce::Justification::centredLeft, true);

        const auto stageBounds = stage.toFloat();
        const auto glow = juce::Point<float>(stageBounds.getCentreX(), stageBounds.getY() + stageBounds.getHeight() * 0.44f);
        graphics.setGradientFill(juce::ColourGradient(stageGlow, glow, recessed, stageBounds.getTopLeft(), true));
        graphics.fillRoundedRectangle(stageBounds, 6);
        graphics.setColour(border.withAlpha(0.68f));
        graphics.drawRoundedRectangle(stageBounds.reduced(0.5f), 6, 1);
        const auto& art = physical() ? panelArt : assembled;
        if (art.isValid())
        {
            graphics.setOpacity(active ? 1.0f : 0.62f);
            graphics.drawImage(art, imageBounds, juce::RectanglePlacement::stretchToFit);
            graphics.setOpacity(1.0f);
            if (active && layout.indicator.valid())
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

    void resized() override
    {
        auto area = contentBounds();
        auto toolbar = area.removeFromTop(headerHeight());
        enable.setBounds(toolbar.removeFromRight(92).withSizeKeepingCentre(92, 30));
        auto shelf = (precision || !physical()) ? area.removeFromBottom(isCompact() ? 58 : 65) : Rectangle<int>();
        stage = area;

        const auto& art = physical() ? panelArt : assembled;
        const auto insetX = static_cast<float>(std::clamp(stage.getWidth() / 80, 3, 16));
        const auto insetY = static_cast<float>(std::clamp(stage.getHeight() / 65, 2, 8));
        imageBounds = stage.toFloat().reduced(insetX, 0.0f).withTrimmedTop(insetY);
        if (art.isValid())
        {
            const auto dimensions = art.getBounds().toFloat();
            const juce::RectanglePlacement fit(juce::RectanglePlacement::xMid | juce::RectanglePlacement::yBottom);
            imageBounds = dimensions.transformedBy(fit.getTransformToFit(dimensions, imageBounds));
        }

        footswitch.setVisible(physical() && layout.footswitch.valid());
        if (footswitch.isVisible())
            footswitch.setBounds(layout.footswitch.bounds(imageBounds).toNearestInt().expanded(4));

        const auto width = std::min(104, shelf.getWidth() / knobCount);
        shelf = shelf.withSizeKeepingCentre(width * knobCount, shelf.getHeight());
        for (std::size_t i = 0; i < knobs.size(); ++i)
        {
            auto& control = knobs[i];
            if (control == nullptr)
                continue;
            const auto anchor = layout.knobs[i];
            const auto mounted = physical() && anchor.valid();
            control->show(mounted);
            if (mounted)
                control->mount(anchor.bounds(imageBounds).toNearestInt(), active);
            const auto showField = precision || !mounted;
            numeric[i]->setVisible(showField);
            if (showField)
                numeric[i]->setBounds(shelf.removeFromLeft(width));
        }
    }

private:
    Rectangle<int> contentBounds() const noexcept { return getLocalBounds().reduced(7, 6); }
    bool isCompact() const noexcept { return getHeight() < 300; }
    int headerHeight() const noexcept { return isCompact() ? 34 : 38; }
    bool physical() const noexcept { return layout.mounted && panelArt.isValid(); }

    String name, description;
    PanelLayout layout;
    juce::Image assembled, panelArt;
    juce::TextButton enable { "Enabled" };
    PhysicalSwitch footswitch;
    std::array<std::unique_ptr<Knob>, parameterCount> knobs;
    std::array<std::unique_ptr<NumericField>, parameterCount> numeric;
    std::unique_ptr<ButtonAttachment> enableLink, footswitchLink;
    Rectangle<int> stage;
    Rectangle<float> imageBounds;
    int knobCount = 0;
    bool precision = false, active = true;
};

HardwareStage::HardwareStage(Processor& processor)
    : pedal(std::make_unique<DeviceView>(processor, ember)),
      amplifier(std::make_unique<DeviceView>(processor, vesper))
{
    addAndMakeVisible(*amplifier);
    addChildComponent(*pedal);
}

HardwareStage::~HardwareStage() = default;

void HardwareStage::show(Effect effect)
{
    amplifier->setVisible(effect == Effect::amp);
    pedal->setVisible(effect == Effect::drive);
}

void HardwareStage::setPrecision(bool showValues)
{
    pedal->setPrecision(showValues);
    amplifier->setPrecision(showValues);
}

void HardwareStage::refresh()
{
    pedal->refresh();
    amplifier->refresh();
}

bool HardwareStage::isActive(Effect effect) const noexcept
{
    return (effect == Effect::amp ? *amplifier : *pedal).isActive();
}

void HardwareStage::resized()
{
    amplifier->setBounds(getLocalBounds());
    pedal->setBounds(getLocalBounds());
}
} // namespace cyfrin::ui
