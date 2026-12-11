#include "ui/components/StudioToolbar.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <array>

namespace cyfrin::ui
{
namespace
{
constexpr int compactToolbarWidth = 1040;

juce::Path brandGlyph()
{
    juce::Path glyph;
    glyph.startNewSubPath(43, 19);
    glyph.lineTo(31, 19);
    glyph.lineTo(25, 26);
    glyph.lineTo(25, 33);
    glyph.lineTo(31, 39);
    glyph.lineTo(43, 39);
    glyph.startNewSubPath(35, 25);
    glyph.lineTo(30, 29);
    glyph.lineTo(35, 33);
    return glyph;
}
} // namespace

class StudioToolbar::FullscreenButton final : public juce::TextButton
{
public:
    FullscreenButton() : TextButton("Fullscreen")
    {
        setStateLabel(false);
    }

    void setStateLabel(bool enabled)
    {
        fullscreen = enabled;
        setButtonText(enabled ? "Exit fullscreen" : "Fullscreen");
        setTitle(enabled ? "Exit fullscreen" : "Enter fullscreen");
        setTooltip(enabled ? "Exit fullscreen (F11 or Esc)" : "Enter fullscreen (F11)");
        repaint();
    }

    void paintButton(Graphics& graphics, bool hovered, bool pressed) override
    {
        getLookAndFeel().drawButtonBackground(graphics, *this, findColour(buttonColourId), hovered, pressed);
        const auto centre = getLocalBounds().toFloat().getCentre();
        const auto corner = fullscreen ? 3.5f : 7.0f;
        const auto endpoint = fullscreen ? 7.0f : 3.5f;

        juce::Path corners;
        for (auto x : { -1.0f, 1.0f })
        {
            for (auto y : { -1.0f, 1.0f })
            {
                corners.startNewSubPath(centre.x + x * endpoint, centre.y + y * corner);
                corners.lineTo(centre.x + x * corner, centre.y + y * corner);
                corners.lineTo(centre.x + x * corner, centre.y + y * endpoint);
            }
        }
        graphics.setColour(fullscreen ? accent : foreground);
        graphics.strokePath(corners, juce::PathStrokeType(1.35f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
    }

private:
    bool fullscreen = false;
};

StudioToolbar::StudioToolbar(Processor& processor)
{
    preset.setTitle("Current preset");
    const auto choices = studioPresets();
    for (std::size_t i = 0; i < choices.size(); ++i)
        preset.addItem(choices[i].name, static_cast<int>(i + 1));
    preset.onChange = [this]
    {
        if (onPresetSelect)
            onPresetSelect(preset.getSelectedId());
    };
    previous.setTitle("Previous factory preset");
    next.setTitle("Next factory preset");
    previous.setTooltip("Previous preset");
    next.setTooltip("Next preset");
    previous.onClick = [this] { if (onPresetStep) onPresetStep(-1); };
    next.onClick = [this] { if (onPresetStep) onPresetStep(1); };

    precision.setClickingTogglesState(true);
    precision.setTitle("Show precise numeric parameter controls");
    precision.onClick = [this]
    {
        if (onPrecisionChange)
            onPrecisionChange(precision.getToggleState());
    };
    bypass.setTitle("Global bypass");
    bypass.setClickingTogglesState(true);
    bypassLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.automation(), parameters[index(Param::bypass)].id, bypass);

    for (auto* control : std::array<juce::Component*, 5> { &previous, &preset, &next, &precision, &bypass })
        addAndMakeVisible(*control);

    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        fullscreen = std::make_unique<FullscreenButton>();
        fullscreen->onClick = [this] { if (onFullscreenToggle) onFullscreenToggle(); };
        addAndMakeVisible(*fullscreen);
    }
}

StudioToolbar::~StudioToolbar() = default;

int StudioToolbar::selectedPreset() const { return preset.getSelectedId(); }

void StudioToolbar::setPresetName(const String& name)
{
    preset.setText(name, juce::dontSendNotification);
}

bool StudioToolbar::supportsFullscreen() const noexcept { return fullscreen != nullptr; }

void StudioToolbar::setFullscreen(bool enabled)
{
    if (fullscreen != nullptr)
        fullscreen->setStateLabel(enabled);
}

void StudioToolbar::refresh()
{
    bypass.setButtonText(bypass.getToggleState() ? "Bypass on" : "Bypass");
}

void StudioToolbar::paint(Graphics& graphics)
{
    drawChrome(graphics, getLocalBounds());
    graphics.setColour(border);
    graphics.fillRect(getLocalBounds().removeFromBottom(1));

    const auto compact = getWidth() < compactToolbarWidth;
    const Rectangle<float> mark(19, 12, 34, 34);
    graphics.setColour(amberDark);
    graphics.fillRoundedRectangle(mark, 7);
    graphics.setColour(accent);
    graphics.strokePath(brandGlyph(), juce::PathStrokeType(1.8f, juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));
    if (compact)
    {
        drawText(graphics, "CYFRIN TONE", { 62, 12, 113, 34 }, 15, foreground,
                 juce::Justification::centredLeft, true);
    }
    else
    {
        drawText(graphics, "CYFRIN TONE", { 64, 9, 130, 25 }, 18, foreground,
                 juce::Justification::centredLeft, true);
        drawText(graphics, "GUITAR STUDIO", { 65, 34, 133, 13 }, 10, secondary);
    }
}

void StudioToolbar::resized()
{
    const auto compact = getWidth() < compactToolbarWidth;
    auto area = getLocalBounds().reduced(13, 10);
    if (fullscreen != nullptr)
    {
        fullscreen->setBounds(area.removeFromRight(38));
        area.removeFromRight(10);
    }
    bypass.setBounds(area.removeFromRight(compact ? 79 : 88));
    area.removeFromRight(6);
    precision.setBounds(area.removeFromRight(compact ? 91 : 96));
    area.removeFromLeft(std::max(compact ? 169 : 196, getWidth() * 23 / 100 - area.getX()));
    area.removeFromRight(10);
    auto group = area.removeFromLeft(std::min(getWidth() * 31 / 100, area.getWidth()));
    previous.setBounds(group.removeFromLeft(32));
    group.removeFromLeft(4);
    next.setBounds(group.removeFromRight(32));
    group.removeFromRight(4);
    preset.setBounds(group);
}
} // namespace cyfrin::ui
