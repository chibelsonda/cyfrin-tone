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
    masterGain.reset(rate, 0.02);
    masterGain.setCurrentAndTargetValue(1.0f);
    microphoneGain.reset(rate, 0.02);
    microphoneGain.setCurrentAndTargetValue(0.0f);
    for (auto& pan : pans)
    {
        pan.reset(rate, 0.02);
        pan.setCurrentAndTargetValue(0.0f);
    }
    masterLimiterDsp.prepare(rate);
    limiterWasEnabled = false;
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

PracticeSession::MixerSettings PracticeSession::mixerSettings(MixerChannel channel) const noexcept
{
    const auto& strip = mixer[static_cast<std::size_t>(channel)];
    const auto switches = strip.switches.load(std::memory_order_relaxed);
    auto level = masterDb.load(std::memory_order_relaxed);
    switch (channel)
    {
        case MixerChannel::guitar: level = guitarLevel(); break;
        case MixerChannel::backing: level = backingLevel(); break;
        case MixerChannel::microphone: level = microphoneDb.load(std::memory_order_relaxed); break;
        case MixerChannel::master: break;
    }
    return { level, strip.pan.load(std::memory_order_relaxed), (switches & 1u) != 0, (switches & 2u) != 0 };
}

void PracticeSession::setMixerSettings(MixerChannel channel, MixerSettings settings) noexcept
{
    if (!std::isfinite(settings.level) || !std::isfinite(settings.pan))
        return;
    auto& strip = mixer[static_cast<std::size_t>(channel)];
    if (channel == MixerChannel::guitar)
        setGuitarLevel(settings.level);
    else if (channel == MixerChannel::backing)
        setBackingLevel(settings.level);
    else if (channel == MixerChannel::microphone)
        microphoneDb.store(std::clamp(settings.level, minimumMonitorLevel, maximumMonitorLevel), std::memory_order_relaxed);
    else
        masterDb.store(std::clamp(settings.level, minimumMonitorLevel, maximumMonitorLevel), std::memory_order_relaxed);
    strip.pan.store(std::clamp(settings.pan, -1.0f, 1.0f), std::memory_order_relaxed);
    strip.switches.store((settings.mute ? 1u : 0u) | (settings.solo && channel != MixerChannel::master ? 2u : 0u),
                         std::memory_order_relaxed);
}

PracticeSession::MixerMeter PracticeSession::mixerMeter(MixerChannel channel) const noexcept
{
    const auto& strip = mixer[static_cast<std::size_t>(channel)];
    return { strip.peak.load(std::memory_order_relaxed), strip.rms.load(std::memory_order_relaxed) };
}

juce::String PracticeSession::snapshotMixer() const
{
    const auto root = juce::DynamicObject::Ptr(new juce::DynamicObject);
    root->setProperty("version", 2);
    root->setProperty("enabled", isMixerEnabled());
    root->setProperty("limiter", masterLimiter());
    juce::Array<juce::var> strips;
    for (const auto channel : { MixerChannel::guitar, MixerChannel::backing, MixerChannel::master, MixerChannel::microphone })
    {
        const auto settings = mixerSettings(channel);
        strips.add(juce::Array<juce::var> { settings.level, settings.pan, settings.mute, settings.solo });
    }
    root->setProperty("channels", strips);
    return juce::JSON::toString(juce::var(root.get()), true);
}

juce::Result PracticeSession::restoreMixer(const juce::String& json)
{
    const auto invalid = juce::Result::fail("Could not read the take's mixer settings.");
    juce::var parsed;
    if (json.length() > 4096 || juce::JSON::parse(json, parsed).failed())
        return invalid;
    const auto* root = parsed.getDynamicObject();
    if (root == nullptr || !root->getProperty("version").isInt()
        || !root->getProperty("enabled").isBool() || !root->getProperty("limiter").isBool())
        return invalid;
    const auto* channels = root->getProperty("channels").getArray();
    const auto version = static_cast<int>(root->getProperty("version"));
    std::array<MixerSettings, 4> restored {};
    restored.back() = { -12.0f, 0.0f, true, false };
    if (channels == nullptr || (version != 1 && version != 2) || channels->size() != (version == 1 ? 3 : 4))
        return invalid;
    const auto inRange = [](const juce::var& value, double minimum, double maximum)
    {
        const auto number = static_cast<double>(value);
        return (value.isDouble() || value.isInt() || value.isInt64()) && number >= minimum && number <= maximum;
    };
    for (int index = 0; index < channels->size(); ++index)
    {
        const auto* values = channels->getReference(index).getArray();
        if (values == nullptr || values->size() != 4 || !inRange((*values)[0], minimumMonitorLevel, maximumMonitorLevel)
            || !inRange((*values)[1], -1.0, 1.0) || !(*values)[2].isBool() || !(*values)[3].isBool())
            return invalid;
        restored[static_cast<std::size_t>(index)] = { static_cast<float>((*values)[0]), static_cast<float>((*values)[1]),
                                                     static_cast<bool>((*values)[2]), static_cast<bool>((*values)[3]) };
    }
    for (std::size_t index = 0; index < restored.size(); ++index)
        setMixerSettings(static_cast<MixerChannel>(index), restored[index]);
    setMasterLimiter(static_cast<bool>(root->getProperty("limiter")));
    setMixerEnabled(static_cast<bool>(root->getProperty("enabled")));
    return juce::Result::ok();
}

