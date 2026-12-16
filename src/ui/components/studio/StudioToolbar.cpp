#include "ui/components/studio/StudioToolbar.h"

#include "apps/plugin/Processor.h"
#include "ui/controls/MidiSwitchMenu.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <array>

namespace cyfrin::ui
{
namespace
{
constexpr int compactToolbarWidth = 1040;
} // namespace

class StudioToolbar::MaximizeButton final : public juce::TextButton
{
public:
    MaximizeButton() : TextButton("Maximize window")
    {
        setTitle("Maximize window");
        setTooltip("Maximize window (F11)");
    }

    void setStateLabel(bool enabled)
    {
        if (maximized == enabled)
            return;
        maximized = enabled;
        setButtonText(enabled ? "Restore window" : "Maximize window");
        setTitle(getButtonText());
        setTooltip(enabled ? "Restore window (F11 or Esc)" : "Maximize window (F11)");
    }

    void paintButton(Graphics& graphics, bool hovered, bool pressed) override
    {
        getLookAndFeel().drawButtonBackground(graphics, *this, findColour(buttonColourId), hovered, pressed);
        const auto centre = getLocalBounds().toFloat().getCentre();
        const auto corner = maximized ? 3.5f : 7.0f;
        const auto endpoint = maximized ? 7.0f : 3.5f;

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
        graphics.setColour(maximized ? accent : foreground);
        graphics.strokePath(corners, juce::PathStrokeType(1.35f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
    }

private:
    bool maximized = false;
};

StudioToolbar::StudioToolbar(Processor& processor) : midiSwitches(processor.standaloneMidiSwitches())
{
    preset.setTitle("Current preset");
    preset.setTooltip("Choose a factory preset");
    preset.setColour(juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    preset.setColour(juce::ComboBox::arrowColourId, juce::Colours::transparentBlack);
    const auto choices = studioPresets();
    for (std::size_t i = 0; i < choices.size(); ++i)
        preset.addItem(String::fromUTF8(choices[i].name), static_cast<int>(i + 1));
    preset.onChange = [this]
    {
        if (onPresetSelect)
            onPresetSelect(preset.getSelectedId());
    };
    previous.setTitle("Previous factory preset");
    next.setTitle("Next factory preset");
    for (auto* arrow : { &previous, &next })
    {
        arrow->setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        arrow->setColour(juce::TextButton::textColourOffId, secondary);
    }
    previous.setTooltip("Previous preset");
    next.setTooltip("Next preset");
    previous.onClick = [this] { if (onPresetStep) onPresetStep(-1); };
    next.onClick = [this] { if (onPresetStep) onPresetStep(1); };

    bypass.setTitle("Global bypass");
    bypass.setClickingTogglesState(true);
    bypassLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.automation(), parameters[index(Param::bypass)].id, bypass);
    if (midiSwitches != nullptr)
    {
        bypass.setTooltip("Toggle rig bypass. Right-click or Shift+F10 for MIDI Learn.");
        bypass.onMenu = [this]
        {
            juce::PopupMenu menu;
            menu.setLookAndFeel(&getLookAndFeel());
            addMidiLearnActions(menu, *midiSwitches, MidiSwitches::Target::rigBypass, *this);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&bypass).withDeletionCheck(*this));
        };
    }

    for (auto* control : std::array<juce::Component*, 4> { &previous, &preset, &next, &bypass })
        addAndMakeVisible(*control);

    returnToStudio.onClick = [this] { if (onReturnToStudio) onReturnToStudio(); };
    addChildComponent(returnToStudio);
    presetsPanel.onClick = [this] { if (onPresetsPanelToggle) onPresetsPanelToggle(); };
    gearPanel.onClick = [this] { if (onGearPanelToggle) onGearPanelToggle(); };
    setPresetsPanelVisible(true);
    addAndMakeVisible(presetsPanel);
    addAndMakeVisible(gearPanel);

