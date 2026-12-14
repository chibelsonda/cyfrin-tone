#include "ui/components/tone-match/ToneMatchSourceView.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cyfrin::ui
{
namespace
{
std::filesystem::path nativePath(const juce::File& file)
{
    const auto path = file.getFullPathName();
#if JUCE_WINDOWS
    return path.toWideCharPointer();
#else
    return path.toStdString();
#endif
}

std::vector<float> waveformPeaks(const Wave& audio)
{
    constexpr std::size_t maximumPeaks = 640;
    const auto frames = audio.left.size();
    std::vector<float> peaks(std::min(maximumPeaks, frames));
    for (std::size_t i = 0; i < peaks.size(); ++i)
    {
        const auto first = static_cast<std::size_t>(static_cast<std::uint64_t>(i) * frames / peaks.size());
        const auto last = static_cast<std::size_t>(static_cast<std::uint64_t>(i + 1) * frames / peaks.size());
        for (auto frame = first; frame < last; ++frame)
        {
            peaks[i] = std::max(peaks[i], std::abs(audio.left[frame]));
            if (!audio.right.empty())
                peaks[i] = std::max(peaks[i], std::abs(audio.right[frame]));
        }
    }
    return peaks;
}

bool jobCancelled()
{
    const auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob();
    return job != nullptr && job->shouldExit();
}
} // namespace

void ToneMatchSourceView::chooseFile()
{
    if (activity != Activity::ready || chooserOpen)
        return;
    const auto directory = file == juce::File {} ? juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                                  : file.getParentDirectory();
    chooser = std::make_unique<juce::FileChooser>("Import " + name + " WAV", directory, "*.wav", true, false, this);
    chooserOpen = true;
    activity = Activity::choosing;
    updateControls();
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<ToneMatchSourceView>(this)](const juce::FileChooser& dialog)
        {
            if (!safe)
                return;
            const auto selected = dialog.getResult();
            safe->chooserOpen = false;
            safe->activity = Activity::ready;
            if (selected == juce::File {})
                safe->updateControls();
            else
                safe->importFile(selected);
        });
}

void ToneMatchSourceView::importFile(const juce::File& path)
{
    activity = Activity::working;
    setStatus("Reading " + path.getFileName());
    updateControls();
    worker.addJob(std::function<void()>([safe = juce::Component::SafePointer<ToneMatchSourceView>(this), path]
    {
        std::shared_ptr<const Source> loaded;
        std::optional<ToneReferenceProfile> result;
        juce::String error;
        try
        {
            auto audio = readToneReferenceWave(nativePath(path));
            if (jobCancelled())
                return;
            auto peaks = waveformPeaks(audio);
            loaded = std::make_shared<Source>(Source { std::move(audio), std::move(peaks) });
            result = analyzeToneReferenceRange(loaded->audio, 0.0,
                std::min<double>(loaded->duration(), ToneReferenceProfile::maxDurationSeconds));
        }
        catch (const std::exception& failure)
        {
            error = juce::String::fromUTF8(failure.what());
        }
        if (jobCancelled())
            return;
        juce::MessageManager::callAsync([safe, path, loaded = std::move(loaded), result = std::move(result), error]() mutable
        {
            if (!safe)
                return;
            if (!loaded)
            {
                safe->activity = Activity::ready;
                safe->setStatus("Import failed. " + error, true);
                safe->updateControls();
                return;
            }
            safe->file = path;
            safe->source = std::move(loaded);
            const auto& audio = safe->source->audio;
            const auto duration = safe->source->duration();
            safe->fileName.setText(path.getFileName(), juce::dontSendNotification);
            safe->fileName.setTooltip(path.getFullPathName());
            safe->metadata.setText(juce::String(duration, 2) + " s    " + juce::String(audio.rate) + " Hz    "
                + (audio.right.empty() ? "Mono" : "Stereo"), juce::dontSendNotification);
            safe->start.setText("0", false);
            safe->end.setText(juce::String(std::min<double>(duration, ToneReferenceProfile::maxDurationSeconds), 6), false);
            safe->finishAnalysis(std::move(result), error);
        });
    }));
}

void ToneMatchSourceView::analyzeSelection()
{
    if (activity != Activity::ready || !source)
        return;
    const auto range = selection();
    if (!range || range->getLength() > ToneReferenceProfile::maxDurationSeconds + 0.5 / source->audio.rate)
    {
        setStatus("Select a range inside the file of up to 60 seconds", true);
        return;
    }

    activity = Activity::working;
    profile.reset();
    setStatus("Analyzing selected range");
    updateControls();
    repaint();
    worker.addJob(std::function<void()>([safe = juce::Component::SafePointer<ToneMatchSourceView>(this), audio = source, range = *range]
    {
        std::optional<ToneReferenceProfile> result;
        juce::String error;
        try
        {
            result = analyzeToneReferenceRange(audio->audio, range.getStart(), range.getEnd());
        }
        catch (const std::exception& failure)
        {
            error = juce::String::fromUTF8(failure.what());
        }
        if (jobCancelled())
            return;
        juce::MessageManager::callAsync([safe, result = std::move(result), error]() mutable
        {
            if (safe)
                safe->finishAnalysis(std::move(result), error);
        });
    }));
}

void ToneMatchSourceView::finishAnalysis(std::optional<ToneReferenceProfile> result, const juce::String& error)
{
    activity = Activity::ready;
    profile = std::move(result);
    if (profile)
        setStatus("Analyzed " + juce::String(static_cast<double>(profile->frameCount) / profile->sampleRate, 3) + " s");
    else
        setStatus(error, true);
    updateControls();
    repaint();
}
} // namespace cyfrin::ui
