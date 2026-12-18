#include "features/recorder/TakeReamp.h"
#include "features/recorder/PortableRigAssets.h"
#include "features/recorder/RecordingProject.h"
#include "infrastructure/devices/AudioFilePlayer.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>

namespace cyfrin
{
PreparedRecordingRig::PreparedRecordingRig(const ReampRig& rig, int sampleRate)
    : playback(rig.playback), primary(rig.primary), duplicates(rig.duplicates), tempo(rig.tempo),
      bypass(rig.midiBypass), rate(sampleRate), delay(0), checkAssets(rig.assetsUnchanged)
{
    engine.prepareRig(sampleRate, rig.prepareAssets ? rig.prepareAssets(sampleRate) : Engine::RigAssets {}, rig.convolution);
    engine.setCabinetOverrides(rig.cabinetOverrides);
    if (!assetsUnchanged())
        throw std::runtime_error("The saved rig assets changed during preparation.");
    delay = static_cast<int>(engine.configuredLatency(playback.chain.included,
        param(primary, Param::studioGateLookahead) >= 0.5f, param(duplicates, Param::studioGateLookahead) >= 0.5f));
}

bool PreparedRecordingRig::assetsUnchanged() const
{
    return !checkAssets || checkAssets();
}

const juce::AudioBuffer<float>* PreparedRecordingRig::render(const juce::AudioBuffer<float>& input, int channel) noexcept
{
    const auto frames = input.getNumSamples();
    if (channel < 0 || channel >= input.getNumChannels() || frames > scratch.getNumSamples())
        return nullptr;
    auto* left = scratch.getWritePointer(0);
    auto* right = scratch.getWritePointer(1);
    juce::FloatVectorOperations::copy(left, input.getReadPointer(channel), frames);
    engine.processRack(left, right, static_cast<std::size_t>(frames), primary, duplicates, playback, tempo, bypass, {}, false);
    view.setDataToReferTo(scratch.getArrayOfWritePointers(), 2, frames);
    return &view;
}

ToneComparison makeReampComparison(const juce::File& dry, const juce::File& wet, std::int64_t dryStart,
                                  std::int64_t wetStart, std::int64_t frames, const ReampRig& rig,
                                  const ReampRig* alternate)
{
    const auto input = AudioFilePlayer::openReader(dry);
    const auto original = AudioFilePlayer::openReader(wet);
    if (!input || !original || input->numChannels != 1 || original->numChannels > 2
        || input->sampleRate != original->sampleRate || input->sampleRate < 44100.0 || input->sampleRate > 96000.0
        || dryStart < 0 || wetStart < 0)
        throw std::runtime_error("Select a linked mono DI and its original processed recording.");
    const auto rate = static_cast<int>(input->sampleRate);
    const auto length = std::min({ frames, static_cast<std::int64_t>(input->lengthInSamples) - dryStart,
        static_cast<std::int64_t>(original->lengthInSamples) - wetStart, std::int64_t(rate) * 15 });
    if (length < rate / 10)
        throw std::runtime_error("Select at least 100 ms of overlapping recorded audio.");

    const juce::ScopedNoDenormals noDenormals;
    constexpr int blockSize = 512;
    juce::AudioBuffer<float> block(1, blockSize), before(2, static_cast<int>(length));
    if (!original->read(&before, 0, static_cast<int>(length), wetStart, true, original->numChannels == 2))
        throw std::runtime_error("Could not read the original processed clip.");
    if (original->numChannels == 1)
        before.copyFrom(1, 0, before, 0, 0, static_cast<int>(length));
    ToneComparison pair;
    pair.before = { static_cast<unsigned>(rate), { before.getReadPointer(0), before.getReadPointer(0) + length },
                                                 { before.getReadPointer(1), before.getReadPointer(1) + length } };
    pair.after = { static_cast<unsigned>(rate), std::vector<float>(static_cast<std::size_t>(length)),
                                              std::vector<float>(static_cast<std::size_t>(length)) };
    // Feed up to one second of earlier DI into the rig to prime state before the selected phrase.
    const auto first = std::max<std::int64_t>(0, dryStart - rate);
    const auto render = [&](const ReampRig& snapshot, Wave& target)
    {
        auto prepared = std::make_unique<PreparedRecordingRig>(snapshot, rate);
        const auto end = dryStart + length + prepared->latency();
        for (auto begin = first; begin < end; begin += blockSize)
        {
            if (audioFileJobCancelled())
                throw std::runtime_error("Reamp comparison canceled.");
            const auto count = static_cast<int>(std::min<std::int64_t>(blockSize, end - begin));
            block.setSize(1, count, false, false, true);
            block.clear();
            const auto fromFile = static_cast<int>(std::clamp<std::int64_t>(input->lengthInSamples - begin, 0, count));
            if (fromFile > 0 && !input->read(&block, 0, fromFile, begin, true, false))
                throw std::runtime_error("Could not read the comparison DI clip.");
            const auto* rendered = prepared->render(block, 0);
            const auto position = begin - dryStart - prepared->latency();
            const auto skip = std::clamp<std::int64_t>(-position, 0, count);
            if (skip < count)
            {
                std::copy_n(rendered->getReadPointer(0, static_cast<int>(skip)), count - skip, target.left.begin() + position + skip);
                std::copy_n(rendered->getReadPointer(1, static_cast<int>(skip)), count - skip, target.right.begin() + position + skip);
            }
        }
    };
    if (alternate)
        render(*alternate, pair.before);
    render(rig, pair.after);
    pair.levels = matchToneComparisonLevel(pair.before, pair.after, static_cast<std::size_t>(length));
    return pair;
}

namespace
{
/** Align offline output to the source clock using the DSP delay actually in use.
    Hold enough audio to resolve duplicate or missing positions near a latency change.
    The file worker owns the ring and writes frames in increasing order.
*/
class ReampAlignment
{
public:
    /** Allocate bounded storage for a block and the delay range on both sides of a transition.
        @param length Output length in frames, including the reamp tail.
        @param delay Maximum active delay in frames.
        @param blockSize Maximum frames submitted between calls to write().
    */
    ReampAlignment(juce::int64 length, juce::int64 delay, int blockSize)
        : outputLength(length), holdback(delay * 2), ring(static_cast<std::size_t>(holdback + blockSize + 1)),
          output(2, blockSize) {}

