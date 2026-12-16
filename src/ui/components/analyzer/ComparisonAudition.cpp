#include "ui/components/analyzer/ComparisonAudition.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
ComparisonAudition::ComparisonAudition(Processor& owner, juce::ThreadPool& jobs)
    : processor(owner), worker(jobs)
{
    before.onClick = [this] { play(ToneComparisonSide::before); };
    after.onClick = [this] { play(ToneComparisonSide::after); };
    stopButton.onClick = [this] { stop(); };
    status.setFont(font(13.0f));
    status.setBorderSize({});
    for (auto* button : { &before, &after, &stopButton })
    {
        button->setColour(juce::TextButton::buttonOnColourId, amberDark);
        addAndMakeVisible(*button);
    }
    addAndMakeVisible(status);
}

ComparisonAudition::~ComparisonAudition() { clear(); }

void ComparisonAudition::setSource(Render source, String name, String reference)
{
    clear();
    render = std::move(source);
    comparisonName = std::move(name);
    referenceName = std::move(reference);
    ready = "A  " + referenceName + "  |  B  " + comparisonName + "  |  Level matched";
    before.setTooltip("Play A, " + referenceName + ".");
    after.setTooltip("Play the " + comparisonName + ".");
    setStatus(ready);
    setVisible(static_cast<bool>(render));
}

void ComparisonAudition::clear()
{
    stop();
    processor.toneComparison().clear(prepared.get());
    prepared.reset();
    render = {};
    setVisible(false);
}

void ComparisonAudition::stop()
{
    if (request)
    {
        request->request_stop();
        request.reset();
    }
    processor.toneComparison().stop(prepared.get());
    stopTimer();
    refreshControls();
    setStatus(ready);
}

/** @brief Play cached audio for this pair or prepare it for the current device rate on a worker. */
void ComparisonAudition::play(ToneComparisonSide next)
{
    if (!render)
        return;
    if (processor.monitorMuted())
    {
        setStatus("Unmute app playback in Audio/MIDI Settings.", true);
        return;
    }

    auto& playback = processor.toneComparison();
    const auto rate = playback.sampleRate();
    if (rate == 0)
    {
        setStatus("Start the audio device or host to listen.", true);
        return;
    }
    requestedSide = next;
    if (request)
        return;
    if (playback.play(prepared, next))
    {
        timerCallback();
        startTimerHz(10);
        return;
    }

    const auto job = request = std::make_shared<std::stop_source>();
    setStatus("Preparing A/B audio");
    refreshControls();
    worker.addJob(std::function<void()>([safe = juce::Component::SafePointer<ComparisonAudition>(this),
                                        job, render = render, rate]
    {
        std::shared_ptr<const ToneComparison> clips;
        String error;
        try
        {
            clips = std::make_shared<ToneComparison>(render(rate, job->get_token()));
        }
        catch (const std::exception& failure)
        {
            error = String::fromUTF8(failure.what());
        }
        juce::MessageManager::callAsync([safe, job, clips = std::move(clips), error]
        {
            // A replaced source or canceled request can still finish before this callback runs.
            if (!safe || safe->request != job)
                return;
            safe->request.reset();
            safe->refreshControls();
            if (!clips)
            {
                safe->setStatus(error, true);
                return;
            }
            const auto rate = safe->processor.toneComparison().sampleRate();
            safe->prepared = std::move(clips);
            if (rate == safe->prepared->before.rate)
                safe->play(safe->requestedSide);
            else
                safe->setStatus("The audio device changed. Select A or B to prepare the comparison again.", true);
        });
    }));
}

/** @brief Reflect ownership and playback on the message thread, including device mute or natural end. */
void ComparisonAudition::timerCallback()
{
    if (processor.monitorMuted())
    {
        stop();
        setStatus("Unmute app playback in Audio/MIDI Settings.", true);
        return;
    }
    const auto active = processor.toneComparison().playing(prepared.get());
    if (!active)
        stopTimer();
    setStatus(active == ToneComparisonSide::before ? "Playing A (" + referenceName + ")"
              : active == ToneComparisonSide::after ? "Playing B (" + comparisonName + ")" : ready);
    refreshControls();
}

/** @brief Keep the visible message and its full tooltip in sync. */
void ComparisonAudition::setStatus(const String& text, bool error)
{
    status.setText(text, juce::dontSendNotification);
    status.setTooltip(text);
    status.setColour(juce::Label::textColourId, error ? Colour(0xfff08973) : secondary);
}

/** @brief Highlight only the side playing for this component's current comparison. */
void ComparisonAudition::refreshControls()
{
    const auto active = processor.toneComparison().playing(prepared.get());
    before.setToggleState(active == ToneComparisonSide::before, juce::dontSendNotification);
    after.setToggleState(active == ToneComparisonSide::after, juce::dontSendNotification);
    stopButton.setEnabled(request != nullptr || active.has_value());
}

/** @brief Lay out transport controls and the A/B label on one row. */
void ComparisonAudition::resized()
{
    auto area = getLocalBounds();
    before.setBounds(area.removeFromLeft(68));
    area.removeFromLeft(6);
    after.setBounds(area.removeFromLeft(68));
    area.removeFromLeft(6);
    stopButton.setBounds(area.removeFromLeft(56));
    area.removeFromLeft(12);
    status.setBounds(area);
}
} // namespace cyfrin::ui
