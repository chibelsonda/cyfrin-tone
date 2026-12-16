#include "features/recorder/ProjectPlayback.h"

#include "features/practice/Metronome.h"
#include "features/recorder/TakeReamp.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace cyfrin
{
ProjectPlayback::ProjectPlayback() = default;

ProjectPlayback::~ProjectPlayback()
{
    setSecondaryRig({});
    reset();
}

void ProjectPlayback::reset()
{
    stop();
    // A callback publishes consuming before checking mode a second time. Once mode is
    // stopped, later callbacks cannot touch the outgoing queue even if they enter here.
    while (consuming.load())
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    decoding.store(false);
    if (worker.joinable())
        worker.join();
    fifo.reset();
}

void ProjectPlayback::cue(std::unique_ptr<juce::AudioFormatReader> source, std::int64_t frame, std::optional<ProjectLoop> region)
{
    cueSource(std::move(source), nullptr, frame, region);
}

void ProjectPlayback::cueTracks(std::unique_ptr<juce::AudioFormatReader> source, const ProjectMixSettings& mixer,
                               std::int64_t frame, std::optional<ProjectLoop> region)
{
    cueSource(std::move(source), &mixer, frame, region);
}

void ProjectPlayback::cueSource(std::unique_ptr<juce::AudioFormatReader> source, const ProjectMixSettings* mixer,
                                std::int64_t frame, std::optional<ProjectLoop> region)
{
    reset();
    loop.reset();
    mixingTracks = mixer != nullptr;
    trackCount = mixer ? std::clamp(mixer->trackCount, 0, ProjectMixSettings::maximumTracks) : 0;
    projectTempo = mixer ? mixer->tempo : 120.0;
    projectMeter = mixer ? mixer->meter : MusicalMeter {};
    const auto channels = mixingTracks ? std::max(1, trackCount) * ProjectTrackGains::sourceChannels : 2;
    if (mixingTracks && (!source || source->numChannels != static_cast<unsigned>(channels)))
    {
        fill.store(Fill::failed);
        return;
    }
    try
    {
        samples.setSize(channels, queueFrames);
    }
    catch (const std::bad_alloc&)
    {
        fill.store(Fill::failed);
        return;
    }
    meterReady.store(false, std::memory_order_release);
    clipHold.fill(0);
    meterPeaks.fill({});
    peakEnvelope.fill({});
    if (mixer)
    {
        sampleRate = source->sampleRate;
        clipHoldFrames = juce::roundToInt(sampleRate);
        const auto gains = projectMixGains(*mixer);
        gainsTarget.publish(gains);
        for (int i = 0; i < trackCount; ++i)
            trackFaders[static_cast<std::size_t>(i)].prepare(sampleRate, gains.tracks[static_cast<std::size_t>(i)]);
        masterGain.reset(sampleRate, 0.010);
        masterGain.setCurrentAndTargetValue(gains.master);
        masterEffects.prepare(sampleRate, gains.masterProtection);
    }
    if (region && source && region->start >= 0 && region->end > region->start && region->end <= source->lengthInSamples)
    {
        loop = region;
        if (frame < region->start || frame >= region->end)
            frame = region->start;
    }
    playhead.store(frame, std::memory_order_relaxed);
    endFrame.store(source ? source->lengthInSamples : frame, std::memory_order_relaxed);
    if (!source || frame >= source->lengthInSamples)
    {
        fill.store(Fill::complete);
        return;
    }
    fill.store(Fill::active);
    decoding.store(true);
    try
    {
        worker = std::thread(&ProjectPlayback::read, this, std::move(source), frame);
    }
    catch (const std::system_error&)
    {
        fill.store(Fill::failed);
    }
}

void ProjectPlayback::setMixerSettings(const ProjectMixSettings& settings) noexcept
{
    gainsTarget.publish(projectMixGains(settings));
}

void ProjectPlayback::prepareInputMonitor(double rate, int maximumBlockSize)
{
    rawMonitorInputs.setSize(maximumRecorderInputs, std::max(maximumBlockSize, mixFrames));
    idleSecondaryOutput.setSize(2, std::max(maximumBlockSize, mixFrames));
    inputMonitorRate = juce::roundToInt(rate);
    const auto normal = ProjectInputMonitorMix {};
    for (std::size_t source = 0; source < inputMonitorGains.size(); ++source)
        for (std::size_t output = 0; output < inputMonitorGains[source].size(); ++output)
        {
            auto& gain = inputMonitorGains[source][output];
            gain.reset(rate, 0.010);
            gain.setCurrentAndTargetValue(normal.gains[source][output]);
        }
}

void ProjectPlayback::setInputMonitor(const ProjectInputMonitorMix& mix) noexcept
{
    inputMonitorTarget.publish(mix);
}

void ProjectPlayback::setSecondaryRig(std::shared_ptr<PreparedRecordingRig> rig)
{
    auto old = std::exchange(secondaryOwner, std::move(rig));
    publishedSecondary.store(secondaryOwner.get());
    if (old && old != secondaryOwner)
        while (borrowedSecondary.load() == old.get())
            std::this_thread::sleep_for(std::chrono::microseconds(100));
}

const juce::AudioBuffer<float>* ProjectPlayback::renderIdleSecondary(const juce::AudioBuffer<float>& input, int channel) noexcept
{
    if (channel < 0 || input.getNumSamples() > idleSecondaryOutput.getNumSamples())
        return nullptr;
    auto* rig = publishedSecondary.load();
    if (!rig)
        return nullptr;
    // Announce the borrow before rechecking publication. Control can then retire an old context without a callback lock.
    borrowedSecondary.store(rig);
    const auto release = juce::ScopeGuard { [this] { borrowedSecondary.store(nullptr); } };
    if (rig != publishedSecondary.load() || rig->sampleRate() != inputMonitorRate)
        return nullptr;
    const auto* output = rig->render(input, channel);
    if (!output)
        return nullptr;
    for (int leg = 0; leg < 2; ++leg)
        idleSecondaryOutput.copyFrom(leg, 0, *output, leg, 0, input.getNumSamples());
    return &idleSecondaryOutput;
}

ProjectPlayback::InputMonitorBlock ProjectPlayback::stageInputMonitor(const juce::AudioBuffer<float>& input, int channels, bool bypass) noexcept
{
    const auto route = bypass ? ProjectInputMonitorMix {} : inputMonitorTarget.read();
    inputMonitorRouted = route.active;
    const auto frames = input.getNumSamples();
    for (std::size_t source = 0; source < inputMonitorGains.size(); ++source)
        for (std::size_t output = 0; output < inputMonitorGains[source].size(); ++output)
        {
            auto& gain = inputMonitorGains[source][output];
            if (bypass)
                gain.setCurrentAndTargetValue(route.gains[source][output]);
            else
                gain.setTargetValue(route.gains[source][output]);
            inputMonitorRouted |= gain.isSmoothing();
        }

    for (std::size_t channel = 0; channel < rawMonitorReady.size(); ++channel)
    {
        const auto& gains = inputMonitorGains[ProjectInputMonitorMix::inputOne + channel];
        // A device can supply a larger block than expected. Omit unprepared raw input for that block.
        rawMonitorReady[channel] = static_cast<int>(channel) < std::min(channels, input.getNumChannels())
            && frames <= rawMonitorInputs.getNumSamples()
            && std::any_of(gains.begin(), gains.end(), [](const auto& gain)
               { return gain.getCurrentValue() != 0.0f || gain.getTargetValue() != 0.0f; });
        if (rawMonitorReady[channel])
            rawMonitorInputs.copyFrom(static_cast<int>(channel), 0, input, static_cast<int>(channel), 0, frames);
    }
    return { inputMonitorRouted, route.rigInput, route.secondRigInput };
}

bool ProjectPlayback::mixInputMonitor(juce::AudioBuffer<float>& output, bool stereo, const juce::AudioBuffer<float>* second) noexcept
{
    if (!inputMonitorRouted || output.getNumChannels() == 0)
        return false;

    auto* left = output.getWritePointer(0);
    auto* right = stereo && output.getNumChannels() > 1 ? output.getWritePointer(1) : nullptr;
    auto& rig = inputMonitorGains[ProjectInputMonitorMix::rig];
    auto& otherRig = inputMonitorGains[ProjectInputMonitorMix::secondRig];
    const auto* otherLeft = second != nullptr ? second->getReadPointer(0) : nullptr;
    const auto* otherRight = second != nullptr ? second->getReadPointer(1) : nullptr;
    if (!second)
        for (auto& gain : otherRig)
            gain.skip(output.getNumSamples());
    struct Input { const float* samples; std::size_t index; };
    std::array<Input, maximumRecorderInputs> inputs;
    std::size_t count = 0;
    for (std::size_t i = 0; i < rawMonitorReady.size(); ++i)
    {
        auto& gain = inputMonitorGains[ProjectInputMonitorMix::inputOne + i];
        if (rawMonitorReady[i])
            inputs[count++] = { rawMonitorInputs.getReadPointer(static_cast<int>(i)), i };
        else
            for (auto& leg : gain)
                leg.skip(output.getNumSamples());
    }
    for (int frame = 0; frame < output.getNumSamples(); ++frame)
    {
        const auto rigLeft = rig[0].getNextValue();
        const auto rigRight = rig[1].getNextValue();
        float inputLeft = 0.0f, inputRight = 0.0f;
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& input = inputs[i];
            const auto sample = std::isfinite(input.samples[frame]) ? input.samples[frame] : 0.0f;
            auto& gain = inputMonitorGains[ProjectInputMonitorMix::inputOne + input.index];
            inputLeft += gain[0].getNextValue() * sample;
            inputRight += gain[1].getNextValue() * sample;
        }
        if (otherLeft != nullptr)
        {
            inputLeft += otherRig[0].getNextValue() * otherLeft[frame];
            inputRight += otherRig[1].getNextValue() * otherRight[frame];
        }
        if (right)
        {
            left[frame] = rigLeft * left[frame] + inputLeft;
            right[frame] = rigRight * right[frame] + inputRight;
        }
        else
        {
            // Sum the equal-power raw input legs to unity for a centered mono source.
            constexpr auto foldDown = 0.70710678f;
            left[frame] = rigLeft * left[frame] + foldDown * (inputLeft + inputRight);
        }
    }
    return true;
}

