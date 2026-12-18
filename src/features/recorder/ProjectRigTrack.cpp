#include "features/recorder/RecordingProject.h"

#include "features/recorder/PortableRigAssets.h"
#include "features/recorder/TakeReamp.h"
#include "infrastructure/devices/AudioFilePlayer.h"

#include <juce_cryptography/juce_cryptography.h>

namespace cyfrin
{
namespace
{
/// Worker-owned stereo source. Preserve the live rig's history during a forward seek and retain
/// the loop's processed interval before the mixer. Other backward reads reconstruct the original rig.
class RigReader final : public juce::AudioFormatReader
{
public:
    /// Retain the decoded rig and own the dry reader. The enclosing project reader keeps
    /// the optional playback context alive until this decoder is destroyed.
    RigReader(const ProjectClip& source, std::unique_ptr<juce::AudioFormatReader> input,
              std::shared_ptr<ReampRig> snapshot, const ProjectReadContext* playback)
        : juce::AudioFormatReader(nullptr, "Live DI rig"), clip(source), dry(std::move(input)),
          rig(std::move(snapshot)), context(playback)
    {
        sampleRate = dry->sampleRate;
        numChannels = 2;
        bitsPerSample = 32;
        usesFloatingPointData = true;
        lengthInSamples = clip.length + static_cast<int>(sampleRate) * RecordingProject::rigTailSeconds;
        envelope.fadeIn = clip.fadeIn;
        envelope.fadeOut = clip.fadeOut;
        gain = juce::Decibels::decibelsToGain(clip.gainDb, -100.0f);
        restart();
    }

