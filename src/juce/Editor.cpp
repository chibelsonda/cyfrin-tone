#include "juce/Editor.h"

#include "juce/Processor.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <BinaryData.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace cyfrin
{
namespace
{
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
using juce::String;

const Colour background(0xff101113), panel(0xff17191c), raised(0xff202225), border(0xff303237);
const Colour foreground(0xfff0ebe3), secondary(0xffaca7a0), muted(0xff898988), accent(0xffe7ad71);
const Colour amberDark(0xff3d2c20), inactive(0xff26272a), green(0xff98b19c);

constexpr int minimumEditorWidth = 900;
constexpr int minimumEditorHeight = 640;
constexpr int maximumEditorWidth = 1850;
constexpr int maximumEditorHeight = 1150;

juce::Font font(float height, bool bold = false)
{
    return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
}

void drawText(Graphics& graphics, String content, Rectangle<int> bounds, float size,
              Colour colour, int justification = juce::Justification::centredLeft, bool bold = false)
{
    graphics.setColour(colour);
    graphics.setFont(font(size, bold));
    graphics.drawFittedText(content, bounds, justification, 1);
}

juce::Image hardwareImage(const char* id)
{
    int size = 0;
    const auto* data = BinaryData::getNamedResource(id, size);
    if (data != nullptr)
        return juce::ImageCache::getFromMemory(data, size);
    return {};
}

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
class StudioLook final : public juce::LookAndFeel_V4
{
public:
    StudioLook()
    {
        setColour(juce::TextButton::buttonColourId, raised);
        setColour(juce::TextButton::buttonOnColourId, amberDark);
        setColour(juce::TextButton::textColourOffId, foreground);
        setColour(juce::TextButton::textColourOnId, accent);
        setColour(juce::ComboBox::backgroundColourId, raised);
        setColour(juce::ComboBox::outlineColourId, border);
        setColour(juce::ComboBox::textColourId, foreground);
        setColour(juce::ComboBox::arrowColourId, secondary);
        setColour(juce::PopupMenu::backgroundColourId, panel);
        setColour(juce::PopupMenu::textColourId, foreground);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, amberDark);
        setColour(juce::PopupMenu::highlightedTextColourId, accent);
        setColour(juce::TextEditor::backgroundColourId, background);
        setColour(juce::TextEditor::textColourId, foreground);
        setColour(juce::TextEditor::outlineColourId, border);
        setColour(juce::TextEditor::focusedOutlineColourId, accent);
        setColour(juce::Slider::textBoxTextColourId, foreground);
        setColour(juce::Slider::textBoxBackgroundColourId, background);
        setColour(juce::Slider::textBoxOutlineColourId, border);
        setColour(juce::AlertWindow::backgroundColourId, panel);
        setColour(juce::AlertWindow::textColourId, foreground);
        setColour(juce::AlertWindow::outlineColourId, border);
    }

    void loadSprite() { knob = hardwareImage("knob_png"); }

    void drawButtonBackground(Graphics& graphics, juce::Button& button, const Colour& colour,
                              bool highlighted, bool down) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        const auto base = down ? colour.brighter(0.13f) : highlighted ? colour.brighter(0.08f) : colour;
        graphics.setColour(base);
        graphics.fillRoundedRectangle(bounds, 5.0f);
        graphics.setColour(button.hasKeyboardFocus(true) ? accent : border);
        graphics.drawRoundedRectangle(bounds, 5.0f, 1.0f);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int) override { return font(13, true); }

    void drawRotarySlider(Graphics& graphics, int x, int y, int width, int height, float position,
                          float startAngle, float endAngle, juce::Slider& slider) override
    {
        const auto centre = Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                             static_cast<float>(width), static_cast<float>(height)).getCentre();
        const auto mounted = static_cast<bool>(slider.getProperties()["mounted"]);
        const auto radius = std::max(3.0f, juce::jmin(static_cast<float>(width), static_cast<float>(height))
                                                  * (mounted ? 0.49f : 0.46f));
        const auto angle = juce::jmap(position, startAngle, endAngle);
        const auto colour = slider.isEnabled() ? accent : muted;
        const auto alpha = slider.isEnabled() ? 1.0f : 0.5f;

        if (!mounted || slider.hasKeyboardFocus(true))
        {
            juce::Path track;
            track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
            const juce::PathStrokeType stroke(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
            graphics.setColour(border);
            graphics.strokePath(track, stroke);
            juce::Path value;
            value.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
            graphics.setColour(colour);
            graphics.strokePath(value, stroke);
        }

        const auto scale = mounted ? 1.99f : 1.64f;
        const auto knobBounds = Rectangle<float>(radius * scale, radius * scale).withCentre(centre);
        if (knob.isValid())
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

private:
    juce::Image knob;
};

struct Knob
{
    explicit Knob(const Parameter& parameter)
    {
        title.setText(parameter.name, juce::dontSendNotification);
        title.setJustificationType(juce::Justification::centred);
        title.setFont(font(12, true));
        title.setColour(juce::Label::textColourId, secondary);
        slider.setTitle(parameter.name);
        slider.setTooltip(String(parameter.name) + " · Drag, scroll, use arrow keys, or type a value. Double-click to reset.");
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 20);
        slider.setDoubleClickReturnValue(true, parameter.initial);
    }
    void place(Rectangle<int> area)
    {
        setMounted(false);
        title.setBounds(area.removeFromTop(20));
        slider.setBounds(area.reduced(2, 1));
    }
    void mount(Rectangle<int> area, bool enabled)
    {
        setMounted(true);
        title.setVisible(false);
        slider.setVisible(true);
        slider.setAlpha(enabled ? 1.0f : 0.48f);
        slider.setBounds(area);
    }
    void setMounted(bool mounted)
    {
        if (static_cast<bool>(slider.getProperties()["mounted"]) == mounted)
            return;
        slider.getProperties().set("mounted", mounted);
        slider.setTextBoxStyle(mounted ? juce::Slider::NoTextBox : juce::Slider::TextBoxBelow, false, 68, 20);
        if (!mounted)
            slider.setAlpha(1.0f);
    }
    void show(bool visible)
    {
        title.setVisible(visible);
        slider.setVisible(visible);
    }
    juce::Label title;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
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

void drawPanel(Graphics& graphics, Rectangle<int> bounds)
{
    graphics.setColour(panel);
    graphics.fillRoundedRectangle(bounds.toFloat(), 8.0f);
    graphics.setColour(border);
    graphics.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 8.0f, 1.0f);
}