ProjectPlayback::Meters ProjectPlayback::readMeters() noexcept
{
    if (mode() == Mode::stopped || !meterReady.load(std::memory_order_acquire))
        return {};
    return meterOutput.read();
}

bool ProjectPlayback::ready() const noexcept
{
    const auto state = fill.load();
    return state == Fill::complete || (state == Fill::active && fifo.getNumReady() >= readAheadFrames);
}

bool ProjectPlayback::failed() const noexcept { return fill.load() == Fill::failed; }

bool ProjectPlayback::isBuffering() const noexcept
{
    return mode() == Mode::audition && buffering.load(std::memory_order_relaxed);
}

bool ProjectPlayback::start(Mode requested) noexcept
{
    if (!ready() || (requested == Mode::audition && fifo.getNumReady() == 0))
        return false;
    buffering.store(false, std::memory_order_relaxed);
    playback.store(requested);
    return true;
}

void ProjectPlayback::stop() noexcept
{
    playback.store(Mode::stopped);
    decoding.store(false);
}

void ProjectPlayback::read(std::unique_ptr<juce::AudioFormatReader> source, std::int64_t frame)
{
    while (decoding.load() && frame < source->lengthInSamples)
    {
        const auto end = loop ? loop->end : source->lengthInSamples;
        const auto frames = static_cast<int>(std::min<std::int64_t>(end - frame, 2048));
        if (fifo.getFreeSpace() < frames)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }
        int start = 0, count = 0, wrap = 0, wrapped = 0;
        fifo.prepareToWrite(frames, start, count, wrap, wrapped);
        const auto decode = [&](int offset, int length, juce::int64 position)
        {
            if (!mixingTracks)
                return source->read(&samples, offset, length, position, true, true);
            std::array<float*, ProjectMixSettings::maximumTracks * ProjectTrackGains::sourceChannels> destinations {};
            const auto channels = samples.getNumChannels();
            for (int channel = 0; channel < channels; ++channel)
                destinations[static_cast<std::size_t>(channel)] = samples.getWritePointer(channel, offset);
            return source->read(destinations.data(), channels, position, length);
        };
        if (!decode(start, count, frame) || (wrapped > 0 && !decode(wrap, wrapped, frame + count)))
        {
            fill.store(Fill::failed);
            return;
        }
        fifo.finishedWrite(count + wrapped);
        frame += count + wrapped;
        if (loop && frame == loop->end)
            frame = loop->start;
    }
    if (decoding.load())
        fill.store(Fill::complete);
}

