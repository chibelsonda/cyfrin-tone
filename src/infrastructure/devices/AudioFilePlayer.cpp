#include "infrastructure/devices/AudioFilePlayer.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
double pitchMultiplier(AudioFilePlayer::PlaybackSettings settings) noexcept
{
    return (settings.keepPitch ? 1.0 : settings.speed) * std::exp2(settings.semitones / 12.0);
}

juce::Result validatePlaybackSettings(AudioFilePlayer::PlaybackSettings settings)
{
    if (!std::isfinite(settings.speed) || settings.speed < AudioFilePlayer::minimumSpeed || settings.speed > AudioFilePlayer::maximumSpeed)
        return juce::Result::fail("Choose a speed between 50% and 150%.");
    if (settings.semitones < AudioFilePlayer::minimumTranspose || settings.semitones > AudioFilePlayer::maximumTranspose)
        return juce::Result::fail("Choose a transposition between -12 and +12 semitones.");
    return juce::Result::ok();
}

juce::Result loopFrameRange(const LoopingFileSource& source, AudioFilePlayer::LoopRegion region, juce::Range<juce::int64>& frames)
{
    const auto rate = source.fileRate();
    const auto duration = static_cast<double>(source.fileLength()) / rate;
    if (!std::isfinite(region.start) || !std::isfinite(region.end)
        || region.start < 0.0 || region.end <= region.start || region.end > std::max(duration, static_cast<double>(static_cast<float>(duration))))
        return juce::Result::fail("Set both loop points within the track.");

    const auto first = std::llround(region.start * rate);
    const auto end = std::llround(std::min(region.end, duration) * rate);
    if (end - first < std::llround(AudioFilePlayer::minimumLoopSeconds * rate))
        return juce::Result::fail("Set B at least 50 ms after A.");
    frames = { first, end };
    return juce::Result::ok();
}
}

AudioFilePlayer::~AudioFilePlayer()
{
    release();
    detachSource();
    readAhead.stopThread(-1);
}

void AudioFilePlayer::prepare(int blockSize, double rate)
{
    const std::scoped_lock lock(control);
    expectedBlockSize = std::max(1, blockSize);
    deviceRate = rate;
    // Attach after setting the new device rate so JUCE sizes the read-ahead and resampler together.
    detachSource();
    transport.prepareToPlay(expectedBlockSize, rate);
    if (source)
        attachSource(playbackSettings(), position());
    prepared.store(true);
}

void AudioFilePlayer::release()
{
    const std::scoped_lock lock(control);
    pause();
    prepared.store(false);
    transport.releaseResources();
}

juce::Result AudioFilePlayer::load(const juce::File& file)
{
    auto reader = openReader(file);
    if (!reader || reader->lengthInSamples <= 0)
        return juce::Result::fail("Could not read audio from " + file.getFileName());
    return load(std::move(reader));
}

std::unique_ptr<juce::AudioFormatReader> AudioFilePlayer::openReader(const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    return std::unique_ptr<juce::AudioFormatReader>(formats.createReaderFor(file));
}

juce::Result AudioFilePlayer::load(std::unique_ptr<juce::AudioFormatReader> reader, std::optional<LoadSettings> initial)
{
    if (!reader || reader->lengthInSamples <= 0)
        return juce::Result::fail("Could not read the backing audio.");
    if (reader->numChannels < 1 || reader->numChannels > 2)
        return juce::Result::fail("Choose a mono or stereo audio file.");

    const auto rate = reader->sampleRate;
    if (!std::isfinite(rate) || rate < 8000.0 || rate > 192000.0)
        return juce::Result::fail("Choose audio with a sample rate between 8 and 192 kHz.");
    const auto seconds = static_cast<double>(reader->lengthInSamples) / rate;
    if (seconds > 7200.0)
        return juce::Result::fail("Choose an audio file up to two hours long.");
    auto next = std::make_unique<LoopingFileSource>(std::move(reader));
    if (initial)
    {
        if (const auto result = validatePlaybackSettings(initial->playback); result.failed())
            return result;
        if (!std::isfinite(initial->position) || initial->position < 0.0
            || initial->position > std::max(seconds, static_cast<double>(static_cast<float>(seconds))))
            return juce::Result::fail("The saved playhead is outside the track.");
        if (initial->loop)
        {
            juce::Range<juce::int64> frames;
            if (const auto result = loopFrameRange(*next, *initial->loop, frames); result.failed())
                return result;
            next->setRegion(frames.getStart(), frames.getEnd());
        }
    }

    const std::scoped_lock lock(control);
    if (!readAhead.isThreadRunning() && !readAhead.startThread())
        return juce::Result::fail("Could not start audio read-ahead.");

    pause();
    detachSource();
    restSeconds = stepEvery = 0;
    source = std::move(next);
    durationSeconds.store(static_cast<float>(seconds), std::memory_order_relaxed);
    attachSource(initial ? initial->playback : playbackSettings(), initial ? initial->position : 0.0);
    return juce::Result::ok();
}

