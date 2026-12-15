#include "features/recorder/TakeReamp.h"

#include <algorithm>
#include <exception>
#include <utility>

namespace cyfrin
{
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
