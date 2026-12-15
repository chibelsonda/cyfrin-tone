#include "ui/components/tone-match/ToneMatchReview.h"

#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
ToneMatchReview::ToneMatchReview(Processor& processor, juce::ThreadPool& worker)
    : audition(processor, worker)
{
    setTitle("Review calibration");
    apply.setColour(juce::TextButton::buttonColourId, amberDark);
    apply.onClick = [this] { if (onApply) onApply(); };
    back.onClick = [this] { if (onBack) onBack(); };
    message.setFont(font(13.0f));
    message.setColour(juce::Label::textColourId, secondary);
    message.setBorderSize({});
    addAndMakeVisible(apply);
    addAndMakeVisible(back);
    addAndMakeVisible(message);
    addChildComponent(audition);
}

void ToneMatchReview::showResult(const String& rigName, const Values& startingValues, const ToneCalibration& result,
                                 ComparisonAudition::Render render)
{
    changes.clear();
    for (const auto control : toneCalibrationControls)
    {
        const auto i = index(control);
        if (startingValues[i] != result.values[i])
            changes.push_back({ control, startingValues[i], result.values[i] });
    }
    rig = rigName;
    spectral = "Spectral error  " + String(result.beforeSpectralErrorDb, 2)
        + " to " + String(result.afterSpectralErrorDb, 2) + " dB";
    level = "Rendered RMS  " + String(result.before.rmsDbfs, 1) + " to " + String(result.after.rmsDbfs, 1) + " dBFS";
    message.setColour(juce::Label::textColourId, secondary);
    message.setText(changes.empty() ? "The current settings gave the closest accepted match." : String {}, juce::dontSendNotification);
    apply.setEnabled(!changes.empty());
    audition.setSource(changes.empty() ? ComparisonAudition::Render {} : std::move(render));
    repaint();
}

void ToneMatchReview::showStale(const String& text)
{
    message.setColour(juce::Label::textColourId, Colour(0xfff08973));
    message.setText(text, juce::dontSendNotification);
    apply.setEnabled(false);
}

void ToneMatchReview::paint(Graphics& graphics)
{
    drawPanel(graphics, panelBounds);
    auto area = panelBounds.reduced(20, 15);
    drawText(graphics, "Calibration results", area.removeFromTop(28), 18, foreground, juce::Justification::centredLeft, true);
    drawText(graphics, rig, area.removeFromTop(21), 14, foreground);
    drawText(graphics, spectral, area.removeFromTop(21), 13, secondary);
    drawText(graphics, level, area.removeFromTop(21), 13, secondary);
    area.removeFromTop(12);
    if (changes.empty())
        return;

    auto headers = area.removeFromTop(23);
    drawText(graphics, "Suggested", headers.removeFromRight(124), 12, secondary, juce::Justification::centredRight);
    drawText(graphics, "Current", headers.removeFromRight(115), 12, secondary, juce::Justification::centredRight);
    for (const auto& change : changes)
    {
        auto row = area.removeFromTop(28);
        drawDivider(graphics, static_cast<float>(row.getX()), static_cast<float>(row.getRight()), static_cast<float>(row.getY()));
        drawText(graphics, String(change.suggested, 1) + " dB", row.removeFromRight(124),
                 14, accent, juce::Justification::centredRight);
        drawText(graphics, String(change.current, 1) + " dB", row.removeFromRight(115),
                 14, foreground, juce::Justification::centredRight);
        drawText(graphics, parameters[index(change.control)].name, row, 14, foreground);
    }
}

void ToneMatchReview::resized()
{
    panelBounds = getLocalBounds().withSizeKeepingCentre(juce::jmin(getWidth(), 680), juce::jmin(getHeight(), 408));
    auto footer = panelBounds.reduced(20, 15);
    auto buttons = footer.removeFromBottom(desktopButtonHeight);
    apply.setBounds(buttons.removeFromRight(130));
    back.setBounds(buttons.removeFromLeft(110));
    message.setBounds(footer.removeFromBottom(30));
    audition.setBounds(footer.removeFromBottom(desktopButtonHeight));
}
} // namespace cyfrin::ui
