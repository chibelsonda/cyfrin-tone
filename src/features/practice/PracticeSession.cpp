#include "features/practice/PracticeSession.h"
#include "features/practice/PracticeSessionFile.h"

#include <algorithm>
#include <cmath>
#include <exception>

namespace cyfrin
{
namespace
{
float monitoringGain(float decibels) noexcept
{
    return juce::Decibels::decibelsToGain(decibels, PracticeSession::minimumMonitorLevel);
}

juce::Result validateLoop(const PracticeSession::LoopSelection& loop, double length)
{
    const auto inTrack = [length](double point) { return std::isfinite(point) && point >= 0.0 && point <= length; };
    if ((loop.a && !inTrack(*loop.a)) || (loop.b && !inTrack(*loop.b)))
        return juce::Result::fail("Set both loop points within the track.");
    if (loop.b && !loop.a)
        return juce::Result::fail("Set A before setting B.");
    if (loop.a && loop.b && *loop.b < *loop.a + AudioFilePlayer::minimumLoopSeconds - 1.0e-9)
        return juce::Result::fail("Set B at least 50 ms after A.");
    if (loop.enabled && (!loop.a || !loop.b))
        return juce::Result::fail("Set A and B to enable the loop.");
    return juce::Result::ok();
}
}

PracticeSession::~PracticeSession()
{
    loader.removeAllJobs(true, -1);
}

void PracticeSession::prepare(int blockSize, double rate)
{
    backing.setSize(2, std::max(1, blockSize));
    guitarGain.reset(rate, 0.02);
    backingGain.reset(rate, 0.02);
    guitarGain.setCurrentAndTargetValue(1.0f);
    backingGain.setCurrentAndTargetValue(0.0f);
    track.prepare(blockSize, rate);
    click.prepare(rate);
    pitch.prepare(rate);
}

void PracticeSession::release()
{
    track.release();
    click.release();
    pitch.release();
}

bool PracticeSession::importBackingTrack(const juce::File& file)
{
    auto expected = Operation::idle;
    if (!operation.compare_exchange_strong(expected, Operation::importTrack))
        return false;

    loader.addJob([this, file]
    {
        const auto result = [&]
        {
            try
            {
                return track.load(file);
            }
            catch (const std::exception&)
            {
                return juce::Result::fail("Could not prepare this backing track.");
            }
        }();
        {
            const std::scoped_lock lock(imports);
            if (result.wasOk())
            {
                selected.file = file;
                ++selected.revision;
                selected.loop = {};
                selected.missingBacking.reset();
            }
            selected.error = result.getErrorMessage();
            selected.notice.clear();
        }
        operation.store(Operation::idle);
    });
    return true;
}

bool PracticeSession::saveSession(const juce::File& file)
{
    auto expected = Operation::idle;
    if (!operation.compare_exchange_strong(expected, Operation::saveSession))
        return false;

    const auto current = importStatus();
    const SessionSettings snapshot { current.file, current.loop, track.playbackSettings(), track.position(), backingLevel(), guitarLevel() };
    loader.addJob([this, file, snapshot]
    {
        const auto result = [&]
        {
            try
            {
                return writePracticeSession(file, snapshot);
            }
            catch (const std::exception&)
            {
                return juce::Result::fail("Could not save the practice session.");
            }
        }();
        {
            const std::scoped_lock lock(imports);
            selected.error = result.getErrorMessage();
            selected.notice.clear();
            if (result.wasOk())
            {
                selected.sessionFile = file;
                selected.notice = "Saved session " + file.getFileName();
            }
        }
        operation.store(Operation::idle);
    });
    return true;
}

bool PracticeSession::openSession(const juce::File& file)
{
    return openSessionWithBacking(file, {});
}

bool PracticeSession::relinkBackingTrack(const juce::File& file)
{
    return file != juce::File {} && openSessionWithBacking({}, file);
}

bool PracticeSession::openSessionWithBacking(juce::File sessionFile, const juce::File& replacement)
{
    auto expected = Operation::idle;
    if (!operation.compare_exchange_strong(expected, Operation::openSession))
        return false;

    const auto relinking = replacement != juce::File {};
    if (relinking)
    {
        const std::scoped_lock lock(imports);
        if (!selected.missingBacking)
        {
            operation.store(Operation::idle);
            return false;
        }
        sessionFile = selected.missingBacking->sessionFile;
    }

    loader.addJob([this, file = std::move(sessionFile), replacement, relinking]
    {
        SessionSettings loaded;
        std::optional<MissingBacking> missing;
        const auto result = [&]
        {
            try
            {
                if (const auto read = readPracticeSession(file, loaded); read.failed())
                    return read;
                if (relinking)
                    loaded.backingTrack = replacement;
                if (!loaded.backingTrack.existsAsFile())
                {
                    if (!relinking)
                        missing = MissingBacking { file, loaded.backingTrack };
                    return juce::Result::fail("Missing backing track. " + loaded.backingTrack.getFullPathName());
                }
                auto reader = AudioFilePlayer::openReader(loaded.backingTrack);
                if (!reader || !std::isfinite(reader->sampleRate) || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
                    return juce::Result::fail("Could not read the session's backing track. " + loaded.backingTrack.getFileName());
                const auto length = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
                const auto displayedLength = static_cast<double>(static_cast<float>(length));
                if (const auto valid = validateLoop(loaded.loop, std::max(length, displayedLength)); valid.failed())
                    return valid;

                AudioFilePlayer::LoadSettings initial { loaded.playback, std::nullopt, loaded.position };
                if (loaded.loop.enabled)
                    initial.loop = AudioFilePlayer::LoopRegion { *loaded.loop.a, *loaded.loop.b };
                return track.load(std::move(reader), initial);
            }
            catch (const std::exception&)
            {
                return juce::Result::fail("Could not prepare this practice session.");
            }
        }();
        {
            const std::scoped_lock lock(imports);
            selected.error = result.getErrorMessage();
            selected.notice.clear();
            if (!relinking || result.wasOk())
                selected.missingBacking = std::move(missing);
            if (result.wasOk())
            {
                setBackingLevel(loaded.backingLevel);
                setGuitarLevel(loaded.guitarLevel);
                selected.file = std::move(loaded.backingTrack);
                selected.loop = loaded.loop;
                selected.sessionFile = file;
                selected.notice = relinking ? "Backing track relinked. Save session to keep the new location."
                                            : "Opened session " + file.getFileName();
                ++selected.revision;
            }
        }
        operation.store(Operation::idle);
    });
    return true;
}

bool PracticeSession::setLoopSelection(LoopSelection next)
{
    auto expected = Operation::idle;
    if (!operation.compare_exchange_strong(expected, Operation::updateLoop))
        return false;
    {
        const std::scoped_lock lock(imports);
        const auto result = validateLoop(next, track.duration());
        selected.error = result.getErrorMessage();
        selected.notice.clear();
        if (result.failed() || (!selected.loop.enabled && !next.enabled))
        {
            if (result.wasOk())
                selected.loop = next;
            operation.store(Operation::idle);
            return result.wasOk();
        }
    }

    loader.addJob([this, next]
    {
        const auto result = [&]
        {
            try
            {
                if (next.enabled)
                    return track.setLoop(AudioFilePlayer::LoopRegion { *next.a, *next.b });
                return track.setLoop(std::nullopt);
            }
            catch (const std::exception&)
            {
                track.pause();
                return juce::Result::fail("Could not prepare the loop.");
            }
        }();
        {
            const std::scoped_lock lock(imports);
            if (result.wasOk())
                selected.loop = next;
            selected.error = result.getErrorMessage();
        }
        operation.store(Operation::idle);
    });
    return true;
}

PracticeSession::ImportStatus PracticeSession::importStatus() const
{
    const std::scoped_lock lock(imports);
    return selected;
}

bool PracticeSession::setPlaybackSettings(AudioFilePlayer::PlaybackSettings settings)
{
    auto expected = Operation::idle;
    if (!operation.compare_exchange_strong(expected, Operation::updatePlayback))
        return false;

    loader.addJob([this, settings]
    {
        const auto result = [&]
        {
            try
            {
                return track.setPlaybackSettings(settings);
            }
            catch (const std::exception&)
            {
                track.pause();
                return juce::Result::fail("Could not update backing playback.");
            }
        }();
        {
            const std::scoped_lock lock(imports);
            selected.error = result.getErrorMessage();
            selected.notice.clear();
        }
        operation.store(Operation::idle);
    });
    return true;
}

void PracticeSession::setBackingLevel(float decibels) noexcept
{
    if (std::isfinite(decibels))
        backingDb.store(std::clamp(decibels, minimumMonitorLevel, maximumMonitorLevel), std::memory_order_relaxed);
}

void PracticeSession::setGuitarLevel(float decibels) noexcept
{
    if (std::isfinite(decibels))
        guitarDb.store(std::clamp(decibels, minimumMonitorLevel, maximumMonitorLevel), std::memory_order_relaxed);
}

bool PracticeSession::mix(juce::AudioBuffer<float>& output, int linkedFrames)
{
    const auto mode = linkedFrames > 0 ? AudioFilePlayer::Playback::recording : AudioFilePlayer::Playback::manual;
    const auto playing = track.isPlaying(mode);
    guitarGain.setTargetValue(playing ? monitoringGain(guitarLevel()) : 1.0f);
    if (playing)
        backingGain.setTargetValue(monitoringGain(backingLevel()));
    else
        backingGain.setCurrentAndTargetValue(0.0f);
    if (!playing && !guitarGain.isSmoothing())
        return false;

    const auto blockSize = backing.getNumSamples();
    if (blockSize == 0 || output.getNumChannels() == 0)
        return false;

    const auto stereo = output.getNumChannels() > 1;
    auto* left = output.getWritePointer(0);
    auto* right = stereo ? output.getWritePointer(1) : nullptr;
    for (int start = 0; start < output.getNumSamples();)
    {
        const auto count = std::min(blockSize, output.getNumSamples() - start);
        backing.clear(0, count);
        const auto musicFrames = linkedFrames > 0 ? std::min(count, linkedFrames - start) : count;
        if (playing && musicFrames > 0)
            track.render(backing, musicFrames, mode);
        const auto* trackLeft = backing.getReadPointer(0);
        const auto* trackRight = backing.getReadPointer(1);
        for (int i = 0; i < count; ++i)
        {
            const auto guitar = guitarGain.getNextValue();
            const auto music = backingGain.getNextValue();
            const auto mono = stereo ? trackLeft[i] : 0.5f * (trackLeft[i] + trackRight[i]);
            left[start + i] = std::clamp(guitar * left[start + i] + music * mono, -1.0f, 1.0f);
            if (stereo)
                right[start + i] = std::clamp(guitar * right[start + i] + music * trackRight[i], -1.0f, 1.0f);
        }
        start += count;
    }
    return true;
}
} // namespace cyfrin
