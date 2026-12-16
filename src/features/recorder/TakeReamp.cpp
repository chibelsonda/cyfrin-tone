#include "features/recorder/TakeReamp.h"
#include "infrastructure/devices/AudioFilePlayer.h"

#include <algorithm>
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
                                  std::int64_t wetStart, std::int64_t frames, const ReampRig& rig)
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
    auto prepared = std::make_unique<PreparedRecordingRig>(rig, rate);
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
            std::copy_n(rendered->getReadPointer(0, static_cast<int>(skip)), count - skip, pair.after.left.begin() + position + skip);
            std::copy_n(rendered->getReadPointer(1, static_cast<int>(skip)), count - skip, pair.after.right.begin() + position + skip);
        }
    }
    pair.levels = matchToneComparisonLevel(pair.before, pair.after, static_cast<std::size_t>(length));
    return pair;
}

/// Shared worker renderer for the original DI and arrangement input stems.
static TakeFileResult renderReamp(const Recorder::Take& take, const juce::File& source, const juce::File& destination,
                                  const ReampRig& rig, bool replayAutomation, bool registerVersion, const ExportControl& control)
{
    const auto canceled = [&] { return audioFileJobCancelled() || (control.canceled && control.canceled()); };
    if (canceled())
        return { juce::Result::fail("Reamp canceled."), {} };
    std::vector<TakeAutomationEvent> events;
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
    const auto latencyFor = [&](SlotMask members)
    {
        return static_cast<juce::int64>(engine->configuredLatency(members,
            param(rig.primary, Param::studioGateLookahead) >= 0.5f, param(rig.duplicates, Param::studioGateLookahead) >= 0.5f));
    };
    const auto latency = latencyFor(rig.playback.chain.included);
    auto changesLatency = std::ranges::any_of(events, [](const auto& event)
    {
        return event.parameter == static_cast<int>(Param::studioGateLookahead);
    }) || std::ranges::any_of(routingEvents, [&](const auto& event)
    {
        return latencyFor(event.chain.included) != latency;
    });
    const auto options = juce::AudioFormatWriterOptions{}.withSampleRate(take.sampleRate).withNumChannels(2).withBitsPerSample(24);
    const auto written = writeAudioFile(temporary, wav, options, [&](juce::AudioFormatWriter& writer)
    {
        const juce::ScopedNoDenormals noDenormals;
        constexpr int blockSize = 512;
        juce::AudioBuffer<float> block(2, blockSize);
        const auto totalFrames = take.frames + latency + static_cast<juce::int64>(reampTailSeconds) * take.sampleRate;
        const auto stereo = input.reader->numChannels == 2;
        auto values = rig.primary;
        auto duplicates = rig.duplicates;
        auto automation = events.begin();
        auto routing = routingEvents.begin();
        auto asset = assetEvents.begin();
        auto playback = rig.playback;
        auto tempo = rig.tempo;
        auto bypass = rig.midiBypass;
        for (juce::int64 offset = 0; offset < totalFrames; offset += blockSize)
        {
            if (canceled())
                return juce::Result::fail("Reamp canceled.");
            const auto frames = static_cast<int>(std::min<juce::int64>(blockSize, totalFrames - offset));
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
                        const auto previousLatency = latencyFor(playback.chain.included);
                        rig.applyAsset(*engine, *asset, take.sampleRate);
                        changesLatency = changesLatency || latencyFor(playback.chain.included) != previousLatency;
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
                engine->processRack(block.getWritePointer(0, begin), block.getWritePointer(1, begin), static_cast<std::size_t>(span),
                                    values, duplicates, playback, tempo, bypass);
                begin += static_cast<int>(span);
            }
            const auto skip = static_cast<int>(std::clamp<juce::int64>(latency - offset, 0, frames));
            if (skip < frames && !writer.writeFromAudioSampleBuffer(block, skip, frames - skip))
                return juce::Result::fail("Could not write the reamped WAV.");
            if (control.progress)
                control.progress(0.99f * static_cast<float>(offset + frames) / static_cast<float>(totalFrames));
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
    if (changesLatency)
        notices.add("The recorded rig changed DSP latency. The export uses the starting latency for alignment.");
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

TakeFileResult reampProjectInput(const Recorder::Take& take, const juce::File& source, const juce::File& destination,
                                const ReampRig& rig, bool replayAutomation, const ExportControl& control)
{
    if (source.getParentDirectory() != take.folder || source.isSymbolicLink() || (replayAutomation && source != take.dryFile()))
        return { juce::Result::fail("The selected source does not match this take's reamp settings."), {} };
    return renderReamp(take, source, destination, rig, replayAutomation, false, control);
}
} // namespace cyfrin
