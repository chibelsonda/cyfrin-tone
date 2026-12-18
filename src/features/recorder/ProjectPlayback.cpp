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
    tailFrames = 0;
    trackCount = mixer ? std::clamp(mixer->trackCount, 0, ProjectMixSettings::maximumTracks) : 0;
    projectTempo = mixer ? mixer->tempo : 120.0;
    projectMeter = mixer ? mixer->meter : MusicalMeter {};
    tempoChanges = mixer ? mixer->tempoChanges : std::vector<ProjectTempo> {};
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
        setTouch(-1);
        routing.prepare(sampleRate, *mixer);
        if (routing.hasReturn())
            tailFrames = juce::roundToInt(sampleRate * ProjectRouting::decaySeconds);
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
    monitorWidth.reset(rate, 0.010);
    const auto normal = ProjectInputMonitorMix {};
    for (std::size_t source = 0; source < inputMonitorGains.size(); ++source)
        for (std::size_t output = 0; output < inputMonitorGains[source].size(); ++output)
        {
            auto& gain = inputMonitorGains[source][output];
            gain.reset(rate, 0.010);
            gain.setCurrentAndTargetValue(normal.gains[source][output]);
            inputCueGains[source][output].reset(rate, 0.010);
            inputCueGains[source][output].setCurrentAndTargetValue(0);
        }
}

void ProjectPlayback::setCueEnabled(bool enabled) noexcept
{
    auto previous = enabled ? Cue::off : Cue::enabled;
    cueState.compare_exchange_strong(previous, enabled ? Cue::enabled : Cue::off);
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
    stagedMonitor = route;
    const auto cue = cueEnabled() && !bypass;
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
            auto& send = inputCueGains[source][output];
            if (cue)
                send.setTargetValue(route.cueGains[source][output]);
            else
                send.setCurrentAndTargetValue(0);
            inputMonitorRouted |= send.isSmoothing();
        }

    for (std::size_t channel = 0; channel < rawMonitorReady.size(); ++channel)
    {
        const auto& gains = inputMonitorGains[ProjectInputMonitorMix::inputOne + channel];
        const auto& sends = inputCueGains[ProjectInputMonitorMix::inputOne + channel];
        const auto active = [](const auto& gain) { return gain.getCurrentValue() != 0 || gain.getTargetValue() != 0; };
        // A device can supply a larger block than expected. Omit unprepared raw input for that block.
        rawMonitorReady[channel] = static_cast<int>(channel) < std::min(channels, input.getNumChannels())
            && frames <= rawMonitorInputs.getNumSamples()
            && (std::ranges::any_of(gains, active) || (cue && std::ranges::any_of(sends, active)));
        if (rawMonitorReady[channel])
            rawMonitorInputs.copyFrom(static_cast<int>(channel), 0, input, static_cast<int>(channel), 0, frames);
    }
    return { inputMonitorRouted, route.rigInput, route.secondRigInput };
}

