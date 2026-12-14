#include "ui/components/tone-match/ToneMatchView.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
namespace
{
constexpr auto selectionHint = "Analyze the same guitar phrase in both recordings to calibrate the rig or compare amp and cabinet models.";
}

ToneMatchView::ToneMatchView(Processor& owner)
    : processor(owner), reference(worker, chooserOpen, "Reference", "Import an isolated guitar WAV or MP3", accent),
      dry(worker, chooserOpen, "Dry DI", "Import a dry guitar WAV or MP3", green), review(processor, worker), ranking(processor, worker)
{
    setOpaque(true);
    setTitle("Tone Match");
    heading.setText("Tone Match", juce::dontSendNotification);
    heading.setFont(font(20.0f, true));
    heading.setColour(juce::Label::textColourId, foreground);
    guide.setFont(font(13.0f));
    setStatus(selectionHint);
    calibrate.setColour(juce::TextButton::buttonColourId, amberDark);
    calibrate.onClick = [this] { startOrCancel(false); };
    rank.onClick = [this] { startOrCancel(true); };
    rank.setTooltip("Rank modeled amp and cabinet pairs in the current signal chain.");
    review.onBack = [this] { showFiles(); };
    review.onApply = [this] { applySuggestion(); };
    ranking.onBack = [this] { showFiles(); };
    ranking.onApply = [this](const ToneRigCandidate& candidate) { applySuggestion(&candidate); };
    reference.onAnalysisChanged = [this] { updateControls(); };
    dry.onAnalysisChanged = [this] { updateControls(); };
    addAndMakeVisible(heading);
    addAndMakeVisible(guide);
    addAndMakeVisible(calibrate);
    addAndMakeVisible(rank);
    addAndMakeVisible(reference);
    addAndMakeVisible(dry);
    addChildComponent(review);
    addChildComponent(ranking);
    updateControls();
}

ToneMatchView::~ToneMatchView()
{
    stopTimer();
    if (run)
        run->stop.request_stop();
    review.dismiss();
    ranking.dismiss();
    worker.removeAllJobs(true, -1);
}

void ToneMatchView::visibilityChanged()
{
    if (!isVisible())
    {
        if (review.isVisible())
            review.stopPlayback();
        if (ranking.isVisible())
            ranking.stopPlayback();
    }
}

void ToneMatchView::applySuggestion(const ToneRigCandidate* candidate)
{
    if (!measured)
        return;
    const auto showStale = [&](const String& reason)
    {
        if (candidate != nullptr)
            ranking.showStale(reason);
        else
            review.showStale(reason);
    };
    try
    {
        const auto applied = candidate != nullptr ? processor.applyRankedToneRig(*measured, *candidate)
                                                  : processor.applyToneCalibration(*measured, settings);
        if (applied)
        {
            showFiles();
            setStatus((candidate != nullptr ? "Applied amp and cabinet to " : "Applied calibration to ") + processor.presetName());
            return;
        }
        showStale("The rig changed. Go back to the files and run Tone Match again.");
    }
    catch (const std::exception& error)
    {
        showStale(String::fromUTF8(error.what()));
    }
}

void ToneMatchView::showFiles()
{
    review.dismiss();
    ranking.dismiss();
    measured.reset();
    review.setVisible(false);
    ranking.setVisible(false);
    reference.setVisible(true);
    dry.setVisible(true);
    guide.setVisible(true);
    setStatus(selectionHint);
    updateControls();
}

void ToneMatchView::updateControls()
{
    const auto showingFiles = !review.isVisible() && !ranking.isVisible();
    const auto ready = reference.hasAnalysis() && dry.hasAnalysis();
    calibrate.setVisible(showingFiles);
    rank.setVisible(showingFiles);
    calibrate.setButtonText(run && !run->ranking ? "Cancel" : "Calibrate rig");
    rank.setButtonText(run && run->ranking ? "Cancel" : "Rank amp and cab");
    calibrate.setEnabled(run ? !run->ranking && !run->stop.stop_requested() : ready);
    rank.setEnabled(run ? run->ranking && !run->stop.stop_requested() : ready);
    reference.setEnabled(!run);
    dry.setEnabled(!run);
}

void ToneMatchView::setStatus(const String& message, bool error)
{
    guide.setText(message, juce::dontSendNotification);
    guide.setTooltip(message);
    guide.setColour(juce::Label::textColourId, error ? Colour(0xfff08973) : secondary);
}

void ToneMatchView::paint(Graphics& graphics) { graphics.fillAll(background); }

void ToneMatchView::resized()
{
    auto area = getLocalBounds().reduced(14, 8);
    auto header = area.removeFromTop(28);
    calibrate.setBounds(header.removeFromRight(130));
    header.removeFromRight(6);
    rank.setBounds(header.removeFromRight(150));
    heading.setBounds(header);
    guide.setBounds(area.removeFromTop(21));
    area.removeFromTop(7);
    review.setBounds(area);
    ranking.setBounds(area);
    constexpr auto gap = 10;
    reference.setBounds(area.removeFromLeft((area.getWidth() - gap) / 2));
    area.removeFromLeft(gap);
    dry.setBounds(area);
}
} // namespace cyfrin::ui
