#include "ui/components/tone-match/ToneMatchView.h"

#include "apps/plugin/Processor.h"
#include "features/analyzer/StudioToneCalibration.h"
#include "features/recorder/TakeReamp.h"
#include "ui/theme/StudioTheme.h"

#include <atomic>
#include <utility>

namespace cyfrin::ui
{
namespace
{
constexpr auto selectionHint = "Analyze the same guitar phrase in both recordings to calibrate the current rig.";
}

struct ToneMatchView::CalibrationRun
{
    std::stop_source stop;
    std::atomic<unsigned> trial { 0 };
};

struct ToneMatchView::Suggestion
{
    ReampRig measured;
    Values settings;
};

ToneMatchView::ToneMatchView(Processor& owner)
    : processor(owner), reference(worker, chooserOpen, "Reference", "Import an isolated guitar WAV", accent),
      dry(worker, chooserOpen, "Dry DI", "Import a dry guitar WAV", green), review(processor, worker)
{
    setOpaque(true);
    setTitle("Tone Match");
    heading.setText("Tone Match", juce::dontSendNotification);
    heading.setFont(font(20.0f, true));
    heading.setColour(juce::Label::textColourId, foreground);
    guide.setFont(font(13.0f));
    setStatus(selectionHint);
    calibrate.setColour(juce::TextButton::buttonColourId, amberDark);
    calibrate.onClick = [this] { startOrCancel(); };
    review.onBack = [this] { showFiles(); };
    review.onApply = [this] { applySuggestion(); };
    reference.onAnalysisChanged = [this] { updateControls(); };
    dry.onAnalysisChanged = [this] { updateControls(); };
    addAndMakeVisible(heading);
    addAndMakeVisible(guide);
    addAndMakeVisible(calibrate);
    addAndMakeVisible(reference);
    addAndMakeVisible(dry);
    addChildComponent(review);
    updateControls();
}

ToneMatchView::~ToneMatchView()
{
    stopTimer();
    if (run)
        run->stop.request_stop();
    review.dismiss();
    worker.removeAllJobs(true, -1);
}

void ToneMatchView::visibilityChanged()
{
    if (!isVisible())
        review.stopPlayback();
}

void ToneMatchView::startOrCancel()
{
    if (run)
    {
        run->stop.request_stop();
        setStatus("Canceling calibration");
        updateControls();
        return;
    }

    const auto target = reference.analyzedPassage();
    const auto input = dry.analyzedPassage();
    if (!target || !input)
        return;

    ReampRig rig;
    try
    {
        rig = processor.snapshotReampRig();
    }
    catch (const std::exception& error)
    {
        setStatus(String::fromUTF8(error.what()), true);
        return;
    }

    const auto rigName = processor.presetName();
    const auto job = run = std::make_shared<CalibrationRun>();
    setStatus("Preparing " + rigName + " for calibration");
    updateControls();
    startTimerHz(8);

    worker.addJob(std::function<void()>([safe = juce::Component::SafePointer<ToneMatchView>(this),
                                        job, rig = std::move(rig), rigName, target = target->profile, input = *input]() mutable
    {
        std::optional<ToneCalibration> result;
        String error;
        try
        {
            result = calibrateStudioRig(target, *input.audio, { input.profile.firstFrame, input.profile.frameCount },
                rig, job->stop.get_token(), [job](unsigned trial) { job->trial.store(trial, std::memory_order_relaxed); });
        }
        catch (const std::exception& failure)
        {
            error = String::fromUTF8(failure.what());
        }
        juce::MessageManager::callAsync([safe, job, rig = std::move(rig), rigName, result = std::move(result), error, input]() mutable
        {
            if (!safe)
                return;
            safe->stopTimer();
            safe->run.reset();
            if (job->stop.stop_requested())
                safe->setStatus("Calibration canceled");
            else if (!result)
                safe->setStatus(error, true);
            else
            {
                const auto suggestion = safe->suggestion = std::make_shared<Suggestion>(Suggestion { std::move(rig), result->values });
                safe->review.showResult(rigName, suggestion->measured.primary, *result, [suggestion, input](unsigned rate, std::stop_token stop)
                {
                    return renderStudioComparison(*input.audio, { input.profile.firstFrame, input.profile.frameCount },
                                                  suggestion->measured, suggestion->settings, rate, stop);
                });
                safe->reference.setVisible(false);
                safe->dry.setVisible(false);
                safe->review.setVisible(true);
                safe->guide.setVisible(false);
            }
            safe->updateControls();
        });
    }));
}

void ToneMatchView::timerCallback()
{
    if (run && !run->stop.stop_requested())
        if (const auto trial = run->trial.load(std::memory_order_relaxed); trial != 0)
            setStatus("Rendering trial " + String(trial) + " of up to " + String(ToneCalibration::maxRenders));
}

void ToneMatchView::applySuggestion()
{
    if (!suggestion)
        return;
    try
    {
        if (processor.applyToneCalibration(suggestion->measured, suggestion->settings))
        {
            showFiles();
            setStatus("Applied calibration to " + processor.presetName());
            return;
        }
        review.showStale("The rig changed. Go back to the files and calibrate again.");
    }
    catch (const std::exception& error)
    {
        review.showStale(String::fromUTF8(error.what()));
    }
}

void ToneMatchView::showFiles()
{
    review.dismiss();
    suggestion.reset();
    review.setVisible(false);
    reference.setVisible(true);
    dry.setVisible(true);
    guide.setVisible(true);
    setStatus(selectionHint);
    updateControls();
}

void ToneMatchView::updateControls()
{
    calibrate.setVisible(!review.isVisible());
    calibrate.setButtonText(run ? "Cancel" : "Calibrate rig");
    calibrate.setEnabled(run ? !run->stop.stop_requested() : reference.hasAnalysis() && dry.hasAnalysis());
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
    heading.setBounds(header);
    guide.setBounds(area.removeFromTop(21));
    area.removeFromTop(7);
    review.setBounds(area);
    constexpr auto gap = 10;
    reference.setBounds(area.removeFromLeft((area.getWidth() - gap) / 2));
    area.removeFromLeft(gap);
    dry.setBounds(area);
}
} // namespace cyfrin::ui