void AudioFilePlayer::attachSource(PlaybackSettings next, double resumeAt)
{
    const auto pitch = pitchMultiplier(next);
    // Stretch compensates for the tempo change introduced by resampling for pitch.
    const auto stretchSpeed = next.speed / pitch;
    juce::PositionableAudioSource* input = source.get();
    if (stretchSpeed != 1.0)
    {
        stretched = std::make_unique<PitchPreservingSource>(*source, stretchSpeed);
        input = stretched.get();
    }
    buffered = std::make_unique<juce::BufferingAudioSource>(input, readAhead, false, 32768, 2);
    transportRate = source->fileRate() * pitch;
    timelineScale = pitch * (stretched ? stretched->sourceFramesPerOutputFrame() : 1.0);
    transport.setSource(buffered.get(), 0, nullptr, transportRate, 2);
    settings.store(next, std::memory_order_relaxed);
    seekLocked(resumeAt);
    if (playback.load() != Playback::stopped)
    {
        readAheadReady();
        transport.start();
    }
}

void AudioFilePlayer::detachSource()
{
    transport.setSource(nullptr);
    buffered.reset();
    stretched.reset();
}

juce::Result AudioFilePlayer::setLoop(std::optional<LoopRegion> region)
{
    const std::scoped_lock lock(control);
    if (!source)
        return juce::Result::fail("Import a backing track first.");
    if (!region && !source->isLooping())
        return juce::Result::ok();

    juce::Range<juce::int64> frames;
    if (region)
    {
        if (const auto result = loopFrameRange(*source, *region, frames); result.failed())
            return result;
    }

    auto resumeAt = position();
    restSeconds = stepEvery = 0;
    // Detaching drains old read-ahead before its source mapping changes.
    // Leave the play state alone so a pause during an edit remains in effect.
    detachSource();
    if (region)
    {
        source->setRegion(frames.getStart(), frames.getEnd());
        if (resumeAt < source->regionStart() || resumeAt > source->lastRegionSample())
            resumeAt = source->regionStart();
    }
    else
    {
        source->clearRegion();
    }
    attachSource(playbackSettings(), resumeAt);
    return juce::Result::ok();
}

juce::Result AudioFilePlayer::setPlaybackSettings(PlaybackSettings next)
{
    if (const auto result = validatePlaybackSettings(next); result.failed())
        return result;

    const std::scoped_lock lock(control);
    const auto previous = playbackSettings();
    if (source && (!buffered || next.speed != previous.speed || pitchMultiplier(next) != pitchMultiplier(previous)))
    {
        const auto resumeAt = speedDue.load() ? source->regionStart() : position();
        const int remaining = speedDue.load() ? restFrames : 0;
        detachSource();
        attachSource(next, resumeAt);
        restFrames = remaining;
        inRest.store(remaining > 0);
    }
    else
    {
        settings.store(next, std::memory_order_relaxed);
    }
    return juce::Result::ok();
}

bool AudioFilePlayer::setRehearsal(int rest, int passes)
{
    const std::scoped_lock lock(control);
    if (rest < 0 || rest > 10 || passes < 0 || passes > 16 || playback.load() != Playback::stopped
        || !source || !source->isLooping())
        return false;
    restSeconds = rest;
    stepEvery = passes;
    seekLocked(source->regionStart());
    return true;
}

void AudioFilePlayer::resetRehearsal(double seconds) noexcept
{
    completed = restFrames = 0;
    speedDue.store(false);
    inRest.store(false);
    loopFrames = untilBoundary = 0.0;
    if (source && source->isLooping() && deviceRate > 0.0 && (restSeconds || stepEvery))
    {
        const auto scale = deviceRate / timelineScale;
        loopFrames = source->getTotalLength() * scale / source->fileRate();
        untilBoundary = loopFrames - (seconds - source->regionStart()) * scale;
    }
}