    /// Stamp the rendered frames with their source positions. Blend when a delay increase repeats positions.
    void add(const juce::AudioBuffer<float>& block, int begin, int count, juce::int64 position, juce::int64 delay)
    {
        const auto first = position - delay;
        if (previousDelay != delay)
        {
            overlapStart = first;
            overlapEnd = furthest;
            changedDelay |= previousDelay >= 0;
            previousDelay = delay;
        }
        const auto* left = block.getReadPointer(0, begin);
        const auto* right = block.getReadPointer(1, begin);
        for (int i = 0; i < count; ++i)
        {
            const auto frame = first + i;
            if (frame < written || frame >= outputLength)
                continue;
            auto& slot = at(frame);
            const Stereo sample { left[i], right[i] };
            // Track both channels before integer quantization, using a -90 dBFS sample threshold.
            if (std::max(std::abs(left[i]), std::abs(right[i])) > 0.00003162278f)
                lastActive = std::max(lastActive, frame);
            if (slot.position == frame && frame <= overlapEnd)
            {
                const auto mix = static_cast<float>(frame - overlapStart + 1) / static_cast<float>(overlapEnd - overlapStart + 2);
                slot.sample = { std::lerp(slot.sample[0], sample[0], mix), std::lerp(slot.sample[1], sample[1], mix) };
            }
            else
                slot = { frame, sample };
            furthest = std::max(furthest, frame);
        }
    }

    /// Require at least one silent dotted-quarter interval (3 s at 30 BPM).
    bool settled(juce::int64 end, int rate) const noexcept { return end - lastActive > 3 * rate; }