ProjectPlayback::Mix ProjectPlayback::mix(juce::AudioBuffer<float>& output, int offset, int frames, Mode requested,
                                         Metronome* click) noexcept
{
    if (frames <= 0 || playback.load() != requested)
        return Mix::inactive;

    consuming.store(true);
    const auto release = [this](Mix result)
    {
        consuming.store(false);
        return result;
    };
    if (playback.load() != requested)
        return release(Mix::inactive);

    const auto state = fill.load();
    const auto remaining = endFrame.load(std::memory_order_relaxed) - position();
    const auto needed = loop ? frames : static_cast<int>(std::clamp<std::int64_t>(remaining, 0, frames));
    const auto available = fifo.getNumReady();
    if (state == Fill::failed || (available < needed && (requested == Mode::overdub || state == Fill::complete)))
    {
        stop();
        return release(Mix::interrupted);
    }
    // During audition, retain the whole pending block and resume once read-ahead has caught up.
    // A completed reader can resume with a short final span.
    if (requested == Mode::audition)
    {
        if (available < needed || (state == Fill::active && buffering.load(std::memory_order_relaxed) && available < readAheadFrames))
        {
            buffering.store(true, std::memory_order_relaxed);
            return release(Mix::buffering);
        }
        buffering.store(false, std::memory_order_relaxed);
    }
    const auto copy = needed;
    int start = 0, count = 0, wrap = 0, wrapped = 0;
    fifo.prepareToRead(copy, start, count, wrap, wrapped);
    if (mixingTracks)
        mixTracks(output, offset, start, count, wrap, wrapped, frames);
    else
        for (int channel = 0; channel < std::min(2, output.getNumChannels()); ++channel)
        {
            if (count > 0)
                output.addFrom(channel, offset, samples, channel, start, count);
            if (wrapped > 0)
                output.addFrom(channel, offset + count, samples, channel, wrap, wrapped);
        }
    if (click != nullptr && click->isEnabled())
    {
        auto startFrame = position();
        const auto length = requested == Mode::overdub ? frames : copy;
        for (int emitted = 0; emitted < length;)
        {
            const auto span = loop ? static_cast<int>(std::min<std::int64_t>(length - emitted, loop->end - startFrame))
                                   : length - emitted;
            click->mixTimeline(output, offset + emitted, span, startFrame, projectTempo, projectMeter);
            emitted += span;
            if (loop)
                startFrame = loop->start;
        }
    }
    fifo.finishedRead(count + wrapped);
    if (loop)
        playhead.store(loop->start + (position() - loop->start + copy) % (loop->end - loop->start), std::memory_order_relaxed);
    else
        playhead.fetch_add(requested == Mode::overdub ? frames : copy, std::memory_order_relaxed);
    if (!loop && requested == Mode::audition && remaining <= frames)
    {
        stop();
        return release(Mix::exhausted);
    }
    return release(Mix::rendered);
}
void ProjectPlayback::TrackFaders::prepare(double rate, const ProjectTrackGains& gains) noexcept
{
    for (auto* fader : { &monoLeft, &monoRight, &stereoLeft, &stereoRight })
        fader->reset(rate, 0.010);
    monoLeft.setCurrentAndTargetValue(gains.monoLeft);
    monoRight.setCurrentAndTargetValue(gains.monoRight);
    stereoLeft.setCurrentAndTargetValue(gains.stereoLeft);
    stereoRight.setCurrentAndTargetValue(gains.stereoRight);
}