bool AudioFilePlayer::play()
{
    const std::scoped_lock lock(control);
    if (!buffered || !isPrepared())
        return false;

    rewindIfFinished();
    if (!readAheadReady())
        return false;
    transport.start();
    playback.store(Playback::manual);
    return true;
}

juce::Result AudioFilePlayer::cueForRecording()
{
    const std::scoped_lock lock(control);
    if (!buffered || !isPrepared())
        return juce::Result::fail("The backing track or audio device is unavailable.");

    rewindIfFinished();
    if (!readAheadReady())
        return juce::Result::fail("Could not buffer the backing track at the playhead.");

    transport.start();
    restSeconds = stepEvery = 0;
    resetRehearsal(position());
    playback.store(Playback::recording);
    return juce::Result::ok();
}

bool AudioFilePlayer::readAheadReady()
{
    // The resampler needs three look-ahead frames in addition to one device block.
    const auto frames = juce::roundToInt(expectedBlockSize * transportRate / deviceRate) + 3;
    return buffered->waitForNextAudioBlockReady({ nullptr, 0, frames }, 300);
}

void AudioFilePlayer::rewindIfFinished()
{
    if (transport.hasStreamFinished() || position() >= duration())
        seekLocked(source->regionStart());
}

void AudioFilePlayer::seekLocked(double seconds)
{
    const auto start = source ? source->regionStart() : 0.0;
    const auto end = source && source->isLooping() ? source->lastRegionSample() : duration();
    const auto clamped = std::clamp(seconds, start, end);
    if (source && expectedBlockSize > 0)
        transport.setPosition((clamped - start) / timelineScale);
    resetRehearsal(clamped);
    playbackSeconds.store(static_cast<float>(clamped), std::memory_order_relaxed);
}

void AudioFilePlayer::seek(double seconds)
{
    if (!std::isfinite(seconds))
        return;
    const std::scoped_lock lock(control);
    seekLocked(seconds);
}

void AudioFilePlayer::stop()
{
    const std::scoped_lock lock(control);
    pause();
    seekLocked(source ? source->regionStart() : 0.0);
}

void AudioFilePlayer::render(juce::AudioBuffer<float>& output, int frames, Playback mode)
{
    if (!isPlaying(mode))
        return;
    // Skip this block if a control operation owns our mutex. The JUCE transport
    // has separate synchronization around its read-ahead source.
    const std::unique_lock lock(control, std::try_to_lock);
    if (!lock.owns_lock())
    {
        output.clear(0, frames);
        return;
    }
    if (!isPlaying(mode) || !isPrepared())
        return;

    for (int start = 0; start < frames;)
    {
        const bool rehearsal = mode == Playback::manual && loopFrames > 0;
        if (rehearsal && (restFrames > 0 || speedDue.load()))
        {
            // Hold at A until the requested silence and any off-thread source rebuild have completed.
            const auto silent = speedDue.load() ? frames - start : std::min(restFrames, frames - start);
            output.clear(start, silent);
            restFrames = std::max(0, restFrames - silent);
            inRest.store(restFrames > 0);
            start += silent;
            continue;
        }
        auto count = std::min(expectedBlockSize, frames - start);
        if (rehearsal)
            count = static_cast<int>(std::clamp(std::llround(untilBoundary), 1LL, static_cast<long long>(count)));
        transport.getNextAudioBlock({ &output, start, count });
        start += count;
        if (rehearsal && (untilBoundary -= count) < 0.5)
        {
            untilBoundary += loopFrames;
            restFrames = juce::roundToInt(deviceRate * restSeconds);
            inRest.store(restFrames > 0);
            if (stepEvery && ++completed >= stepEvery)
            {
                completed = 0;
                speedDue.store(playbackSettings().speed < 1.0f);
            }
        }
    }
    for (int channel = 0; channel < output.getNumChannels(); ++channel)
    {
        auto* audio = output.getWritePointer(channel);
        for (int i = 0; i < frames; ++i)
            if (!std::isfinite(audio[i]))
                audio[i] = 0.0f;
    }
    if (transport.isPlaying())
    {
        const auto seconds = static_cast<float>(source->regionStart() + transport.getCurrentPosition() * timelineScale);
        playbackSeconds.store(std::min(seconds, durationSeconds.load(std::memory_order_relaxed)),
                              std::memory_order_relaxed);
    }
    else
    {
        playbackSeconds.store(durationSeconds.load(std::memory_order_relaxed), std::memory_order_relaxed);
        pause();
    }
}
} // namespace cyfrin