    /** Flush only positions that can no longer receive output from a later DSP frame.
        @param processed Number of frames sent through the DSP.
        @param finalLength Exact aligned length at the last flush, or zero to retain the latency holdback.
    */
    bool write(juce::AudioFormatWriter& writer, juce::int64 processed, juce::int64 finalLength)
    {
        const auto end = finalLength > 0 ? finalLength : std::min(outputLength, processed - holdback);
        while (written < end)
        {
            const auto frames = static_cast<int>(std::min<juce::int64>(output.getNumSamples(), end - written));
            for (int i = 0; i < frames; ++i)
            {
                const auto frame = written + i;
                if (const auto& slot = at(frame); slot.position == frame)
                    last = slot.sample;
                else
                    fillGap(frame);
                output.setSample(0, i, last[0]);
                output.setSample(1, i, last[1]);
            }
            if (!writer.writeFromAudioSampleBuffer(output, 0, frames))
                return false;
            written += frames;
        }
        return true;
    }

    /// Return whether the render observed more than one active delay.
    bool delayChanged() const noexcept { return changedDelay; }

private:
    /// A saved stereo frame, tagged so an old ring entry can never fill a gap.
    struct Frame { juce::int64 position = -1; Stereo sample {}; };

    Frame& at(juce::int64 frame) { return ring[static_cast<std::size_t>(frame) % ring.size()]; }

    /// Bridge positions skipped by a delay increase without shifting later audio or inserting a hard edge.
    void fillGap(juce::int64 frame)
    {
        if (frame >= gapEnd)
        {
            gapEnd = frame + 1;
            while (gapEnd <= furthest && at(gapEnd).position != gapEnd)
                ++gapEnd;
            gapTarget = gapEnd <= furthest ? at(gapEnd).sample : Stereo {};
        }
        const auto step = 1.0f / static_cast<float>(gapEnd - frame + 1);
        last = { std::lerp(last[0], gapTarget[0], step), std::lerp(last[1], gapTarget[1], step) };
    }

