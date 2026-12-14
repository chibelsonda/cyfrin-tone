#include "ui/components/tone-match/ToneMatchView.h"

#include "apps/plugin/Processor.h"
#include "features/analyzer/StudioToneCalibration.h"
#include "features/recorder/TakeReamp.h"
#include "ui/theme/StudioTheme.h"

#include <utility>
#include <variant>

namespace cyfrin::ui
{
void ToneMatchView::startOrCancel(bool findRig)
{
    if (run)
    {
        run->stop.request_stop();
        setStatus(run->ranking ? "Canceling rig ranking" : "Canceling calibration");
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
    const auto job = run = std::make_shared<MatchRun>();
    job->ranking = findRig;
    setStatus(findRig ? "Preparing the rig comparison" : "Preparing " + rigName + " for calibration");
    updateControls();
    startTimerHz(8);

    worker.addJob(std::function<void()>([safe = juce::Component::SafePointer<ToneMatchView>(this),
                                        job, rig = std::move(rig), rigName, target = target->profile, input = *input]() mutable
    {
        std::variant<std::monostate, ToneCalibration, ToneRigRanking> result;
        String error;
        const DryPassage passage { input.profile.firstFrame, input.profile.frameCount };
        try
        {
            const auto stop = job->stop.get_token();
            const auto report = [job](unsigned trial) { job->trial.store(trial, std::memory_order_relaxed); };
            if (job->ranking)
                result = rankStudioRigs(target, *input.audio, passage, rig, stop, report);
            else
                result = calibrateStudioRig(target, *input.audio, passage, rig, stop, report);
        }
        catch (const std::exception& failure)
        {
            error = String::fromUTF8(failure.what());
        }
        juce::MessageManager::callAsync([safe, job, rig = std::move(rig), rigName, result = std::move(result), error,
                                        source = input.audio, passage]() mutable
        {
            if (!safe)
                return;
            safe->stopTimer();
            safe->run.reset();
            if (job->stop.stop_requested() || std::holds_alternative<std::monostate>(result))
            {
                if (job->stop.stop_requested())
                    safe->setStatus(job->ranking ? "Rig ranking canceled" : "Calibration canceled");
                else
                    safe->setStatus(error, true);
                safe->updateControls();
                return;
            }

            const auto baseline = safe->measured = std::make_shared<ReampRig>(std::move(rig));
            if (auto* calibration = std::get_if<ToneCalibration>(&result))
            {
                safe->settings = calibration->values;
                safe->review.showResult(rigName, baseline->primary, *calibration,
                    [baseline, source, passage, values = calibration->values](unsigned rate, std::stop_token stop)
                {
                    return renderStudioComparison(*source, passage, *baseline, values, rate, stop);
                });
                safe->review.setVisible(true);
            }
            else if (auto* matches = std::get_if<ToneRigRanking>(&result))
            {
                const ToneRigCandidate start { ampModelFor(param(baseline->primary, Param::ampModel)), baseline->primaryCabinet.model };
                safe->ranking.showResult(std::move(*matches), start, [baseline, source, passage](ToneRigCandidate candidate)
                {
                    return [baseline, source, passage, candidate](unsigned rate, std::stop_token stop)
                    {
                        return renderRankedStudioComparison(*source, passage, *baseline, candidate, rate, stop);
                    };
                });
                safe->ranking.setVisible(true);
            }
            safe->reference.setVisible(false);
            safe->dry.setVisible(false);
            safe->guide.setVisible(false);
            safe->updateControls();
        });
    }));
}

void ToneMatchView::timerCallback()
{
    if (run && !run->stop.stop_requested())
        if (const auto trial = run->trial.load(std::memory_order_relaxed); trial != 0)
            setStatus(String(run->ranking ? "Comparing pair " : "Rendering trial ") + String(trial) + " of up to "
                      + String(run->ranking ? ToneRigRanking::maxRenders : ToneCalibration::maxRenders));
}
} // namespace cyfrin::ui