bool ProjectPlayback::mixInputMonitor(juce::AudioBuffer<float>& output, bool stereo, const juce::AudioBuffer<float>* second,
                                      int leadIn, juce::AudioBuffer<float>* cue) noexcept
{
    if (!inputMonitorRouted || output.getNumChannels() == 0)
        return false;

    auto* left = output.getWritePointer(0);
    auto* right = stereo && output.getNumChannels() > 1 ? output.getWritePointer(1) : nullptr;
    auto& rig = inputMonitorGains[ProjectInputMonitorMix::rig];
    auto& rigCue = inputCueGains[ProjectInputMonitorMix::rig];
    auto& secondCue = inputCueGains[ProjectInputMonitorMix::secondRig];
    auto& otherRig = inputMonitorGains[ProjectInputMonitorMix::secondRig];
    const auto* otherLeft = second != nullptr ? second->getReadPointer(0) : nullptr;
    const auto* otherRight = second != nullptr ? second->getReadPointer(1) : nullptr;
    if (!second)
        for (auto* levels : { &otherRig, &secondCue })
            for (auto& gain : *levels)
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
            for (auto* levels : { &gain, &inputCueGains[ProjectInputMonitorMix::inputOne + i] })
                for (auto& leg : *levels)
                    leg.skip(output.getNumSamples());
    }
    // Gate after both capture taps. Advance the fader ramps even when Auto suppresses this sample.
    const auto transport = mode();
    const auto punch = stagedMonitor.punch;
    const auto start = position() - leadIn;
    for (int frame = 0; frame < output.getNumSamples(); ++frame)
    {
        const auto automatic = transport == Mode::stopped || (transport == Mode::overdub
            && (punch.end == 0 || (frame >= leadIn && start + frame >= punch.start && start + frame < punch.end)));
        const auto audible = [&](std::size_t source) { return automatic || stagedMonitor.alwaysOn[source]; };
        const auto rigLeft = rig[0].getNextValue() * float(audible(ProjectInputMonitorMix::rig));
        const auto rigRight = rig[1].getNextValue() * float(audible(ProjectInputMonitorMix::rig));
        float inputLeft = 0.0f, inputRight = 0.0f;
        float cueLeft = 0.0f, cueRight = 0.0f;
        if (cue)
        {
            const auto level = float(audible(ProjectInputMonitorMix::rig));
            cueLeft = rigCue[0].getNextValue() * level * left[frame];
            cueRight = rigCue[1].getNextValue() * level * (right ? right[frame] : left[frame]);
        }
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& input = inputs[i];
            const auto sample = audible(ProjectInputMonitorMix::inputOne + input.index) && std::isfinite(input.samples[frame]) ? input.samples[frame] : 0.0f;
            auto& gain = inputMonitorGains[ProjectInputMonitorMix::inputOne + input.index];
            inputLeft += gain[0].getNextValue() * sample;
            inputRight += gain[1].getNextValue() * sample;
            if (cue)
            {
                auto& send = inputCueGains[ProjectInputMonitorMix::inputOne + inputs[i].index];
                cueLeft += send[0].getNextValue() * sample;
                cueRight += send[1].getNextValue() * sample;
            }
        }
        if (otherLeft != nullptr)
        {
            const auto level = float(audible(ProjectInputMonitorMix::secondRig));
            inputLeft += otherRig[0].getNextValue() * otherLeft[frame] * level;
            inputRight += otherRig[1].getNextValue() * otherRight[frame] * level;
            if (cue)
            {
                cueLeft += secondCue[0].getNextValue() * otherLeft[frame] * level;
                cueRight += secondCue[1].getNextValue() * otherRight[frame] * level;
            }
        }
        if (cue)
        {
            cue->setSample(0, frame, cueLeft);
            cue->setSample(1, frame, cueRight);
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

void ProjectPlayback::applyMonitorWidth(juce::AudioBuffer<float>& output) noexcept
{
    monitorWidth.setTargetValue(stagedMonitor.mono ? 0.0f : 1.0f);
    if (output.getNumChannels() < 2 || (!monitorWidth.isSmoothing() && !stagedMonitor.mono))
        return;
    auto* left = output.getWritePointer(0);
    auto* right = output.getWritePointer(1);
    for (int i = 0; i < output.getNumSamples(); ++i)
    {
        const auto mid = 0.5f * (left[i] + right[i]);
        const auto side = 0.5f * (left[i] - right[i]) * monitorWidth.getNextValue();
        left[i] = mid + side;
        right[i] = mid - side;
    }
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
    bindProjectPlayback(*source, { &decoding, loop });
    // Before publishing the first FIFO span the decoder exclusively owns the cue's DSP.
    // Prime four Hall decay times to bound seek work without losing the preceding send.
    if (mixingTracks && (routing.hasReturn() || masterEffects.isProcessing()) && frame > 0)
    {
        const auto history = static_cast<std::int64_t>(std::ceil(ProjectRouting::historySeconds * sampleRate));
        std::array<float*, ProjectMixSettings::maximumTracks * ProjectTrackGains::sourceChannels> channels {};
        for (int i = 0; i < samples.getNumChannels(); ++i)
            channels[static_cast<std::size_t>(i)] = samples.getWritePointer(i);
        for (auto start = std::max<std::int64_t>(0, frame - history); decoding.load() && start < frame;)
        {
            const auto size = static_cast<int>(std::min<std::int64_t>(mixFrames, frame - start));
            if (!source->read(channels.data(), samples.getNumChannels(), start, size))
            {
                fill.store(Fill::failed);
                return;
            }
            Meters discarded;
            sumTracks(bus[0].data(), bus[1].data(), 0, size, discarded, start);
            if (masterEffects.isProcessing())
            {
                const auto gain = masterGain.getCurrentValue();
                for (int i = 0; i < size; ++i)
                    masterEffects.process({ bus[0][i] * gain, bus[1][i] * gain });
            }
            start += size;
        }
    }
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

void ProjectPlayback::mixClick(Metronome& click, juce::AudioBuffer<float>& output, int offset, int frames,
                               std::int64_t frame, bool countIn) const noexcept
{
    auto next = std::ranges::upper_bound(tempoChanges, frame, {}, &ProjectTempo::frame);
    auto timing = next == tempoChanges.begin() ? ProjectTempo { 0, projectTempo, projectMeter } : *std::prev(next);
    while (frames > 0)
    {
        const auto span = next == tempoChanges.end() ? frames : static_cast<int>(std::min<std::int64_t>(frames, next->frame - frame));
        click.mixTimeline(output, offset, span, frame - timing.frame, timing.bpm, timing.meter, countIn);
        frame += span;
        frames -= span;
        offset += span;
        if (frames > 0)
            timing = *next++;
    }
}

ProjectPlayback::Mix ProjectPlayback::mix(juce::AudioBuffer<float>& output, int offset, int frames, Mode requested,
                                         Metronome* click, juce::AudioBuffer<float>* cue) noexcept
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
        mixTracks(output, offset, start, count, wrap, wrapped, frames, cue);
    else
        for (int channel = 0; channel < std::min(2, output.getNumChannels()); ++channel)
        {
            if (count > 0)
                output.addFrom(channel, offset, samples, channel, start, count);
            if (wrapped > 0)
                output.addFrom(channel, offset + count, samples, channel, wrap, wrapped);
        }
    // Overlap the count-in with available backing instead of adding another wait.
    if (click && requested == Mode::overdub && !click->isEnabled())
    {
        const auto first = std::max(position(), stagedMonitor.countIn.start);
        const auto last = std::min(position() + frames, stagedMonitor.countIn.end);
        if (last > first)
            mixClick(*click, cue ? *cue : output, offset + static_cast<int>(first - position()), static_cast<int>(last - first), first, true);
    }
    else if (click != nullptr && click->isEnabled())
    {
        auto startFrame = position();
        const auto length = requested == Mode::overdub ? frames : copy;
        for (int emitted = 0; emitted < length;)
        {
            const auto span = loop ? static_cast<int>(std::min<std::int64_t>(length - emitted, loop->end - startFrame))
                                   : length - emitted;
            mixClick(*click, cue ? *cue : output, offset + emitted, span, startFrame, false);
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
    if (!loop && requested == Mode::audition && remaining <= frames && tailFrames == 0)
    {
        stop();
        return release(Mix::exhausted);
    }
    return release(Mix::rendered);
}
void ProjectPlayback::TrackFaders::prepare(double rate, const ProjectTrackGains& gains) noexcept
{
    for (auto* fader : { &monoLeft, &monoRight, &stereoLeft, &stereoRight, &cueGain })
        fader->reset(rate, 0.010);
    monoLeft.setCurrentAndTargetValue(gains.monoLeft);
    monoRight.setCurrentAndTargetValue(gains.monoRight);
    stereoLeft.setCurrentAndTargetValue(gains.stereoLeft);
    stereoRight.setCurrentAndTargetValue(gains.stereoRight);
    cueGain.setCurrentAndTargetValue(gains.cue);
}

void ProjectPlayback::TrackFaders::setTarget(const ProjectTrackGains& gains) noexcept
{
    monoLeft.setTargetValue(gains.monoLeft);
    monoRight.setTargetValue(gains.monoRight);
    stereoLeft.setTargetValue(gains.stereoLeft);
    stereoRight.setTargetValue(gains.stereoRight);
    cueGain.setTargetValue(gains.cue);
}

void ProjectPlayback::TrackFaders::sendCue(const juce::AudioBuffer<float>& sources, int channel, int source,
                                           juce::AudioBuffer<float>& output, int offset, int count, Meter& levels) noexcept
{
    if (!cueGain.isSmoothing() && cueGain.getCurrentValue() == 0)
        return;
    const auto* mono = sources.getReadPointer(channel, source);
    const auto* left = sources.getReadPointer(channel + 1, source);
    const auto* right = sources.getReadPointer(channel + 2, source);
    auto* l = output.getWritePointer(0, offset);
    auto* r = output.getWritePointer(1, offset);
    for (int i = 0; i < count; ++i)
    {
        const auto gain = cueGain.getNextValue();
        const auto centre = mono[i] * (juce::MathConstants<float>::sqrt2 * 0.5f);
        const auto a = gain * (centre + left[i]), b = gain * (centre + right[i]);
        l[i] += a;
        r[i] += b;
        levels.cuePeak = std::max({ levels.cuePeak, std::abs(a), std::abs(b) });
    }
}

/// Add one track's physical mono and stereo contributions and accumulate block peak and squared energy.
void ProjectPlayback::TrackFaders::sum(const float* mono, const float* sourceL, const float* sourceR, float* left, float* right,
                                       int count, Meter& levels, ProjectRouting& routing, std::size_t lane, std::int64_t frame) noexcept
{
    const auto ramping = monoLeft.isSmoothing() || monoRight.isSmoothing() || stereoLeft.isSmoothing() || stereoRight.isSmoothing();
    const auto mix = [&](float ml, float mr, float sl, float sr, int i)
    {
        const Stereo sample { mono[i] * ml + sourceL[i] * sl, mono[i] * mr + sourceR[i] * sr };
        const auto [l, r] = routing.active(lane) ? routing.route(lane, frame + i, i, sample, &levels.hallPeak) : sample;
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

void ProjectPlayback::sumTracks(float* left, float* right, int source, int frames, Meters& meter, std::int64_t frame) noexcept
{
    routing.begin(frames);
    juce::FloatVectorOperations::clear(left, frames);
    juce::FloatVectorOperations::clear(right, frames);
    for (int i = 0; i < trackCount; ++i)
    {
        const auto index = static_cast<std::size_t>(i);
        const auto channel = i * ProjectTrackGains::sourceChannels;
        trackFaders[index].sum(samples.getReadPointer(channel, source), samples.getReadPointer(channel + 1, source),
                               samples.getReadPointer(channel + 2, source), left, right, frames, meter.tracks[index], routing, index, frame);
    }
    if (routing.hasReturn())
        for (int i = 0; i < frames; ++i)
        {
            const auto wet = routing.wet(i);
            left[i] += wet[0];
            right[i] += wet[1];
        }
}

void ProjectPlayback::mixTracks(juce::AudioBuffer<float>& output, int offset, int first, int firstCount, int second, int secondCount,
                                int blockFrames, juce::AudioBuffer<float>* cue) noexcept
{
    if (output.getNumChannels() == 0)
        return;
    routing.setTouch(touchPosition.load(std::memory_order_relaxed));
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
        for (int start = 0; start < count;)
        {
            auto frame = position() + dest + start;
            auto size = std::min(mixFrames, count - start);
            if (loop)
            {
                frame = loop->start + (frame - loop->start) % (loop->end - loop->start);
                size = static_cast<int>(std::min<std::int64_t>(size, loop->end - frame));
            }
            auto* left = bus[0].data();
            auto* right = bus[1].data();
            if (source >= 0)
            {
                sumTracks(left, right, source + start, size, measured, frame);
                if (cue)
                    for (int lane = 0; lane < trackCount; ++lane)
                    {
                        const auto index = static_cast<std::size_t>(lane);
                        trackFaders[index].sendCue(samples, lane * ProjectTrackGains::sourceChannels, source + start,
                                                  *cue, offset + dest + start, size, measured.tracks[index]);
                    }
            }
            else
            {
                // Excite the shared return with silence without advancing the project clock or click.
                routing.begin(size);
                for (int i = 0; i < size; ++i)
                {
                    const auto wet = routing.wet(i);
                    left[i] = wet[0];
                    right[i] = wet[1];
                }
            }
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
            start += size;
        }
    };
    mixSpan(first, firstCount, 0);
    mixSpan(second, secondCount, firstCount);
    const auto queued = firstCount + secondCount;
    const auto decay = std::min(tailFrames, blockFrames - queued);
    if (decay > 0)
    {
        mixSpan(-1, decay, queued);
        tailFrames -= decay;
    }
    // Hold true block peaks between UI polls. RMS uses only the current output block.
    const auto release = static_cast<float>(std::exp(-blockFrames / (0.25 * sampleRate)));
    const auto publish = [&](Meter& meter, std::size_t slot)
    {
        auto& hold = clipHold[slot];
        hold = std::max(meter.peak[0], meter.peak[1]) >= 1.0f ? clipHoldFrames : std::max(0, hold - blockFrames);
        meter.clipped = hold > 0;
        auto& envelope = peakEnvelope[slot];
        envelope[2] = std::max(meter.hallPeak, envelope[2] * release);
        meter.hallPeak = envelope[2];
        envelope[3] = std::max(meter.cuePeak, envelope[3] * release);
        meter.cuePeak = envelope[3];
        for (std::size_t channel = 0; channel < meter.peak.size(); ++channel)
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