void ProjectPlayback::TrackFaders::setTarget(const ProjectTrackGains& gains) noexcept
{
    monoLeft.setTargetValue(gains.monoLeft);
    monoRight.setTargetValue(gains.monoRight);
    stereoLeft.setTargetValue(gains.stereoLeft);
    stereoRight.setTargetValue(gains.stereoRight);
}

/// Add one track's physical mono and stereo contributions and accumulate block peak and squared energy.
void ProjectPlayback::TrackFaders::sum(const float* mono, const float* sourceL, const float* sourceR, float* left, float* right,
                                       int count, Meter& levels) noexcept
{
    const auto ramping = monoLeft.isSmoothing() || monoRight.isSmoothing() || stereoLeft.isSmoothing() || stereoRight.isSmoothing();
    const auto mix = [&](float ml, float mr, float sl, float sr, int i)
    {
        const auto l = mono[i] * ml + sourceL[i] * sl;
        const auto r = mono[i] * mr + sourceR[i] * sr;
        left[i] += l;
        right[i] += r;
        levels.peak[0] = std::max(levels.peak[0], std::abs(l));
        levels.peak[1] = std::max(levels.peak[1], std::abs(r));
        levels.rms[0] += l * l;
        levels.rms[1] += r * r;
    };
    if (ramping)
    {
        for (int i = 0; i < count; ++i)
            mix(monoLeft.getNextValue(), monoRight.getNextValue(), stereoLeft.getNextValue(), stereoRight.getNextValue(), i);
    }
    else
    {
        const auto ml = monoLeft.getCurrentValue(), mr = monoRight.getCurrentValue();
        const auto sl = stereoLeft.getCurrentValue(), sr = stereoRight.getCurrentValue();
        if (ml != 0.0f || mr != 0.0f || sl != 0.0f || sr != 0.0f)
            for (int i = 0; i < count; ++i)
                mix(ml, mr, sl, sr, i);
    }
}

