#include "ui/controls/DelayTimingControls.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
namespace
{
constexpr int syncWidth = 49, divisionWidth = 118, tapWidth = 40, tempoWidth = 70, gap = 5;
} // namespace

DelayTimingControls::DelayTimingControls(Processor& owner, Slot slot, DelayTiming timing) : processor(owner)
{
    sync.setTitle("Sync delay to tempo");
    sync.setClickingTogglesState(true);
    division.setTitle("Synced delay beat length");
    for (std::size_t i = 0; i < delayDivisions.size(); ++i)
        division.addItem(delayDivisions[i].name, static_cast<int>(i) + 1);
    tempo.setColour(juce::Label::textColourId, secondary);
    tempo.setFont(font(12.0f));
    tempo.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(sync);
    addAndMakeVisible(division);
    addAndMakeVisible(tempo);

    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        tap.setTitle("Tap tempo");
        tap.setTooltip("Tap quarter notes to set the standalone tempo");
        tap.onClick = [this]
        {
            const auto now = juce::Time::getMillisecondCounterHiRes();
            const auto interval = now - lastTap;
            if (lastTap > 0 && interval >= 187.5 && interval <= 2000.0)
                processor.setLocalTempo(60000.0 / interval);
            lastTap = now;
            refresh();
        };
        addAndMakeVisible(tap);
    }

    auto& state = processor.automation();
    syncLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state,
        Processor::parameterId(slot, timing.sync), sync);
    divisionLink = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state,
        Processor::parameterId(slot, timing.division), division);
    refresh();
}

int DelayTimingControls::preferredWidth() const noexcept
{
    return syncWidth + divisionWidth + tempoWidth + 2 * gap + (tap.isVisible() ? tapWidth + gap : 0);
}

void DelayTimingControls::refresh()
{
    division.setEnabled(sync.getToggleState());
    tempo.setText(String(processor.displayTempo(), 1) + " BPM", juce::dontSendNotification);
}

void DelayTimingControls::resized()
{
    auto area = getLocalBounds().withSizeKeepingCentre(getWidth(), 28);
    sync.setBounds(area.removeFromLeft(syncWidth));
    area.removeFromLeft(gap);
    division.setBounds(area.removeFromLeft(divisionWidth));
    area.removeFromLeft(gap);
    if (tap.isVisible())
    {
        tap.setBounds(area.removeFromLeft(tapWidth));
        area.removeFromLeft(gap);
    }
    tempo.setBounds(area);
}
} // namespace cyfrin::ui