    juce::int64 outputLength, holdback, written = 0, lastActive = -1;
    juce::int64 previousDelay = -1, furthest = -1, overlapStart = 0, overlapEnd = -1, gapEnd = 0;
    bool changedDelay = false;
    Stereo last {}, gapTarget {};
    std::vector<Frame> ring;
    juce::AudioBuffer<float> output;
};
} // namespace

/// Shared worker renderer for the original DI and arrangement input stems.
static TakeFileResult renderReamp(const Recorder::Take& take, const juce::File& source, const juce::File& destination,
                                  const ReampRig& rig, bool replayAutomation, bool registerVersion, const ExportControl& control,
                                  std::vector<TakeAutomationEvent> events = {})
{
    const auto canceled = [&] { return audioFileJobCancelled() || (control.canceled && control.canceled()); };
    if (canceled())
        return { juce::Result::fail("Reamp canceled."), {} };
    std::vector<TakeRoutingEvent> routingEvents;
    std::vector<TakeAssetEvent> assetEvents;
    if (replayAutomation)
        if (const auto result = readTakeAutomation(take.automationFile(), take.frames, events, &routingEvents, &assetEvents); result.failed())
            return { result, {} };
    if (!assetEvents.empty() && !rig.applyAsset)
        return { juce::Result::fail("This reamp does not support recorded rig assets."), {} };
    for (const auto& event : assetEvents)
        if (!event.sourceMatches())
            return { juce::Result::fail("Recorded rig asset is missing or changed: " + event.source.getFullPathName()), {} };
    if (take.sampleRate < Engine::minimumSampleRate || take.sampleRate > Engine::maximumSampleRate)
        return { juce::Result::fail("Reamping requires a Dry DI recorded at 22.05 to 192 kHz."), {} };
    const auto input = openTakeInput(take, source);
    if (!input.reader)
        return { juce::Result::fail("The take's Dry DI file is missing or has changed. Refresh saved takes and try again."), {} };
    if (!rig.playback.chain.valid())
        return { juce::Result::fail("The rig's signal chain is invalid."), {} };

    auto output = createTakeOutputFolder(destination, take.folder.getFileName() + " - Reamped");
    if (output.status.failed())
        return output;
    auto& folder = output.folder;

    const auto temporary = folder.getChildFile("Reamped.partial");
    const auto cleanup = juce::ScopeGuard { [&]
    {
        temporary.deleteFile();
        if (folder != juce::File {})
            folder.deleteFile();
    } };

    if (canceled())
        return { juce::Result::fail("Reamp canceled."), {} };
    auto engine = std::make_unique<Engine>();
    try
    {
        auto prepared = rig.prepareAssets ? rig.prepareAssets(take.sampleRate) : Engine::RigAssets {};
        const auto hasSpilloverRecall = std::ranges::any_of(routingEvents, [](const TakeRoutingEvent& event)
        {
            return event.presetRecall && event.spilloverRemovals != 0;
        });
        engine->prepareRig(take.sampleRate, std::move(prepared), rig.convolution, hasSpilloverRecall);
        engine->setCabinetOverrides(rig.cabinetOverrides);
    }
    catch (const std::exception& error)
    {
        return { juce::Result::fail("Could not prepare the reamp rig. " + juce::String::fromUTF8(error.what())), {} };
    }

    juce::WavAudioFormat wav;
    const auto latencyFor = [&](SlotMask members, const Values& values, const Values& duplicates)
    {
        return static_cast<juce::int64>(engine->configuredLatency(members,
            param(values, Param::studioGateLookahead) >= 0.5f, param(duplicates, Param::studioGateLookahead) >= 0.5f));
    };
    const auto latency = latencyFor(rig.playback.chain.included, rig.primary, rig.duplicates);
    const auto delayBound = events.empty() && routingEvents.empty() && assetEvents.empty()
        ? latency : static_cast<juce::int64>(engine->maximumRackLatency());
    constexpr int blockSize = 512;
    const auto length = take.frames + static_cast<juce::int64>(maximumReampTailSeconds) * take.sampleRate;
    bool reachedLimit = false;
    ReampAlignment aligned(length, delayBound, blockSize);
    const auto options = juce::AudioFormatWriterOptions{}.withSampleRate(take.sampleRate).withNumChannels(2).withBitsPerSample(24);
    const auto written = writeAudioFile(temporary, wav, options, [&](juce::AudioFormatWriter& writer)
    {
        const juce::ScopedNoDenormals noDenormals;
        juce::AudioBuffer<float> block(2, blockSize);
        auto end = take.frames + static_cast<juce::int64>(reampTailSeconds) * take.sampleRate;
        const auto progressLength = end + delayBound;
        bool firstBlock = true;
        const auto stereo = input.reader->numChannels == 2;
        auto values = rig.primary;
        auto duplicates = rig.duplicates;
        auto automation = events.begin();
        auto routing = routingEvents.begin();
        auto asset = assetEvents.begin();
        auto playback = rig.playback;
        auto tempo = rig.tempo;
        auto bypass = rig.midiBypass;
        for (juce::int64 offset = 0; offset < end + delayBound;)
        {
            if (canceled())
                return juce::Result::fail("Reamp canceled.");
            const auto frames = static_cast<int>(std::min<juce::int64>(blockSize, end + delayBound - offset));
            const auto dryFrames = static_cast<int>(std::clamp<juce::int64>(take.frames - offset, 0, frames));
            block.clear();
            if (dryFrames > 0)
            {
                if (!input.reader->read(&block, 0, dryFrames, offset, true, stereo) || input.stream->getStatus().failed())
                    return juce::Result::fail("Could not read the take's Dry DI file.");
                if (!stereo)
                    block.copyFrom(1, 0, block, 0, 0, dryFrames);
            }
            for (int begin = 0; begin < frames;)
            {
                const auto position = offset + begin;
                while (automation != events.end() && automation->frame <= position)
                {
                    auto& bank = automation->duplicate ? duplicates : values;
                    bank[static_cast<std::size_t>(automation->parameter)] = automation->value;
                    ++automation;
                }
                while (routing != routingEvents.end() && routing->frame <= position)
                {
                    for (std::size_t slot = 0; slot < slotCount; ++slot)
                        if (routing->removals.test(slot) || (playback.chain.included.test(slot) && !routing->chain.included.test(slot)))
                            playback.removalRevisions[slot] += routing->repeatedRemovals.test(slot) ? 2u : 1u;
                    playback.chain = routing->chain;
                    if (routing->presetRecall)
                        ++playback.tailRecallRevision;
                    playback.spilloverRemovals = routing->spilloverRemovals;
                    playback.spilloverEq = routing->spilloverEq;
                    tempo = routing->tempo;
                    bypass = routing->bypass;
                    ++routing;
                }
                while (asset != assetEvents.end() && asset->frame <= position)
                {
                    if (!asset->sourceMatches())
                        return juce::Result::fail("Recorded rig asset changed during rendering: " + asset->source.getFullPathName());
                    try
                    {
                        rig.applyAsset(*engine, *asset, take.sampleRate);
                    }
                    catch (const std::exception& error)
                    {
                        return juce::Result::fail("Could not load recorded rig asset. " + juce::String::fromUTF8(error.what()));
                    }
                    ++asset;
                }
                auto span = static_cast<juce::int64>(frames - begin);
                if (automation != events.end())
                    span = std::min(span, automation->frame - position);
                if (routing != routingEvents.end())
                    span = std::min(span, routing->frame - position);
                if (asset != assetEvents.end())
                    span = std::min(span, asset->frame - position);
                const auto wantedLatency = latencyFor(playback.chain.included, values, duplicates);
                // Routing swaps partway through the engine's fade. Observe that sample exactly
                // while the active delay differs from the upcoming route's delay.
                if (!firstBlock && static_cast<juce::int64>(engine->activeRackLatency()) != wantedLatency)
                    span = 1;
                engine->processRack(block.getWritePointer(0, begin), block.getWritePointer(1, begin), static_cast<std::size_t>(span),
                                    values, duplicates, playback, tempo, bypass);
                firstBlock = false;
                const auto activeLatency = static_cast<juce::int64>(engine->activeRackLatency());
                if (activeLatency > delayBound)
                    return juce::Result::fail("The rig delay exceeded the reamp alignment capacity.");
                aligned.add(block, begin, static_cast<int>(span), position, activeLatency);
                begin += static_cast<int>(span);
            }
            offset += frames;
            const auto atBoundary = offset == end + delayBound;
            const auto extend = atBoundary && !aligned.settled(end, take.sampleRate);
            reachedLimit = extend && end == length;
            if (extend && !reachedLimit)
                end += take.sampleRate;
            if (!aligned.write(writer, offset, offset == end + delayBound ? end : 0))
                return juce::Result::fail("Could not write the reamped WAV.");
            if (control.progress)
                control.progress(0.99f * static_cast<float>(std::min(offset, progressLength)) / static_cast<float>(progressLength));
        }
        return juce::Result::ok();
    });
    if (written.failed())
        return { written, {} };
    if (!input.unchanged())
        return { juce::Result::fail("The Dry DI changed during the reamp. Refresh saved takes and try again."), {} };
    if (canceled())
        return { juce::Result::fail("Reamp canceled."), {} };

    const auto target = folder.getChildFile("Reamped.wav");
    if (target.exists() || !temporary.moveFileTo(target))
        return { juce::Result::fail("Could not finish the reamped WAV in " + folder.getFullPathName()), {} };

    auto finished = std::exchange(folder, {});
    juce::StringArray notices;
    if (reachedLimit)
        notices.add("The reamp tail reached the 90-second limit.");
    if (aligned.delayChanged())
        notices.add("The recorded rig changed DSP latency. The render aligned each delay interval to the take.");
    if (registerVersion && linkReampVersion(take, target) != ReampLink::saved)
        notices.add("The render link could not be saved with the take.");
    if (control.progress)
        control.progress(1.0f);
    return { juce::Result::ok(), std::move(finished), notices.joinIntoString(" ") };
}

TakeFileResult reampTake(const Recorder::Take& take, const juce::File& destination, const ReampRig& rig,
                         bool replayAutomation, bool registerVersion, const ExportControl& control)
{
    return renderReamp(take, take.dryFile(), destination, rig, replayAutomation, registerVersion, control);
}

TakeFileResult reampCompositeExpression(const RecordingProject& project, int lane, const ProjectClip& position,
                                        const juce::File& source, const juce::File& destination, const ReampRig& rig,
                                        const ExportControl& control)
{
    if (lane < 0 || static_cast<std::size_t>(lane) >= project.tracks.size() || !project.decodeRig)
        return { juce::Result::fail("Select a recorded DI lane in the current session."), {} };
    std::vector<const ProjectClip*> phrases;
    for (const auto& clip : project.tracks[static_cast<std::size_t>(lane)].clips)
        if (!clip.mute && project.isActive(clip))
            phrases.push_back(&clip);
    std::ranges::sort(phrases, {}, &ProjectClip::start);
    constexpr std::array pedals { Param::wahPosition, Param::volumePosition, Param::expressionPitchPosition };
    std::vector<TakeAutomationEvent> events, original;
    juce::String previous;
    std::shared_ptr<ReampRig> starting;
    auto end = position.start;
    for (const auto* clip : phrases)
    {
        if (audioFileJobCancelled() || (control.canceled && control.canceled()))
            return { juce::Result::fail("Reamp canceled."), {} };
        if (clip->start < end || clip->start + clip->length > position.start + position.length)
            return { juce::Result::fail("Select a continuous DI performance without overlapping clips."), {} };
        end = clip->start + clip->length;
        if (clip->asset != previous)
        {
            const auto file = project.resolveAsset(clip->asset);
            const auto input = AudioFilePlayer::openReader(file);
            const Recorder::Take take { file.getParentDirectory() };
            juce::MemoryBlock state;
            if (!input || file != take.dryFile() || take.automationFile().isSymbolicLink() || take.rigFile().isSymbolicLink()
                || readRigSnapshot(take.rigFile(), state).failed() || !(starting = project.decodeRig(state))
                || readTakeAutomation(take.automationFile(), input->lengthInSamples, original).failed())
                return { juce::Result::fail("No usable recorded gestures for " + clip->asset + ". Render without gestures."), {} };
            std::erase_if(original, [&](const auto& event)
            {
                return std::ranges::find(pedals, static_cast<Param>(event.parameter)) == pedals.end();
            });
            if (original.empty())
                return { juce::Result::fail("No pedal movements were recorded for " + clip->asset), {} };
            previous = clip->asset;
        }
        // Restore both banks at the cut, including values last changed before the selected source interval.
        auto primary = starting->primary;
        auto duplicate = starting->duplicates;
        auto it = original.begin();
        for (; it != original.end() && it->frame <= clip->offset; ++it)
            (it->duplicate ? duplicate : primary)[static_cast<std::size_t>(it->parameter)] = it->value;
        const int first = static_cast<int>(clip->start - position.start);
        for (const auto pedal : pedals)
            for (bool second : { false, true })
                events.push_back({ first, static_cast<int>(pedal), (second ? duplicate : primary)[index(pedal)], second });
        for (; it != original.end() && it->frame < clip->offset + clip->length; ++it)
        {
            auto event = *it;
            event.frame = first + static_cast<int>(event.frame - clip->offset);
            events.push_back(event);
        }
        if (events.size() > maximumTakeAutomationEvents)
            return { juce::Result::fail("The composite exceeds the recorded gesture limit."), {} };
    }
    const Recorder::Take take { source.getParentDirectory(), position.length, project.sampleRate };
    auto output = renderReamp(take, source, destination, rig, false, false, control, events);
    if (output.status.wasOk() && writeTakeAutomation(Recorder::Take { output.folder }.automationFile(), events).failed())
        output.warning += " The rendered pedal timeline could not be saved.";
    return output;
}

TakeFileResult reampProjectInput(const Recorder::Take& take, const juce::File& source, const juce::File& destination,
                                const ReampRig& rig, bool replayAutomation, const ExportControl& control)
{
    if (source.getParentDirectory() != take.folder || source.isSymbolicLink() || (replayAutomation && source != take.dryFile()))
        return { juce::Result::fail("The selected source does not match this take's reamp settings."), {} };
    return renderReamp(take, source, destination, rig, replayAutomation, false, control);
}
} // namespace cyfrin