class DeviceView final : public juce::Component
{
public:
    DeviceView(Processor& owner, const char* asset, String title, String type,
               Param enabled, Param first, Param last)
        : name(std::move(title)), description(std::move(type)), layout(readLayout(asset)),
          assembled(hardwareImage((String(asset) + "_png").toRawUTF8())),
          panelArt(hardwareImage((String(asset) + "_panel_png").toRawUTF8()))
    {
        setTitle(name + " " + description);
        addAndMakeVisible(enable);
        enable.setTitle("Enable or bypass " + name);
        enable.setTooltip("Enable or bypass " + name);
        enable.setClickingTogglesState(true);
        enableLink = std::make_unique<ButtonAttachment>(owner.automation(), parameters[index(enabled)].id, enable);
        if (layout.footswitch.valid())
        {
            addChildComponent(footswitch);
            footswitchLink = std::make_unique<ButtonAttachment>(owner.automation(), parameters[index(enabled)].id, footswitch);
        }
        for (auto i = index(first); i <= index(last); ++i)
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
        auto title = getLocalBounds().reduced(17, 10).removeFromTop(52);
        drawText(graphics, name, title.removeFromTop(28), 22, foreground, juce::Justification::centredLeft, true);
        drawText(graphics, description, title, 12, secondary);

        const auto stageBounds = stage.toFloat();
        graphics.setGradientFill(juce::ColourGradient(Colour(0xff292825), stageBounds.getCentre(),
            Colour(0xff131416), stageBounds.getTopLeft(), true));
        graphics.fillRoundedRectangle(stageBounds, 6);
        graphics.setColour(border.withAlpha(0.48f));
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
        auto area = getLocalBounds().reduced(13, 11);
        auto toolbar = area.removeFromTop(56);
        enable.setBounds(toolbar.removeFromRight(92).withSizeKeepingCentre(92, 30));
        auto shelf = (precision || !physical()) ? area.removeFromBottom(65) : Rectangle<int>();
        stage = area;

        const auto& art = physical() ? panelArt : assembled;
        imageBounds = stage.toFloat().reduced(12, 9);
        if (art.isValid())
        {
            const auto dimensions = art.getBounds().toFloat();
            const juce::RectanglePlacement fit(juce::RectanglePlacement::centred);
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

class MonitorView final : public juce::Component
{
public:
    explicit MonitorView(Processor& owner)
        : input(parameters[index(Param::input)]), output(parameters[index(Param::output)])
    {
        for (auto* knob : { &input, &output })
        {
            addAndMakeVisible(knob->title);
            addAndMakeVisible(knob->slider);
        }
        input.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            owner.automation(), parameters[index(Param::input)].id, input.slider);
        output.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            owner.automation(), parameters[index(Param::output)].id, output.slider);
        protection.setClickingTogglesState(true);
        protection.setTitle("Output protection");
        protection.setTooltip("Apply a soft ceiling to the processed output");
        addAndMakeVisible(protection);
        protectionLink = std::make_unique<ButtonAttachment>(owner.automation(),
            parameters[index(Param::protection)].id, protection);
    }

    void refresh(MeterReading measured)
    {
        levels.inputPeak = std::max(measured.inputPeak, levels.inputPeak * 0.82f);
        levels.outputPeak = std::max(measured.outputPeak, levels.outputPeak * 0.82f);
        levels.inputRms = std::max(measured.inputRms, levels.inputRms * 0.82f);
        levels.outputRms = std::max(measured.outputRms, levels.outputRms * 0.82f);
        protection.setButtonText(protection.getToggleState() ? "Protection on" : "Protection off");
        repaint(meters);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(15, 10);
        auto settings = area.removeFromRight(124);
        protection.setBounds(settings.withSizeKeepingCentre(114, 30));
        output.place(area.removeFromRight(78));
        input.place(area.removeFromRight(78));
        area.removeFromRight(12);
        meters = area;
    }

    void paint(Graphics& graphics) override
    {
        drawPanel(graphics, getLocalBounds());
        auto area = meters.reduced(3, 5);
        auto title = area.removeFromTop(18);
        drawText(graphics, "MONITOR", title, 11, accent, juce::Justification::centredLeft, true);
        drawText(graphics, String(static_cast<int>(Engine::latency)) + " samples DSP latency", title,
                 10, muted, juce::Justification::centredRight);
        area.removeFromTop(4);
        drawMeter(graphics, area.removeFromTop(24), "Input", levels.inputPeak, levels.inputRms);
        area.removeFromTop(3);
        drawMeter(graphics, area.removeFromTop(24), "Output", levels.outputPeak, levels.outputRms);
    }

private:
    static void drawMeter(Graphics& graphics, Rectangle<int> area, const String& name, float peak, float rms)
    {
        drawText(graphics, name, area.removeFromLeft(52), 12, secondary);
        const auto peakDb = juce::Decibels::gainToDecibels(peak, -90.0f);
        const auto rmsDb = juce::Decibels::gainToDecibels(rms, -90.0f);
        drawText(graphics, (peak >= 1.0f ? String("CLIP  ") : String()) +
                 (peakDb > -90.0f ? String(peakDb, 1) : String::fromUTF8("−∞")) + " dBFS",
                 area.removeFromRight(92), 10, peak >= 1.0f ? Colour(0xfff08973) : foreground,
                 juce::Justification::centredRight);
        const auto rail = area.toFloat().withSizeKeepingCentre(static_cast<float>(area.getWidth() - 8), 7.0f);
        const auto width = [rail](float db) { return rail.getWidth() * std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f); };
        graphics.setColour(inactive);
        graphics.fillRoundedRectangle(rail, 2);
        graphics.setColour(green);
        graphics.fillRoundedRectangle(rail.withWidth(width(rmsDb)), 2);
        if (peakDb > -60.0f)
        {
            graphics.setColour(peak >= 1.0f ? Colour(0xfff08973) : accent);
            graphics.fillRect(rail.withX(std::min(rail.getRight() - 2.0f, rail.getX() + width(peakDb))).withWidth(2));
        }
    }

