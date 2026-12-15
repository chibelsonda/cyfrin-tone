#include "ui/components/tone-match/ToneMatchRanking.h"

#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
namespace
{
String rigName(const ToneRigCandidate& rig)
{
    return String(ampModelNames[index(rig.amp)]) + " / " + String::fromUTF8(cabinetModels[index(rig.cabinet)].name);
}
} // namespace

ToneMatchRanking::ToneMatchRanking(Processor& processor, juce::ThreadPool& worker)
    : audition(processor, worker)
{
    setTitle("Review amp and cabinet matches");
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        rows[i].setColour(juce::TextButton::buttonOnColourId, amberDark);
        rows[i].onClick = [this, i] { if (i != selected) select(i); };
        addChildComponent(rows[i]);
    }
    apply.setColour(juce::TextButton::buttonColourId, amberDark);
    apply.onClick = [this] { if (onApply) onApply(result.candidates[selected]); };
    back.onClick = [this] { if (onBack) onBack(); };
    message.setFont(font(13.0f));
    message.setBorderSize({});
    addAndMakeVisible(apply);
    addAndMakeVisible(back);
    addAndMakeVisible(message);
    addChildComponent(audition);
}

void ToneMatchRanking::showResult(ToneRigRanking matches, ToneRigCandidate currentRig, Preview render)
{
    result = std::move(matches);
    current = currentRig;
    preview = std::move(render);
    stale = false;
    message.setTooltip({});
    baseline = "Current rig  " + rigName(current);
    if (result.startingErrorDb)
        baseline += "  (" + String(*result.startingErrorDb, 2) + " dB)";
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const auto available = i < result.candidates.size();
        if (available)
        {
            const auto& candidate = result.candidates[i];
            rows[i].setButtonText(String(i + 1) + "    " + rigName(candidate) + "    " + String(candidate.spectralErrorDb, 2) + " dB");
            rows[i].setTitle(rows[i].getButtonText());
        }
        rows[i].setVisible(available);
    }
    select(0);
    repaint();
}

void ToneMatchRanking::select(std::size_t choice)
{
    if (choice >= result.candidates.size())
        return;
    selected = choice;
    for (std::size_t i = 0; i < rows.size(); ++i)
        rows[i].setToggleState(i == selected, juce::dontSendNotification);
    const auto& candidate = result.candidates[selected];
    const auto changed = candidate.amp != current.amp || candidate.cabinet != current.cabinet;
    apply.setEnabled(!stale && changed);
    audition.setSource(changed ? preview(candidate) : ComparisonAudition::Render {}, "ranked rig");
    if (!stale)
    {
        message.setColour(juce::Label::textColourId, secondary);
        message.setText(changed ? String {} : String("This pair is already in the current rig."), juce::dontSendNotification);
    }
}

void ToneMatchRanking::showStale(const String& error)
{
    stale = true;
    apply.setEnabled(false);
    message.setColour(juce::Label::textColourId, Colour(0xfff08973));
    message.setText(error, juce::dontSendNotification);
    message.setTooltip(error);
}

void ToneMatchRanking::dismiss()
{
    audition.clear();
    preview = {};
}

void ToneMatchRanking::paint(Graphics& graphics)
{
    drawPanel(graphics, panelBounds);
    auto area = panelBounds.reduced(20, 15);
    drawText(graphics, "Amp and cabinet matches", area.removeFromTop(28), 18, foreground,
             juce::Justification::centredLeft, true);
    drawText(graphics, baseline, area.removeFromTop(22), 14, foreground);
    drawText(graphics, "Lower spectral error is closer. Overtones can break close ties.",
             area.removeFromTop(22), 13, secondary);
}

void ToneMatchRanking::resized()
{
    panelBounds = getLocalBounds().withSizeKeepingCentre(juce::jmin(getWidth(), 680), juce::jmin(getHeight(), 390));
    auto area = panelBounds.reduced(20, 15);
    area.removeFromTop(80);
    for (auto& row : rows)
    {
        row.setBounds(area.removeFromTop(29));
        area.removeFromTop(5);
    }
    auto buttons = area.removeFromBottom(desktopButtonHeight);
    back.setBounds(buttons.removeFromLeft(110));
    apply.setBounds(buttons.removeFromRight(145));
    message.setBounds(area.removeFromBottom(29));
    audition.setBounds(area.removeFromBottom(desktopButtonHeight));
}
} // namespace cyfrin::ui
