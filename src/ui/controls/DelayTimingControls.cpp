#include "ui/controls/DelayTimingControls.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

#include <cmath>

namespace cyfrin::ui
{
namespace
{
constexpr int syncWidth = 49, divisionWidth = 118, tapWidth = 40, tempoWidth = 70, gap = 5;
constexpr int dottedQuarterId = static_cast<int>(delayDivisions.size()) + 1;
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
            processor.tapLocalTempo(juce::Time::getMillisecondCounterHiRes());
            refresh();
        };
        addAndMakeVisible(tap);
    }

    auto& state = processor.automation();
    syncLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state,
        Processor::parameterId(slot, timing.sync), sync);
    const auto divisionId = Processor::parameterId(slot, timing.division);
    if (timing.division == Param::pingPongDivision)
    {
        // Preserve the original four automation values while showing the additional choice in the same menu.
        division.addItem(pingPongDottedQuarterDivision.name, dottedQuarterId);
        crosswindDivisionLink = std::make_unique<juce::ParameterAttachment>(*state.getParameter(divisionId), [this](float value)
        {
            crosswindDivisionId = static_cast<int>(std::lround(value)) + 1;
            refreshCrosswindDivision();
        });
        dottedQuarterLink = std::make_unique<juce::ParameterAttachment>(
            *state.getParameter(Processor::parameterId(slot, Param::pingPongDottedQuarter)), [this](float value)
        {
            dottedQuarter = value >= 0.5f;
            refreshCrosswindDivision();
        });
        division.onChange = [this]
        {
            const auto selection = division.getSelectedId();
            if (selection == 0)
                return;
            if (selection != dottedQuarterId)
                crosswindDivisionLink->setValueAsCompleteGesture(static_cast<float>(selection - 1));
            dottedQuarterLink->setValueAsCompleteGesture(selection == dottedQuarterId ? 1.0f : 0.0f);
        };
        crosswindDivisionLink->sendInitialUpdate();
        dottedQuarterLink->sendInitialUpdate();
    }
    else
        divisionLink = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, divisionId, division);
    refresh();
}

void DelayTimingControls::refreshCrosswindDivision()
{
    division.setSelectedId(dottedQuarter ? dottedQuarterId : crosswindDivisionId, juce::dontSendNotification);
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