    if (processor.standaloneRecorder() != nullptr)
    {
        recorder.setTitle("Open recorder");
        recorder.onClick = [this] { if (onRecorderToggle) onRecorderToggle(); };
        addAndMakeVisible(recorder);
        practice.setTitle("Open practice studio");
        practice.onClick = [this] { if (onPracticeToggle) onPracticeToggle(); };
        addAndMakeVisible(practice);
        looper.setTitle("Open performance looper");
        looper.onClick = [this] { if (onLooperToggle) onLooperToggle(); };
        addAndMakeVisible(looper);
        live.setTitle("Open the Live workspace");
        live.onClick = [this] { if (onLiveToggle) onLiveToggle(); };
        addAndMakeVisible(live);
    }

    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        maximize = std::make_unique<MaximizeButton>();
        maximize->onClick = [this] { if (onMaximizeToggle) onMaximizeToggle(); };
        addAndMakeVisible(*maximize);
    }
}

StudioToolbar::~StudioToolbar() = default;

int StudioToolbar::selectedPreset() const { return preset.getSelectedId(); }

void StudioToolbar::setPresetName(const String& name)
{
    preset.setText(name, juce::dontSendNotification);
}

bool StudioToolbar::supportsWindowMaximize() const noexcept { return maximize != nullptr; }

void StudioToolbar::setWindowMaximized(bool enabled)
{
    if (maximize != nullptr)
        maximize->setStateLabel(enabled);
}

/// Swap sidebar controls for the Studio return action when a secondary workspace opens.
void StudioToolbar::setStudioReturnVisible(bool visible)
{
    if (returnToStudio.isVisible() == visible)
        return;
    if (!visible && returnToStudio.hasKeyboardFocus(false))
        preset.grabKeyboardFocus();
    returnToStudio.setVisible(visible);
    presetsPanel.setVisible(!visible);
    gearPanel.setVisible(!visible);
    resized();
    repaint(59, 0, 140, height);
}

void StudioToolbar::setPresetsPanelVisible(bool visible)
{
    presetsPanel.setToggleState(visible, juce::dontSendNotification);
    const auto label = visible ? "Hide Presets panel" : "Show Presets panel";
    presetsPanel.setTitle(label);
    presetsPanel.setTooltip(label);
}

void StudioToolbar::setGearPanelVisible(bool visible)
{
    gearPanel.setToggleState(visible, juce::dontSendNotification);
    const auto label = visible ? "Hide Gear panel" : "Show Gear panel";
    gearPanel.setTitle(label);
    gearPanel.setTooltip(label);
}

void StudioToolbar::setRecorderState(bool visible, bool recording, juce::StringRef leadIn, bool previewingDI)
{
    const auto leading = leadIn.isNotEmpty();
    const auto stopDI = previewingDI && !visible;
    recorder.setToggleState(visible || recording || leading || stopDI, juce::dontSendNotification);
    recorder.setButtonText(leading ? juce::String(leadIn) : recording ? "Recording" : stopDI ? "Stop DI" : "Recorder");
    const auto title = stopDI ? "Stop live DI preview" : "Open recorder";
    if (recorder.getTitle() != title)
    {
        recorder.setTitle(title);
        recorder.setTooltip(stopDI ? "Stop the recorded DI playing through the Studio rig" : "Open or close the Recorder workspace");
    }
}

void StudioToolbar::setPracticeState(bool visible, bool playing)
{
    practice.setToggleState(visible || playing, juce::dontSendNotification);
}

void StudioToolbar::setLooperState(bool visible, bool running)
{
    looper.setToggleState(visible || running, juce::dontSendNotification);
}

void StudioToolbar::setLiveState(bool visible, bool muted)
{
    live.setToggleState(visible || muted, juce::dontSendNotification);
    live.setButtonText(muted ? "Muted" : "Live");
    live.setTooltip(muted ? "Open Live to restore monitor audio" : "Open or close the Live workspace");
}

void StudioToolbar::refresh()
{
    bypass.setButtonText(bypass.getToggleState() ? "Bypass on" : "Bypass");
    const auto target = midiSwitches != nullptr ? midiSwitches->learning() : MidiSwitches::Target::none;
    const auto listening = target >= MidiSwitches::Target::rigBypass && target < MidiSwitches::Target::none;
    if (rigIsLearning != listening)
    {
        rigIsLearning = listening;
        resized();
        repaint(59, 0, 136, height);
    }
}