    /// Discard only the declared rig delay. Feed silence after the phrase and fade the last 10 ms of the tail.
    bool readSamples(int* const* dest, int channels, int offset, juce::int64 at, int count) override
    {
        try
        {
            if (!loopPrepared)
                prepareLoop();
            if (at < position)
            {
                if (at >= loopStart && at + count <= std::min(position, loopStart + loopAudio.getNumSamples()))
                {
                    for (int ch = 0; ch < std::min(channels, 2); ++ch)
                        if (dest[ch])
                            juce::FloatVectorOperations::copy(reinterpret_cast<float*>(dest[ch]) + offset,
                                loopAudio.getReadPointer(ch, static_cast<int>(at - loopStart)), count);
                    return true;
                }
                restart();
            }
            while (position < at + count)
            {
                if (audioFileJobCancelled() || (context && context->decoding && !context->decoding->load()))
                    return false;
                const auto first = position + engine->latency();
                const auto frames = static_cast<int>(std::min<juce::int64>(512, at + count - position));
                scratch.setSize(1, frames, false, false, true);
                scratch.clear();
                const int available = static_cast<int>(std::clamp<juce::int64>(clip.length - first, 0, frames));
                if (available && !dry->read(&scratch, 0, available, clip.offset + first, true, false))
                    return false;
                for (int i = 0; i < available; ++i)
                    scratch.getWritePointer(0)[i] *= gain * envelope.fadeGain(first + i, clip.length);
                const auto* output = engine->render(scratch, 0);
                if (!output)
                    return false;
                // A cue can begin in the middle of the loop. Retain its earlier samples as the
                // rig warms up so the first wrap has the same history as a continuous render.
                const auto cacheBegin = std::max(position, loopStart);
                const auto cacheEnd = std::min(position + frames, loopStart + loopAudio.getNumSamples());
                const auto firstNeeded = cacheBegin < cacheEnd ? std::min(cacheBegin, at) : at;
                for (auto frame = std::max(position, firstNeeded); frame < position + frames; ++frame)
                {
                    const auto fade = std::clamp((lengthInSamples - 1 - frame) / (0.010 * sampleRate), 0.0, 1.0);
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        const auto sample = static_cast<float>(output->getSample(ch, static_cast<int>(frame - position)) * fade);
                        if (frame >= cacheBegin && frame < cacheEnd)
                            loopAudio.setSample(ch, static_cast<int>(frame - loopStart), sample);
                        if (frame >= at && ch < channels && dest[ch])
                            reinterpret_cast<float*>(dest[ch])[offset + frame - at] = sample;
                    }
                }
                position += frames;
            }
            return true;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

private:
    /// Allocate once on the decoder after cue binding. Limit stereo float storage to 16 MiB
    /// per live lane. Longer intersections use deterministic reconstruction on each wrap.
    void prepareLoop()
    {
        loopPrepared = true;
        if (!context || !context->loop)
            return;
        constexpr int maximumFrames = 16 * 1024 * 1024 / (2 * sizeof(float));
        loopStart = std::max<std::int64_t>(0, context->loop->start - clip.start);
        const auto end = std::min<juce::int64>(lengthInSamples, context->loop->end - clip.start);
        if (end > loopStart && end - loopStart <= maximumFrames)
            loopAudio.setSize(2, static_cast<int>(end - loopStart));
    }

    /// Recreate delay lines and all internal state off the callback after a backwards seek.
    void restart()
    {
        engine = std::make_unique<PreparedRecordingRig>(*rig, static_cast<int>(sampleRate));
        position = -engine->latency();
    }

    ProjectClip clip;
    std::unique_ptr<juce::AudioFormatReader> dry;
    std::shared_ptr<ReampRig> rig;
    const ProjectReadContext* context;
    juce::AudioBuffer<float> loopAudio;
    juce::int64 loopStart = 0;
    bool loopPrepared = false;
    std::unique_ptr<PreparedRecordingRig> engine;
    TakeEdit envelope;
    juce::AudioBuffer<float> scratch { 1, 512 };
    juce::int64 position = 0;
    float gain = 1;
};

/// Hash only processing dependencies. Post-rig faders, sends, timeline placement and mute remain live.
juce::String dependencyKey(const juce::File& input, const ProjectClip& clip, const juce::MemoryBlock& state,
                           const ReampRig& rig, int rate)
{
    juce::MemoryOutputStream data;
    data.writeString("Cyfrin live DI v1");
    data.writeInt(rate);
    data.writeInt64(clip.offset);
    data.writeInt64(clip.length);
    data.writeInt64(clip.fadeIn);
    data.writeInt64(clip.fadeOut);
    data.writeFloat(clip.gainDb);
    data.writeString(juce::SHA256(state).toHexString());
    data.writeString(juce::SHA256(input).toHexString());
    for (const auto& file : rig.dependencies)
        data.writeString(juce::SHA256(file).toHexString());
    return juce::SHA256(data.getData(), data.getDataSize()).toHexString();
}

/// Construct a live reader when building a new cache. Otherwise require an exact match for a frozen lane.
std::unique_ptr<juce::AudioFormatReader> prepare(const RecordingProject& project, const ProjectTrack& track,
                                               juce::Result& status, juce::String* building, const ProjectReadContext* context)
{
    status = juce::Result::fail("Open the live rig in standalone Recorder and check the DI and its assets.");
    if (!track.rigPlayback || !project.decodeRig || track.clips.size() != 1)
        return {};
    const auto& clip = track.clips.front();
    const auto input = project.resolveAsset(clip.asset);
    auto source = AudioFilePlayer::openReader(input);
    juce::MemoryBlock state;
    if (!source || source->numChannels != 1 || source->sampleRate != project.sampleRate
        || clip.offset + clip.length > source->lengthInSamples || readRigSnapshot(project.resolveAsset(track.rig), state).failed())
        return {};
    try
    {
        auto rig = project.decodeRig(state);
        if (!rig || (rig->assetsUnchanged && !rig->assetsUnchanged()))
            return {};
        if (building || track.frozenAudio.isNotEmpty())
        {
            const auto key = dependencyKey(input, clip, state, *rig, project.sampleRate);
            if (building)
                *building = key;
            else
            {
                const auto file = project.resolveAsset(track.frozenAudio);
                auto cached = AudioFilePlayer::openReader(file);
                if (!cached || cached->numChannels != 2 || cached->sampleRate != project.sampleRate
                    || cached->lengthInSamples != clip.length + project.sampleRate * RecordingProject::rigTailSeconds
                    || key + juce::SHA256(file).toHexString() != track.freezeKey)
                {
                    status = juce::Result::fail(track.name + " freeze missing or stale. Unfreeze or rebuild from the Clip menu.");
                    return {};
                }
                status = juce::Result::ok();
                return cached;
            }
        }
        auto live = std::make_unique<RigReader>(clip, std::move(source), std::move(rig), context);
        status = juce::Result::ok();
        return live;
    }
    catch (const std::exception& e)
    {
        status = juce::Result::fail("Cannot load rig. " + juce::String::fromUTF8(e.what()));
        return {};
    }
}
} // namespace

std::unique_ptr<juce::AudioFormatReader> openProjectRig(const RecordingProject& project, const ProjectTrack& track,
                                                      juce::Result& status, const ProjectReadContext* context)
{
    return prepare(project, track, status, nullptr, context);
}

juce::Result freezeProjectRig(RecordingProject& project, int lane, const ExportControl& control)
{
    if (lane < 0 || static_cast<std::size_t>(lane) >= project.tracks.size())
        return juce::Result::fail("Select a live rig lane.");
    if (auto result = project.validate(); result.failed())
        return result;
    auto& track = project.tracks[static_cast<std::size_t>(lane)];
    juce::String key;
    auto status = juce::Result::ok();
    auto live = prepare(project, track, status, &key, nullptr);
    if (!live)
        return status;
    const auto folder = project.folder.getChildFile("audio");
    if (folder.isSymbolicLink() || folder.createDirectory().failed())
        return juce::Result::fail("Cannot create the project audio directory.");
    const auto file = folder.getChildFile("Freeze-" + juce::Uuid().toString() + ".wav");
    // A canceled render or a dependency change during verification must leave the old cache intact.
    const auto discard = juce::ScopeGuard { [&]
    {
        if (track.frozenAudio != "audio/" + file.getFileName())
            file.deleteFile();
    } };
    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}.withSampleRate(project.sampleRate).withNumChannels(2)
        .withBitsPerSample(32).withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    status = writeAudioFile(file, wav, options, [&](auto& writer)
    {
        juce::AudioBuffer<float> block(2, 4096);
        for (juce::int64 at = 0; at < live->lengthInSamples; at += 4096)
        {
            const int count = static_cast<int>(std::min<juce::int64>(4096, live->lengthInSamples - at));
            if (audioFileJobCancelled() || (control.canceled && control.canceled()))
                return juce::Result::fail("Freeze canceled.");
            if (!live->read(&block, 0, count, at, true, true) || !writer.writeFromAudioSampleBuffer(block, 0, count))
                return juce::Result::fail("Could not render the live rig.");
            if (control.progress)
                control.progress(static_cast<float>(at + count) / live->lengthInSamples);
        }
        return juce::Result::ok();
    });
    if (status.wasOk())
    {
        auto frozen = track;
        frozen.frozenAudio = "audio/" + file.getFileName();
        frozen.freezeKey = key + juce::SHA256(file).toHexString();
        if (openProjectRig(project, frozen, status))
        {
            if (audioFileJobCancelled() || (control.canceled && control.canceled()))
                return juce::Result::fail("Freeze canceled.");
            track = std::move(frozen);
        }
    }
    return status;
}
} // namespace cyfrin