    Knob input, output;
    juce::TextButton protection { "Protection on" };
    std::unique_ptr<ButtonAttachment> protectionLink;
    Rectangle<int> meters;
    MeterReading levels;
};
} // namespace

struct Editor::Studio final : juce::Component, private juce::Timer, private juce::KeyListener
{
    Studio(Editor& hostEditor, Processor& owner)
        : editor(hostEditor), processor(owner),
          pedal(owner, "drive", "Ember", "Tube distortion", Param::driveOn, Param::driveGain, Param::driveLevel),
          amplifier(owner, "amp", "Vesper 50", "Boutique valve amplifier", Param::ampOn, Param::ampGain, Param::ampMaster),
          monitor(owner)
    {
        setLookAndFeel(&look);
        look.loadSprite();
        for (auto* child : std::array<juce::Component*, 8> { &pedal, &amplifier, &monitor, &preset,
                                                            &save, &load, &precision, &bypass })
            addAndMakeVisible(*child);

        const auto choices = studioPresets();
        preset.setTitle("Preset");
        for (std::size_t i = 0; i < choices.size(); ++i)
            preset.addItem(choices[i].name, static_cast<int>(i + 1));
        preset.onChange = [this]
        {
            const auto id = preset.getSelectedId();
            if (id > 0 && static_cast<std::size_t>(id) <= studioPresets().size())
            {
                const auto& selected = studioPresets()[static_cast<std::size_t>(id - 1)];
                processor.setValues(selected.values);
                processor.setOrder(serialOrder);
                processor.setPresetName(selected.name);
            }
        };
        save.setTitle("Export the current preset");
        save.onClick = [this] { chooseFile(true); };
        load.setTitle("Import a saved preset");
        load.onClick = [this] { chooseFile(false); };
        precision.setClickingTogglesState(true);
        precision.setTitle("Show precise numeric parameter controls");
        precision.onClick = [this]
        {
            pedal.setPrecision(precision.getToggleState());
            amplifier.setPrecision(precision.getToggleState());
        };
        bypass.setTitle("Global bypass");
        bypass.setClickingTogglesState(true);
        bypassLink = std::make_unique<ButtonAttachment>(processor.automation(), parameters[index(Param::bypass)].id, bypass);
        if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        {
            fullscreen.onClick = [this] { toggleFullscreen(); };
            fullscreen.setTooltip("Toggle fullscreen (F11). Press Esc to exit.");
            addAndMakeVisible(fullscreen);
        }
        timerCallback();
        startTimerHz(24);
    }