/// Draw one toolbar strip around a recessed, three-part preset selector.
void StudioToolbar::paint(Graphics& graphics)
{
    drawChrome(graphics, getLocalBounds(), false);
    if (!presetFrame.isEmpty())
    {
        const auto frame = presetFrame.toFloat();
        graphics.setColour(recessed);
        graphics.fillRect(frame);
        drawOutline(graphics, frame, 0.0f, border);
        graphics.setColour(border);
        const auto dividerTop = frame.getY() + 5.0f;
        const auto dividerBottom = frame.getBottom() - 5.0f;
        graphics.drawVerticalLine(preset.getX(), dividerTop, dividerBottom);
        graphics.drawVerticalLine(next.getX() - 1, dividerTop, dividerBottom);
    }

    const auto compact = getWidth() < compactToolbarWidth;
    graphics.drawImage(appIcon(), { 15.0f, 8.0f, 42.0f, 42.0f });
    if (returnToStudio.isVisible())
    {
        if (rigIsLearning)
            drawText(graphics, "LISTENING FOR MIDI", { 65, 34, 133, 13 }, 10, accent);
        return;
    }
    if (compact && !rigIsLearning)
    {
        drawText(graphics, "CYFRIN TONE", { 62, 12, 113, 34 }, 15, foreground,
                 juce::Justification::centredLeft, true);
    }
    else
    {
        drawText(graphics, "CYFRIN TONE", { 64, 9, 130, 25 }, compact ? 15.0f : 18.0f, foreground,
                 juce::Justification::centredLeft, true);
        drawText(graphics, rigIsLearning ? "LISTENING FOR MIDI" : "GUITAR STUDIO",
                 { 65, 34, 133, 13 }, 10, rigIsLearning ? accent : secondary);
    }
}

/// Fit the preset selector between brand controls and the available navigation buttons.
void StudioToolbar::resized()
{
    const auto compact = getWidth() < compactToolbarWidth;
    returnToStudio.setBounds(62, rigIsLearning ? 7 : (height - desktopButtonHeight) / 2,
                             compact ? 111 : 128, rigIsLearning ? 26 : desktopButtonHeight);
    presetsPanel.setBounds(compact ? 174 : 201, (height - desktopButtonHeight) / 2,
                           iconButtonWidth, desktopButtonHeight);
    auto area = getLocalBounds().reduced(13, (height - desktopButtonHeight) / 2);
    if (maximize != nullptr)
    {
        maximize->setBounds(area.removeFromRight(iconButtonWidth));
        area.removeFromRight(10);
    }
    if (gearPanel.isVisible())
    {
        gearPanel.setBounds(area.removeFromRight(iconButtonWidth));
        area.removeFromRight(6);
    }
    bypass.setBounds(area.removeFromRight(compact ? 79 : 88));
    if (recorder.isVisible())
    {
        area.removeFromRight(6);
        recorder.setBounds(area.removeFromRight(compact ? 76 : 88));
        area.removeFromRight(6);
        practice.setBounds(area.removeFromRight(compact ? 66 : 76));
        area.removeFromRight(6);
        looper.setBounds(area.removeFromRight(compact ? 62 : 72));
        area.removeFromRight(6);
        live.setBounds(area.removeFromRight(compact ? 60 : 68));
    }
    const auto leading = returnToStudio.isVisible() ? returnToStudio.getRight() : presetsPanel.getRight();
    const auto presetStart = std::max(leading + 6, getWidth() * 23 / 100);
    area.removeFromLeft(presetStart - area.getX());
    area.removeFromRight(10);
    presetFrame = area.removeFromLeft(std::min(getWidth() * 31 / 100, area.getWidth()));
    auto group = presetFrame.reduced(1);
    const auto arrowWidth = std::min(compact ? 28 : 34, group.getWidth() / 3);
    previous.setBounds(group.removeFromLeft(arrowWidth));
    group.removeFromLeft(1);
    next.setBounds(group.removeFromRight(arrowWidth));
    group.removeFromRight(1);
    preset.setBounds(group);
}
} // namespace cyfrin::ui