bool PracticeSession::mix(juce::AudioBuffer<float>& output, int linkedFrames, const BackingTap& tap, const float* microphone)
{
    const auto mode = linkedFrames > 0 ? AudioFilePlayer::Playback::recording : AudioFilePlayer::Playback::manual;
    const auto playing = track.isPlaying(mode);
    const auto studioMix = isMixerEnabled();
    const auto guitar = mixerSettings(MixerChannel::guitar);
    const auto music = mixerSettings(MixerChannel::backing);
    const auto master = mixerSettings(MixerChannel::master);
    const auto mic = mixerSettings(MixerChannel::microphone);
    const auto micSolo = microphone != nullptr && mic.solo;
    const auto solo = studioMix && (guitar.solo || music.solo || micSolo);
    const auto guitarMuted = studioMix && (guitar.mute || (solo && !guitar.solo));
    const auto musicMuted = studioMix && (music.mute || (solo && !music.solo));
    microphoneGain.setTargetValue(studioMix && microphone != nullptr && !mic.mute && (!solo || micSolo) ? monitoringGain(mic.level) : 0.0f);
    guitarGain.setTargetValue(guitarMuted ? 0.0f : (playing || studioMix) ? monitoringGain(guitar.level) : 1.0f);
    masterGain.setTargetValue(studioMix ? master.mute ? 0.0f : monitoringGain(master.level) : 1.0f);
    pans[0].setTargetValue(studioMix ? guitar.pan : 0.0f);
    pans[1].setTargetValue(studioMix ? music.pan : 0.0f);
    pans[2].setTargetValue(studioMix ? master.pan : 0.0f);
    pans[3].setTargetValue(studioMix ? mic.pan : 0.0f);
    if (playing)
        backingGain.setTargetValue(musicMuted ? 0.0f : monitoringGain(music.level));
    else
        backingGain.setCurrentAndTargetValue(0.0f);
    if (!playing && !studioMix && !guitarGain.isSmoothing() && !masterGain.isSmoothing()
        && std::none_of(pans.begin(), pans.end(), [](const auto& pan) { return pan.isSmoothing(); }))
        return false;

    const auto blockSize = backing.getNumSamples();
    if (blockSize == 0 || output.getNumChannels() == 0)
        return false;

    const auto stereo = output.getNumChannels() > 1;
    auto* left = output.getWritePointer(0);
    auto* right = stereo ? output.getWritePointer(1) : nullptr;
    const auto useLimiter = studioMix && masterLimiter();
    if (useLimiter != limiterWasEnabled)
    {
        masterLimiterDsp.reset();
        limiterWasEnabled = useLimiter;
    }
    struct Level
    {
        float peak = 0.0f;
        double power = 0.0;
        void add(Stereo signal) noexcept
        {
            peak = std::max({ peak, std::abs(signal[0]), std::abs(signal[1]) });
            power += 0.5 * (signal[0] * signal[0] + signal[1] * signal[1]);
        }
    };
    std::array<Level, 4> measured;
    const auto panSignal = [stereo](Stereo signal, float pan)
    {
        if (stereo)
        {
            signal[0] *= 1.0f - std::max(0.0f, pan);
            signal[1] *= 1.0f + std::min(0.0f, pan);
        }
        return signal;
    };
    for (int start = 0; start < output.getNumSamples();)
    {
        const auto count = std::min(blockSize, output.getNumSamples() - start);
        backing.clear(0, count);
        const auto musicFrames = linkedFrames > 0 ? std::min(count, linkedFrames - start) : count;
        if (playing && musicFrames > 0)
            track.render(backing, musicFrames, mode);
        if (tap)
            tap(backing, start, count);
        const auto* trackLeft = backing.getReadPointer(0);
        const auto* trackRight = backing.getReadPointer(1);
        for (int i = 0; i < count; ++i)
        {
            const auto index = start + i;
            const auto guitarLevel = guitarGain.getNextValue(), backingLevel = backingGain.getNextValue();
            const auto musicLeft = stereo ? trackLeft[i] : 0.5f * (trackLeft[i] + trackRight[i]);
            const auto guitarSignal = panSignal({ guitarLevel * left[index], guitarLevel * (right ? right[index] : left[index]) },
                                               pans[0].getNextValue());
            const auto musicSignal = panSignal({ backingLevel * musicLeft, backingLevel * (stereo ? trackRight[i] : musicLeft) },
                                              pans[1].getNextValue());
            const auto micLevel = microphoneGain.getNextValue() * (microphone != nullptr ? microphone[index] : 0.0f);
            const auto micSignal = panSignal({ micLevel, micLevel }, pans[3].getNextValue());
            const auto level = masterGain.getNextValue();
            auto mix = panSignal({ level * (guitarSignal[0] + musicSignal[0] + micSignal[0]),
                                   level * (guitarSignal[1] + musicSignal[1] + micSignal[1]) },
                                 pans[2].getNextValue());
            if (studioMix)
            {
                measured[0].add(guitarSignal);
                measured[1].add(musicSignal);
                measured[2].add(mix);
                measured[3].add(micSignal);
            }
            if (useLimiter)
                mix = masterLimiterDsp.process(mix);
            left[index] = std::clamp(mix[0], -1.0f, 1.0f);
            if (right != nullptr)
                right[index] = std::clamp(mix[1], -1.0f, 1.0f);
        }
        start += count;
    }
    if (studioMix && output.getNumSamples() > 0)
        for (std::size_t channel = 0; channel < mixer.size(); ++channel)
        {
            mixer[channel].peak.store(measured[channel].peak, std::memory_order_relaxed);
            mixer[channel].rms.store(static_cast<float>(std::sqrt(measured[channel].power / output.getNumSamples())), std::memory_order_relaxed);
        }
    return true;
}
} // namespace cyfrin
