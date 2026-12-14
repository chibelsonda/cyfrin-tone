#include "ui/components/tone-match/ToneMatchAudition.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
namespace
{
constexpr auto ready = "Loudness-matched A/B";
}

ToneMatchAudition::ToneMatchAudition(Processor& owner, juce::ThreadPool& jobs)
    : processor(owner), worker(jobs)
{
    before.setTooltip("Play the current rig.");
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

void ToneMatchAudition::setSource(Render source, String name)
{
    clear();
    render = std::move(source);
    comparisonName = std::move(name);
    after.setTooltip("Play the " + comparisonName + ".");
    setVisible(static_cast<bool>(render));
}

void ToneMatchAudition::clear()
{
    stop();
    processor.toneComparison().setClips({});
    render = {};
    setVisible(false);
}

void ToneMatchAudition::stop()
{
    if (request)
    {
        request->request_stop();
        request.reset();
    }
    processor.toneComparison().stop();
    stopTimer();
    refreshControls();
    setStatus(ready);
}

void ToneMatchAudition::play(ToneComparisonSide next)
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
    if (playback.play(next))
    {
        timerCallback();
        startTimerHz(10);
        return;
    }

    const auto job = request = std::make_shared<std::stop_source>();
    setStatus("Preparing A/B audio");
    refreshControls();
    worker.addJob(std::function<void()>([safe = juce::Component::SafePointer<ToneMatchAudition>(this),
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
            if (!safe || safe->request != job)
                return;
            safe->request.reset();
            safe->refreshControls();
            if (!clips)
            {
                safe->setStatus(error, true);
                return;
            }
            auto& player = safe->processor.toneComparison();
            player.setClips(clips);
            if (player.sampleRate() == clips->before.rate)
                safe->play(safe->requestedSide);
            else
                safe->setStatus("The audio device changed. Select A or B to prepare the comparison again.", true);
        });
    }));
}

void ToneMatchAudition::timerCallback()
{
    if (processor.monitorMuted())
    {
        stop();
        setStatus("Unmute app playback in Audio/MIDI Settings.", true);
        return;
    }
    const auto active = processor.toneComparison().playing();
    if (!active)
        stopTimer();
    setStatus(active == ToneComparisonSide::before ? "Playing A (current rig)"
              : active == ToneComparisonSide::after ? "Playing B (" + comparisonName + ")" : ready);
    refreshControls();
}

void ToneMatchAudition::setStatus(const String& text, bool error)
{
    status.setText(text, juce::dontSendNotification);
    status.setTooltip(text);
    status.setColour(juce::Label::textColourId, error ? Colour(0xfff08973) : secondary);
}

void ToneMatchAudition::refreshControls()
{
    const auto active = processor.toneComparison().playing();
    before.setToggleState(active == ToneComparisonSide::before, juce::dontSendNotification);
    after.setToggleState(active == ToneComparisonSide::after, juce::dontSendNotification);
    stopButton.setEnabled(request != nullptr || active.has_value());
}

void ToneMatchAudition::resized()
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