void ProjectPlayback::sumTracks(float* left, float* right, int source, int frames, Meters& meter) noexcept
{
    juce::FloatVectorOperations::clear(left, frames);
    juce::FloatVectorOperations::clear(right, frames);
    for (int i = 0; i < trackCount; ++i)
    {
        const auto index = static_cast<std::size_t>(i);
        const auto channel = i * ProjectTrackGains::sourceChannels;
        trackFaders[index].sum(samples.getReadPointer(channel, source), samples.getReadPointer(channel + 1, source),
                               samples.getReadPointer(channel + 2, source), left, right, frames, meter.tracks[index]);
    }
}

void ProjectPlayback::mixTracks(juce::AudioBuffer<float>& output, int offset, int first, int firstCount, int second, int secondCount,
                                int blockFrames) noexcept
{
    if (output.getNumChannels() == 0)
        return;
    const auto gains = gainsTarget.read();
    for (int i = 0; i < trackCount; ++i)
        trackFaders[static_cast<std::size_t>(i)].setTarget(gains.tracks[static_cast<std::size_t>(i)]);
    masterGain.setTargetValue(gains.master);
    masterEffects.setSettings(gains.masterProtection);
    const auto processEffects = masterEffects.isProcessing();
    auto* outputL = output.getWritePointer(0, offset);
    auto* outputR = output.getNumChannels() > 1 ? output.getWritePointer(1, offset) : nullptr;
    Meters measured;
    const auto mixSpan = [&](int source, int count, int dest)
    {
        for (int start = 0; start < count; start += mixFrames)
        {
            const auto size = std::min(mixFrames, count - start);
            auto* left = bus[0].data();
            auto* right = bus[1].data();
            sumTracks(left, right, source + start, size, measured);
            for (int i = 0; i < size; ++i)
            {
                const auto gain = masterGain.getNextValue();
                const Stereo frame { left[i] * gain, right[i] * gain };
                const auto [l, r] = processEffects ? masterEffects.process(frame) : frame;
                measured.master.peak[0] = std::max(measured.master.peak[0], std::abs(l));
                measured.master.peak[1] = std::max(measured.master.peak[1], std::abs(r));
                measured.master.rms[0] += l * l;
                measured.master.rms[1] += r * r;
                outputL[dest + start + i] += l;
                if (outputR)
                    outputR[dest + start + i] += r;
            }
        }
    };
    mixSpan(first, firstCount, 0);
    mixSpan(second, secondCount, firstCount);
    // Hold true block peaks between UI polls. RMS uses only the current output block.
    const auto release = static_cast<float>(std::exp(-blockFrames / (0.25 * sampleRate)));
    const auto publish = [&](Meter& meter, std::size_t slot)
    {
        auto& hold = clipHold[slot];
        hold = std::max(meter.peak[0], meter.peak[1]) >= 1.0f ? clipHoldFrames : std::max(0, hold - blockFrames);
        meter.clipped = hold > 0;
        auto& envelope = peakEnvelope[slot];
        for (std::size_t channel = 0; channel < envelope.size(); ++channel)
        {
            envelope[channel] = std::max(meter.peak[channel], envelope[channel] * release);
            meter.peak[channel] = envelope[channel];
            meter.rms[channel] = std::sqrt(meter.rms[channel] / static_cast<float>(blockFrames));
        }
    };
    for (int i = 0; i < trackCount; ++i)
        publish(measured.tracks[static_cast<std::size_t>(i)], static_cast<std::size_t>(i));
    publish(measured.master, clipHold.size() - 1);
    measured.master.gainReductionDb = masterEffects.gainReductionDb();
    meterOutput.publish(measured);
    meterReady.store(true, std::memory_order_release);
}
} // namespace cyfrin