    ~Studio() override
    {
        stopTimer();
        detachFromWindow();
        setLookAndFeel(nullptr);
    }

    bool toggleFullscreen() { return setFullscreen(!isFullscreen()); }

    void parentHierarchyChanged() override
    {
        if (!fullscreen.isVisible())
            return;

        auto* window = findParentComponentOfClass<juce::DocumentWindow>();
        if (window != standaloneWindow.getComponent())
        {
            detachFromWindow();
            standaloneWindow = window;
            if (window != nullptr)
                window->addKeyListener(this);
        }
    }

    void paint(Graphics& graphics) override
    {
        graphics.fillAll(background);
        auto toolbar = getLocalBounds().removeFromTop(66);
        graphics.setColour(panel);
        graphics.fillRect(toolbar);
        graphics.setColour(border);
        graphics.fillRect(toolbar.removeFromBottom(1));
        const Rectangle<float> mark(19, 15, 34, 34);
        graphics.setColour(amberDark);
        graphics.fillRoundedRectangle(mark, 7);
        graphics.setColour(accent);
        juce::Path glyph;
        glyph.startNewSubPath(43, 22);
        glyph.lineTo(31, 22);
        glyph.lineTo(25, 29);
        glyph.lineTo(25, 36);
        glyph.lineTo(31, 42);
        glyph.lineTo(43, 42);
        glyph.startNewSubPath(35, 28);
        glyph.lineTo(30, 32);
        glyph.lineTo(35, 36);
        graphics.strokePath(glyph, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        drawText(graphics, "CYFRIN TONE", { 64, 12, 138, 25 }, 18, foreground, juce::Justification::centredLeft, true);
        drawText(graphics, "GUITAR STUDIO", { 65, 37, 133, 13 }, 10, secondary, juce::Justification::centredLeft, true);
        drawText(graphics, String::fromUTF8("Guitar  →  Ember  →  Vesper 50  →  Output"), signalPath, 13, secondary);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto toolbar = area.removeFromTop(66).reduced(18, 15);
        bypass.setBounds(toolbar.removeFromRight(105));
        toolbar.removeFromRight(8);
        precision.setBounds(toolbar.removeFromRight(113));
        if (fullscreen.isVisible())
        {
            toolbar.removeFromRight(8);
            fullscreen.setBounds(toolbar.removeFromRight(113));
        }

        constexpr int fileButtonWidth = 56;
        constexpr int fileControlsWidth = 7 + fileButtonWidth + 5 + fileButtonWidth;
        toolbar.removeFromLeft(190);
        const auto presetWidth = std::clamp(toolbar.getWidth() - fileControlsWidth - 8, 0, 188);
        preset.setBounds(toolbar.removeFromLeft(presetWidth));
        toolbar.removeFromLeft(7);
        save.setBounds(toolbar.removeFromLeft(fileButtonWidth));
        toolbar.removeFromLeft(5);
        load.setBounds(toolbar.removeFromLeft(fileButtonWidth));

        area = area.reduced(15, 10);
        signalPath = area.removeFromTop(29).withTrimmedLeft(4);
        area.removeFromTop(6);
        monitor.setBounds(area.removeFromBottom(111));
        area.removeFromBottom(10);
        pedal.setBounds(area.removeFromLeft(std::clamp(area.getWidth() * 29 / 100, 240, 395)));
        area.removeFromLeft(10);
        amplifier.setBounds(area);
    }

private:
    bool keyPressed(const juce::KeyPress& key, juce::Component*) override
    {
        if (key == juce::KeyPress(juce::KeyPress::F11Key))
            return toggleFullscreen();
        if (key == juce::KeyPress(juce::KeyPress::escapeKey) && isFullscreen())
            return setFullscreen(false);
        return false;
    }

    bool isFullscreen() const
    {
        const auto* window = standaloneWindow.getComponent();
        return window != nullptr && juce::Desktop::getInstance().getKioskModeComponent() == window;
    }

    bool setFullscreen(bool enabled)
    {
        auto* window = standaloneWindow.getComponent();
        if (window == nullptr || window->getPeer() == nullptr || enabled == isFullscreen())
            return false;

        auto& desktop = juce::Desktop::getInstance();
        if (enabled)
        {
            const auto* display = desktop.getDisplays().getDisplayForRect(window->getScreenBounds());
            if (display == nullptr)
                return false;

            const auto bounds = display->totalArea;
            normalTitleBarHeight = window->getTitleBarHeight();
            editor.setResizeLimits(1, 1,
                                   std::max(maximumEditorWidth, bounds.getWidth()),
                                   std::max(maximumEditorHeight, bounds.getHeight()));
            desktop.setKioskModeComponent(window, false);
            window->setTitleBarHeight(0);
        }
        else
        {
            window->setTitleBarHeight(normalTitleBarHeight);
            desktop.setKioskModeComponent(nullptr);
            editor.setResizeLimits(minimumEditorWidth, minimumEditorHeight,
                                   maximumEditorWidth, maximumEditorHeight);
        }

        fullscreen.setButtonText(enabled ? "Exit fullscreen" : "Fullscreen");
        return true;
    }

    void detachFromWindow()
    {
        if (auto* window = standaloneWindow.getComponent())
        {
            window->removeKeyListener(this);
            if (isFullscreen())
                setFullscreen(false);
        }
        standaloneWindow = nullptr;
    }

    void timerCallback() override
    {
        const auto currentName = processor.presetName();
        if (preset.getText() != currentName)
            preset.setText(currentName, juce::dontSendNotification);
        bypass.setButtonText(bypass.getToggleState() ? "Bypass on" : "Bypass");
        pedal.refresh();
        amplifier.refresh();
        monitor.refresh(processor.meters());
    }

    void chooseFile(bool forSave)
    {
        if (chooserOpen)
            return;
        auto suggestedFile = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        if (forSave)
            suggestedFile = suggestedFile.getChildFile(juce::File::createLegalFileName(processor.presetName()) + ".cyfrin");
        chooser = std::make_unique<juce::FileChooser>(forSave ? "Export preset" : "Import preset",
                                                     suggestedFile, "*.cyfrin", true, false, this);
        chooserOpen = true;
        juce::Component::SafePointer<Studio> safe(this);
        chooser->launchAsync((forSave ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                      : juce::FileBrowserComponent::openMode) | juce::FileBrowserComponent::canSelectFiles,
            [safe, forSave](const juce::FileChooser& dialog)
            {
                if (safe == nullptr)
                    return;
                safe->chooserOpen = false;
                const auto file = dialog.getResult();
                if (file == juce::File())
                    return;
                juce::MemoryBlock data;
                if (forSave)
                {
                    safe->processor.getStateInformation(data);
                    juce::TemporaryFile temporary(file.withFileExtension("cyfrin"));
                    if (!temporary.getFile().replaceWithData(data.getData(), data.getSize())
                        || !temporary.overwriteTargetFileWithTemporary())
                        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                            "Unable to export preset", file.getFullPathName());
                }
                else if (file.getSize() > 65536 || !file.loadFileAsData(data)
                         || !safe->processor.importState(data.getData(), static_cast<int>(data.getSize())))
                {
                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                        "Unable to import preset", "Choose a valid Cyfrin Tone preset file.");
                }
            });
    }

    Editor& editor;
    Processor& processor;
    StudioLook look;
    DeviceView pedal, amplifier;
    MonitorView monitor;
    juce::ComboBox preset;
    juce::TextButton save { "Save" }, load { "Load" }, precision { "Parameters" }, bypass { "Bypass" };
    juce::TextButton fullscreen { "Fullscreen" };
    juce::Component::SafePointer<juce::DocumentWindow> standaloneWindow;
    std::unique_ptr<ButtonAttachment> bypassLink;
    std::unique_ptr<juce::FileChooser> chooser;
    Rectangle<int> signalPath;
    int normalTitleBarHeight = 0;
    bool chooserOpen = false;
};

Editor::Editor(Processor& processor) : AudioProcessorEditor(processor), studio(std::make_unique<Studio>(*this, processor))
{
    addAndMakeVisible(*studio);
    setResizable(true, true);
    setResizeLimits(minimumEditorWidth, minimumEditorHeight, maximumEditorWidth, maximumEditorHeight);
    setSize(1160, 730);
}
Editor::~Editor() = default;
void Editor::paint(juce::Graphics& graphics) { graphics.fillAll(background); }
void Editor::resized() { studio->setBounds(getLocalBounds()); }
void Editor::toggleFullscreen() { studio->toggleFullscreen(); }
} // namespace cyfrin
