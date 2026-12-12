#include "features/recorder/TakeReamp.h"

#include <algorithm>
#include <exception>
#include <utility>

namespace cyfrin
{
TakeFileResult reampTake(const Recorder::Take& take, const juce::File& destination, const ReampRig& rig)
{
    if (take.sampleRate < Engine::minimumSampleRate || take.sampleRate > Engine::maximumSampleRate)
        return { juce::Result::fail("Reamping requires a Dry DI recorded at 22.05 to 192 kHz."), {} };
    const auto input = openTakeInput(take, take.dryFile());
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

    if (audioFileJobCancelled())
        return { juce::Result::fail("Reamp canceled."), {} };
    auto engine = std::make_unique<Engine>();
    try
    {
        auto prepared = rig.prepareAssets ? rig.prepareAssets(take.sampleRate) : Engine::RigAssets {};
        engine->prepareRig(take.sampleRate, std::move(prepared), rig.convolution);
        engine->setCabinetOverrides(rig.cabinetOverrides);
    }
    catch (const std::exception& error)
    {
        return { juce::Result::fail("Could not prepare the reamp rig. " + juce::String::fromUTF8(error.what())), {} };
    }

    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}.withSampleRate(take.sampleRate).withNumChannels(2).withBitsPerSample(24);
    const auto written = writeAudioFile(temporary, wav, options, [&](juce::AudioFormatWriter& writer)
    {
        const juce::ScopedNoDenormals noDenormals;
        constexpr int blockSize = 512;
        juce::AudioBuffer<float> block(2, blockSize);
        const auto latency = static_cast<juce::int64>(Engine::latencyFor(rig.convolution));
        const auto totalFrames = take.frames + latency + static_cast<juce::int64>(reampTailSeconds) * take.sampleRate;
        const auto stereo = input.reader->numChannels == 2;
        for (juce::int64 offset = 0; offset < totalFrames; offset += blockSize)
        {
            if (audioFileJobCancelled())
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
            engine->processRack(block.getWritePointer(0), block.getWritePointer(1), static_cast<std::size_t>(frames),
                                rig.primary, rig.duplicates, rig.playback, rig.tempo, rig.midiBypass);
            const auto skip = static_cast<int>(std::clamp<juce::int64>(latency - offset, 0, frames));
            if (skip < frames && !writer.writeFromAudioSampleBuffer(block, skip, frames - skip))
                return juce::Result::fail("Could not write the reamped WAV.");
        }
        return juce::Result::ok();
    });
    if (written.failed())
        return { written, {} };
    if (!input.unchanged())
        return { juce::Result::fail("The Dry DI changed during the reamp. Refresh saved takes and try again."), {} };
    if (audioFileJobCancelled())
        return { juce::Result::fail("Reamp canceled."), {} };

    const auto target = folder.getChildFile("Reamped.wav");
    if (target.exists() || !temporary.moveFileTo(target))
        return { juce::Result::fail("Could not finish the reamped WAV in " + folder.getFullPathName()), {} };

    auto finished = std::exchange(folder, {});
    const auto link = linkReampVersion(take, target);
    return { juce::Result::ok(), std::move(finished), link == ReampLink::saved
        ? juce::String {} : juce::String("The render link could not be saved with the take.") };
}
} // namespace cyfrin
