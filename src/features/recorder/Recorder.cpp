#include "features/recorder/Recorder.h"

#include <bit>
#include "core/audio/Engine.h"
#include "infrastructure/devices/AudioFileWriter.h"
#include "features/presets/PresetFiles.h"
#include "features/recorder/ProjectMetadata.h"
#include "features/recorder/ReampLibrary.h"
#include "features/recorder/TakeAudioFiles.h"
#include "features/recorder/TakeLibrary.h"
#include "features/recorder/TakeReamp.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <exception>
#include <tuple>

namespace cyfrin
{
namespace
{
constexpr juce::int64 minimumFreeBytes = 16 * 1024 * 1024;

/// Keep the same reserve before opening WAVs and during periodic storage checks.
bool runningOutOfSpace(const juce::File& path)
{
    const auto freeBytes = Recorder::recordingSpace(path);
    return freeBytes >= 0 && freeBytes <= minimumFreeBytes;
}

/// Publish per-rig ends on the writer thread before any unrendered suffix can reach disk.
/// Older readers reject schema 7 rather than using padded audio for punch replacement.
bool saveRigFrames(const Recorder::Take& take, const juce::String& journal, int accepted)
{
    auto data = juce::JSON::parse(journal);
    auto* object = data.getDynamicObject();
    if (!object)
        return false;
    object->setProperty("schema", 7);
    object->setProperty("saveDry", take.hasDry);
    object->setProperty("acceptedFrames", accepted);
    object->setProperty("processedFrames", juce::int64(take.rigFrames->primary));
    object->setProperty("secondProcessedFrames", juce::int64(take.rigFrames->secondary));
    const auto text = juce::JSON::toString(data, true);
    return text.getNumBytesAsUTF8() <= 4096 && writeProjectMetadata(take.projectJournalFile(), text);
}

/// Writing a recovery header and synchronizing a finished file have different storage costs.
enum class WaveCommit { checkpoint, durable };

/// File-worker owner of one WAV encoder and its final I/O result.
struct WaveOutput
{
    juce::File file;
    std::shared_ptr<AudioOutputStatus> status;
    std::unique_ptr<juce::AudioFormatWriter> writer;

    /// Refresh the readable WAV header. A durable commit closes the encoder and checks
    /// the stream's sync result and file extent before the take can be published.
    bool commit(WaveCommit mode)
    {
        if (!writer)
            return false;
        // JUCE's WAV writer seeks back to the header and returns to the append position. Those seeks
        // drain FileOutputStream's user-space buffer. Leave device writeback to the OS during capture.
        if (mode == WaveCommit::checkpoint)
            return writer->flush() && status->ok;

        // JUCE writes the header once more in the encoder destructor. The checked stream
        // synchronizes after that write, and its shared status survives both destructors.
        writer.reset();
        return status->ok && file.getSize() == status->size;
    }
};

/// Open a new stem on the writer thread and transfer stream ownership to the WAV encoder.
WaveOutput openWave(const juce::File& file, int rate, int channels, int bits)
{
    if (file.exists() || file.isSymbolicLink())
        return { file };
    auto status = std::make_shared<AudioOutputStatus>();
    auto fileStream = openCheckedAudioStream(file, status);
    if (fileStream->failedToOpen())
        return { file };
    std::unique_ptr<juce::OutputStream> stream = std::move(fileStream);
    auto writer = juce::WavAudioFormat().createWriterFor(stream, juce::AudioFormatWriterOptions{}
        .withSampleRate(rate).withNumChannels(channels).withBitsPerSample(bits));
    return { file, std::move(status), std::move(writer) };
}
}

Recorder::~Recorder()
{
    closing.store(true);
    stop();
    if (writer.joinable())
        writer.join();
}

juce::File Recorder::Take::rigFile() const
{
    const auto current = rigFileForSave();
    const auto legacy = folder.getChildFile(juce::String("Rig") + legacyRigPresetExtension);
    return !current.existsAsFile() && legacy.existsAsFile() ? legacy : current;
}

juce::File Recorder::Take::routeFile(unsigned port, bool checkpoint) const
{
    if (port >= routeStemCount)
        return {};
    const auto name = port < PathGraph::maxPaths ? "Path " + juce::String::charToString('A' + int(port))
        : "Merge " + juce::String(port - PathGraph::maxPaths + 1);
    return folder.getChildFile(name + (checkpoint ? ".partial.wav" : ".wav"));
}

juce::File Recorder::Take::additionalInputFile(int slot, bool checkpoint) const
{
    return folder.getChildFile("Input Stem " + juce::String(slot + 1) + (checkpoint ? ".partial.wav" : ".wav"));
}

juce::File Recorder::Take::rigFileForSave() const
{
    return folder.getChildFile(juce::String("Rig") + rigPresetExtension);
}

bool Recorder::accepting(State state) noexcept
{
    return state == State::opening || processesAudio(state) || state == State::paused;
}

bool Recorder::busy(State state) noexcept
{
    return accepting(state) || finalizingTake(state) || state == State::exportingVideo;
}

bool Recorder::finalizingTake(State state) noexcept
{
    return state == State::stopping || state == State::limit
        || state == State::punchComplete || state == State::overrun
        || state == State::playbackInterrupted || state == State::lowStorage || state == State::deviceChanged;
}

const char* Recorder::saveStageText(SaveStage stage) noexcept
{
    switch (stage)
    {
        case SaveStage::draining: return "Finishing recorded audio...";
        case SaveStage::stoppingCamera: return "Stopping camera...";
        case SaveStage::syncing: return "Syncing WAV files to disk...";
        case SaveStage::checking: return "Checking WAV headers...";
        case SaveStage::publishing: return "Renaming take files...";
        case SaveStage::metadata: return "Saving take details...";
    }
    return "Saving take...";
}

juce::int64 Recorder::recordingSpace(const juce::File& directory)
{
    const auto available = directory.getBytesFreeOnVolume();
    return available > 0 || (available == 0 && directory.getVolumeTotalSize() > 0) ? available : -1;
}

int Recorder::estimateDiskMinutes(juce::int64 freeBytes, int rate, int bits, int channels) noexcept
{
    if (freeBytes < 0 || rate < 8000 || rate > 192000 || channels < 1 || (bits != 16 && bits != 24 && bits != 32))
        return -1;
    const auto bytesPerMinute = juce::int64(rate) * (bits / 8) * channels * 60;
    return static_cast<int>(std::clamp<juce::int64>((freeBytes - minimumFreeBytes) / bytesPerMinute, 0, INT_MAX));
}

void Recorder::prepare(double rate, int dryChannels, int wetChannels) noexcept
{
    deviceStopped();
    if (std::isfinite(rate) && rate >= 8000.0 && rate <= 192000.0
        && dryChannels >= 1 && dryChannels <= maximumRecorderInputs && wetChannels >= 1 && wetChannels <= 2)
    {
        const auto sampleRate = static_cast<unsigned>(std::lround(rate));
        deviceFormat.store((sampleRate << rateShift) | (static_cast<unsigned>(wetChannels) << inputBits)
                           | static_cast<unsigned>(dryChannels));
    }
}

void Recorder::deviceStopped() noexcept
{
    deviceFormat.store(0);
    ideaEpoch.fetch_add(2u); // Cancel a concurrent allocation even if capture was still disabled.
    ideaEpoch.fetch_and(~1u);
    requestStop(State::deviceChanged);
}

bool Recorder::enableIdea(const juce::String& projectId, int input, int rate)
{
    detachIdea();
    auto epoch = ideaEpoch.load();
    const auto format = deviceFormat.load();
    if (projectId.isEmpty() || input < 0 || input >= static_cast<int>(format & inputMask)
        || rate < 44100 || rate > 96000 || static_cast<int>(format >> rateShift) != rate || busy(state()))
        return false;
    try
    {
        idea = std::make_unique<Idea>();
        idea->project = projectId;
        idea->channel = input;
        idea->rate = rate;
        idea->samples.resize(static_cast<std::size_t>(rate) * 30);
    }
    catch (const std::bad_alloc&)
    {
        idea.reset();
        return false;
    }
    if (deviceFormat.load() == format && ideaEpoch.compare_exchange_strong(epoch, epoch + 3u))
        return true;
    idea.reset();
    return false;
}

std::unique_ptr<Recorder::Idea> Recorder::detachIdea(const juce::String& projectId)
{
    const auto previous = ideaEpoch.fetch_and(~1u);
    // Only the control side waits. A callback that starts later must recheck the revoked epoch.
    while (copyingIdea.load())
        std::this_thread::yield();
    auto snapshot = std::move(idea);
    if (!(previous & 1u) || !snapshot || snapshot->project != projectId || snapshot->frames == 0)
        return {};
    return snapshot;
}

void Recorder::retainIdea(const juce::AudioBuffer<float>& input) noexcept
{
    const auto epoch = ideaEpoch.load();
    if (!(epoch & 1u))
        return;
    copyingIdea.store(true);
    if (epoch == ideaEpoch.load() && idea->channel < input.getNumChannels())
    {
        auto& ring = *idea;
        const int size = static_cast<int>(ring.samples.size());
        const int count = std::min(input.getNumSamples(), size);
        const auto* data = input.getReadPointer(ring.channel, input.getNumSamples() - count);
        const int head = std::min(size - ring.next, count);
        std::copy_n(data, head, ring.samples.data() + ring.next);
        std::copy_n(data + head, count - head, ring.samples.data());
        ring.next = (ring.next + count) % size;
        ring.frames = std::min(size, ring.frames + count);
    }
    copyingIdea.store(false);
}

juce::Result Recorder::Idea::write(const juce::File& directory, Take& take) const
{
    if (frames <= 0 || rate < 44100 || rate > 96000 || samples.size() != static_cast<std::size_t>(rate) * 30
        || frames > static_cast<int>(samples.size()) || next < 0 || next >= static_cast<int>(samples.size())
        || directory.isSymbolicLink() || directory.createDirectory().failed() || runningOutOfSpace(directory))
        return juce::Result::fail("Check the idea and available space in the takes folder.");
    const auto folder = createTakeOutputFolder(directory, "Idea " + juce::Uuid().toString());
    if (folder.status.failed())
        return folder.status;
    Take result { folder.folder, frames, rate };
    result.hasProcessed = false;
    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(1)
        .withBitsPerSample(32).withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    const auto saved = writeAudioFile(result.dryFile(), wav, options, [&](auto& writer)
    {
        const int size = static_cast<int>(samples.size());
        for (int written = 0; written < frames;)
        {
            const int first = (next + size - frames + written) % size;
            const int count = std::min({ 16384, frames - written, size - first });
            const auto* data = samples.data() + first;
            if (audioFileJobCancelled() || !writer.writeFromFloatArrays(&data, 1, count))
                return juce::Result::fail("Could not write the captured idea.");
            written += count;
        }
        return juce::Result::ok();
    });
    if (saved.failed())
        return saved;
    const auto reader = openTakeStem(result.dryFile());
    if (!reader || reader->lengthInSamples != frames || reader->sampleRate != rate || reader->numChannels != 1)
        return juce::Result::fail("Could not verify the saved idea.");
    take = result;
    return juce::Result::ok();
}

bool Recorder::start(const juce::File& parent, StartOptions options)
{
    detachIdea();
    if (busy(state()))
        return false;
    const auto format = deviceFormat.load();
    const auto inputs = static_cast<int>(format & inputMask);
    if (format == 0 || !parent.isDirectory()
        || options.minimumInputs < 1 || options.minimumInputs > inputs
        || (options.saveMicrophone && inputs < 2)
        || (options.projectOverdub && (options.savePracticeMix || options.saveBackingTrack || options.video.has_value()))
        || options.projectPreRollFrames < 0
        || !options.countInMeter.valid()
        || (options.projectPreRollFrames > 0 && (!options.projectOverdub || options.projectFrameLimit <= 0 || options.countInBeats != 0))
        || (options.projectJournal.isNotEmpty() && (!options.projectOverdub || options.projectJournal.getNumBytesAsUTF8() > 4096))
        || options.monoDryInput < -1 || options.monoDryInput >= inputs
        || (options.routeStems && (!options.alignProcessed || !options.saveProcessed || options.routeStems >> routeStemCount))
        || (!options.saveDry && !options.saveProcessed)
        || (!options.saveProcessed && options.video && options.video->audio == VideoAudio::processed)
        || (options.bitsPerSample != 16 && options.bitsPerSample != 24 && options.bitsPerSample != 32))
        return false;
    const auto primaryInput = options.projectInput.value_or(RecorderInputRange { std::max(0, options.monoDryInput),
        options.saveMicrophone || options.monoDryInput >= 0 ? 1 : std::min(inputs, 2) });
    if (!primaryInput.available(inputs) || (options.projectInput && (!options.projectOverdub || options.saveMicrophone))
        || (!options.additionalInputs.empty() && !options.projectInput))
        return false;
    if (options.secondRig)
    {
        if (!options.projectInput || !options.saveProcessed || options.secondRig->sampleRate() != static_cast<int>(format >> rateShift)
            || options.secondRigState.isEmpty() || options.secondRigStem < 0
            || static_cast<std::size_t>(options.secondRigStem) >= options.additionalInputs.size()
            || options.additionalInputs[static_cast<std::size_t>(options.secondRigStem)].channels != 1)
            return false;
    }
    else if (options.secondRigStem != -1 || !options.secondRigState.isEmpty() || options.saveSecondDry.has_value())
        return false;
    auto assigned = (1u << primaryInput.channels) - 1u;
    assigned <<= primaryInput.first;
    auto needed = std::max(options.minimumInputs, primaryInput.first + primaryInput.channels);
    int inputChannels = 0;
    for (const auto input : options.additionalInputs)
    {
        if (!input.available(inputs))
            return false;
        const auto mask = ((1u << input.channels) - 1u) << input.first;
        if ((assigned & mask) != 0)
            return false;
        assigned |= mask;
        inputChannels += input.channels;
        needed = std::max(needed, input.first + input.channels);
    }

    if (writer.joinable())
        writer.join();
    const auto rate = static_cast<int>(format >> rateShift);
    // Keep the fixed tap indices, but omit unused trailing inputs and the absent second rig.
    // Spend the two-second full-width budget on longer disk stalls for smaller projects.
    // Include both alignment arrays in the budget even when a take omits wet capture.
    constexpr int fullWidth = secondRigChannel + 2;
    constexpr int timingBytes = sizeof(std::int64_t) + sizeof(int);
    constexpr int fullFrameBytes = fullWidth * static_cast<int>(sizeof(float)) + timingBytes;
    firstRouteChannel = options.secondRig ? fullWidth : additionalInputChannel + inputChannels;
    const int routeChannels = 2 * std::popcount(options.routeStems);
    const int channels = firstRouteChannel + routeChannels;
    const int frameBytes = channels * static_cast<int>(sizeof(float)) + timingBytes;
    const int queueSeconds = options.projectOverdub && !routeChannels ? 2 * fullFrameBytes / frameBytes : 2;
    // The FIFO reserves one slot to distinguish full from empty.
    const auto queueFrames = std::max(minimumFifoFrames, queueSeconds * rate + 1);
    alignProcessed = options.alignProcessed && options.saveProcessed;
    drainOpen.store(alignProcessed);
    awaitingWet.store(false);
    pendingFrames = pendingStart = 0;
    callbackClock = 0;
    primaryWet = secondaryWet = {};
    draining = bridgedTransition = false;
    captureAutomation = options.rigState.getSize() > 0;
    automation.clear();
    routingAutomation.clear();
    routingOverflow = false;
    automationInitialized = automationOverflow = false;
    try
    {
        armedPorts.clear();
        routeTaps = {};
        // One reusable block of scratch per selected tap. Reject larger callbacks before reserving input.
        constexpr int routeBlockSize = 8192;
        routeScratch.setSize(routeChannels, routeChannels ? routeBlockSize : 0);
        routeScratch.clear();
        for (unsigned port = 0; port < routeStemCount; ++port)
            if (options.routeStems & (1u << port))
            {
                const auto ch = static_cast<int>(armedPorts.size()) * 2;
                routeTaps[port] = { routeScratch.getWritePointer(ch), routeScratch.getWritePointer(ch + 1), routeBlockSize };
                armedPorts.push_back(port);
            }
        samples.setSize(channels, queueFrames, false, false, true);
        // Touch new pages before publishing the buffer to the audio callback.
        samples.setNotClear();
        samples.clear();
        fifo.setTotalSize(queueFrames);
        if (alignProcessed)
        {
            inputTimes.assign(static_cast<std::size_t>(queueFrames), 0);
            outputDelays.assign(static_cast<std::size_t>(queueFrames), 0);
        }
        if (captureAutomation)
        {
            automation.reserve(maximumTakeAutomationEvents);
            routingAutomation.reserve(maximumTakeRoutingEvents);
            assetStamps.reserve(maximumTakeAssetEvents);
            const std::scoped_lock lock(assetAutomationMutex);
            assetDescriptors.reserve(maximumTakeAssetEvents);
        }
    }
    catch (const std::exception&)
    {
        complete(State::failed, "Could not allocate the recording buffers.");
        return false;
    }
    {
        const std::scoped_lock lock(assetAutomationMutex);
        assetAutomationEnabled = captureAutomation;
        assetOverflow = false;
        assetDescriptors.clear();
        assetStamps.clear();
        observedAssets.fill(0);
        for (auto& revision : publishedAssets)
            revision.store(0, std::memory_order_relaxed);
    }
    takeFormat = format;
    recordMicrophone = options.saveMicrophone;
    recordDry = options.saveDry;
    recordProcessed = options.saveProcessed;
    recordInputGainDI = options.saveInputGainDI;
    dryInputOffset = primaryInput.first;
    requiredInputs = options.saveMicrophone ? std::max(2, needed) : needed;
    additionalInputs = std::move(options.additionalInputs);
    secondRigStem = options.secondRigStem;
    secondDryChannel = additionalInputChannel;
    for (int i = 0; i < secondRigStem; ++i)
        secondDryChannel += additionalInputs[static_cast<std::size_t>(i)].channels;
    recordSecondDry = options.saveSecondDry.value_or(recordDry);
    secondRig = std::move(options.secondRig);
    projectOverdub = options.projectOverdub;
    projectRigInput = projectOverdub && recordProcessed && primaryInput.channels == 1 ? primaryInput.first : -1;
    const auto defaultFrameLimit = static_cast<int>(format >> rateShift) * 60 * maximumMinutes;
    projectFrameLimit = projectOverdub && options.projectFrameLimit > 0 && options.projectFrameLimit < defaultFrameLimit
        ? options.projectFrameLimit : 0;
    rawChannels = primaryInput.channels;
    processedChannels = static_cast<int>((format >> inputBits) & 3u);
    recordPracticeMix = options.savePracticeMix || (options.video && options.video->audio == VideoAudio::practiceMix);
    recordBackingTrack = options.saveBackingTrack;
    exportCanceled.store(false, std::memory_order_relaxed);
    exportProgress.store(0.0f, std::memory_order_relaxed);
    videoActive.store(false, std::memory_order_relaxed);
    videoLost.store(false, std::memory_order_relaxed);
    videoRevision.store(0, std::memory_order_relaxed);
    lastVideoRevision = 0;
    videoSpanCount = 0;
    videoTimingOverflow = false;
    diskMinutes.store(-1);
    takeRate.store(rate);
    captured.store(0);
    waveform.reset(rate);
    countInTempo = std::isfinite(options.tempo) ? std::clamp(options.tempo, minimumTempo, maximumTempo) : defaultTempo;
    countInMeter = options.countInMeter;
    countInBeats = std::clamp(options.countInBeats, 0, maximumCountInBeats);
    framesPerBeat = countInMeter.beatSeconds(countInTempo) * rate;
    countInFrames = remainingCountInFrames = static_cast<int>(std::ceil(countInBeats * framesPerBeat));
    remainingProjectPreRollFrames = options.projectPreRollFrames;
    remainingBeats.store(countInBeats, std::memory_order_relaxed);
    linkedBacking.store(static_cast<bool>(options.cueBacking));
    saving.store(SaveStage::draining, std::memory_order_relaxed);
    status.store(State::opening);
    try
    {
        writer = std::thread([this, parent, cueBacking = std::move(options.cueBacking), video = std::move(options.video),
                              rigState = std::move(options.rigState), bits = options.bitsPerSample,
                              mixerState = std::move(options.mixerState), projectJournal = std::move(options.projectJournal),
                              secondRigState = std::move(options.secondRigState)]
        {
            try
            {
                if (runningOutOfSpace(parent) && state() == State::opening)
                {
                    complete(State::failed, "Free at least 16 MiB or choose another recording folder.");
                    return;
                }
                if (cueBacking && state() == State::opening)
                {
                    const auto cue = cueBacking();
                    if (cue.failed() && state() == State::opening)
                    {
                        complete(State::failed, cue.getErrorMessage());
                        return;
                    }
                }
                if (state() != State::opening)
                {
                    complete(State::idle, "No audio was recorded.");
                    return;
                }
                saveTake(parent, video, rigState, bits, mixerState, projectJournal, secondRigState);
            }
            catch (const std::exception&)
            {
                drainOpen.store(false);
                requestStop(State::stopping);
                while (copying.load())
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                complete(State::failed, "Recording failed. Check the recording folder for partial files.");
            }
        });
    }
    catch (const std::exception&)
    {
        complete(State::failed, "Could not start the recording writer.");
        return false;
    }
    return true;
}

void Recorder::togglePause() noexcept
{
    auto expected = State::recording;
    if (!status.compare_exchange_strong(expected, State::paused) && expected == State::paused)
    {
        videoRevision.fetch_add(1);
        status.compare_exchange_strong(expected, State::recording);
    }
}

void Recorder::stop() noexcept { requestStop(State::stopping); }

void Recorder::endProjectBlock(bool playbackReady) noexcept
{
    if (draining)
    {
        commitBlock();
        return;
    }
    if (!playbackReady)
    {
        requestStop(State::playbackInterrupted);
        // The rejected callback can still contain the delayed end of the previous overdub.
        // Discard only its new reservation, including any wet samples already matched to it.
        firstCount = secondCount = 0;
        primaryWet.ready = std::min(primaryWet.ready, pendingFrames);
        secondaryWet.ready = std::min(secondaryWet.ready, pendingFrames);
        commitBlock();
        return;
    }
    const auto frames = firstCount + secondCount;
    if (frames == 0)
    {
        copying.store(false);
        return;
    }
    if (projectFrameLimit > 0 && captured.load(std::memory_order_relaxed) + frames >= projectFrameLimit)
        requestStop(State::punchComplete);
    commitBlock();
}

bool Recorder::retryVideoExport(const Take& take)
{
    if (take.videoFile().exists() || !hasPerformanceVideoTimeline(take.folder))
        return false;
    return startSavedVideoExport([this, take] { return exportVideo(take); }, take.videoFile().getFileName());
}

bool Recorder::retryCameraMicrophone(const Take& take)
{
    if (take.cameraMicrophoneFile().exists() || !hasPerformanceVideoTimeline(take.folder))
        return false;
    return startSavedVideoExport([this, take]
    {
        VideoTimeline timing;
        if (const auto result = readPerformanceVideoTimeline(take.folder, timing); result.failed())
            return result;
        if (timing.microphoneBits == 0 || timing.sampleRate != take.sampleRate || timing.frames != take.frames)
            return juce::Result::fail("This take has no matching camera microphone timing.");
        return exportCameraMicrophone(performanceCameraSource(take.folder), take.cameraMicrophoneFile(), timing.spans,
                                      timing.originUs, timing.sampleRate, timing.frames, timing.microphoneBits, videoExportControl());
    }, take.cameraMicrophoneFile().getFileName());
}

bool Recorder::exportReampedVideo(const Take& take, const juce::File& reamp, std::optional<float> backingLevelDb,
                                  std::optional<float> microphoneLevelDb, std::optional<float> cameraMicLevelDb)
{
    if (!take.videoFile().existsAsFile() || !reamp.existsAsFile())
        return false;
    const auto mixed = backingLevelDb || microphoneLevelDb || cameraMicLevelDb;
    const auto output = take.folder.getNonexistentChildFile(mixed ? "Performance - Reamped Mix" : "Performance - Reamped", ".mp4");
    return startSavedVideoExport([this, take, reamp, output, backingLevelDb, microphoneLevelDb, cameraMicLevelDb]
    {
        if (!isReampForTake(take, reamp))
            return juce::Result::fail("Choose a reamped WAV with this take's sample rate and length.");
        TakeEdit edit;
        if (const auto loaded = loadTakeEdit(take, edit); loaded.failed())
            return loaded;
        std::vector<VideoMixStem> mix;
        for (const auto& [file, level, track] : std::array {
                 std::tuple { take.backingFile(), backingLevelDb, TakeTrack::backing },
                 std::tuple { take.microphoneFile(), microphoneLevelDb, TakeTrack::microphone },
                 std::tuple { take.cameraMicrophoneFile(), cameraMicLevelDb, TakeTrack::cameraMicrophone } })
        {
            if (!level)
                continue;
            const auto stem = openTakeStem(file);
            if (!stem || stem->sampleRate != take.sampleRate || stem->lengthInSamples != take.frames)
                return juce::Result::fail("Missing or incompatible audio stem: " + file.getFileName());
            mix.push_back({ file, *level, track });
        }
        return replacePerformanceSoundtrack(take.videoFile(), reamp, output, take.sampleRate, take.frames,
                                            videoExportControl(), mix, edit);
    }, output.getFileName());
}

bool Recorder::deliverVideo(const Take& take, const juce::File& destination, VideoDelivery settings)
{
    if (!take.videoFile().existsAsFile() || destination.exists())
        return false;
    return startSavedVideoExport([this, take, destination, settings]
    {
        const auto result = exportVideoDelivery(take.videoFile(), destination, take.sampleRate, take.frames, settings, videoExportControl());
        if (result.wasOk() && settings.layout != VideoLayout::original)
            if (const auto saved = writeVideoDeliverySettings(take.folder, settings); saved.failed())
                return juce::Result::fail(destination.getFileName() + " saved. " + saved.getErrorMessage());
        return result;
    }, destination.getFileName());
}

bool Recorder::startSavedVideoExport(std::function<juce::Result()> job, juce::String outputName)
{
    if (busy(state()))
        return false;
    if (writer.joinable())
        writer.join();
    exportCanceled.store(false, std::memory_order_relaxed);
    exportProgress.store(0.0f, std::memory_order_relaxed);
    status.store(State::exportingVideo);
    try
    {
        writer = std::thread([this, job = std::move(job), outputName = std::move(outputName)]
        {
            try
            {
                const auto result = job();
                complete(State::saved, result.wasOk() ? outputName + " saved." : result.getErrorMessage());
            }
            catch (const std::exception&)
            {
                complete(State::saved, "Video export failed. Your original take is still available.");
            }
        });
    }
    catch (const std::exception&)
    {
        complete(State::saved, "Could not start the video export.");
        return false;
    }
    return true;
}

void Recorder::cancelVideoExport() noexcept
{
    if (state() == State::exportingVideo)
        exportCanceled.store(true, std::memory_order_relaxed);
}

ExportControl Recorder::videoExportControl()
{
    return { [this] { return closing.load() || isCancelingVideoExport(); },
             [this](float progress) { exportProgress.store(progress, std::memory_order_relaxed); } };
}

juce::Result Recorder::exportVideo(const Take& take)
{
    VideoTimeline timeline;
    if (const auto result = readPerformanceVideoTimeline(take.folder, timeline); result.failed())
        return result;
    if (timeline.sampleRate != take.sampleRate || timeline.frames != take.frames)
        return juce::Result::fail("The saved video timing does not match this audio take.");
    const auto audio = timeline.audio == VideoAudio::practiceMix ? take.practiceMixFile() : take.wetFile();
    const auto stem = openTakeStem(audio);
    if (!stem || stem->sampleRate != take.sampleRate || stem->lengthInSamples != take.frames)
        return juce::Result::fail("The original video soundtrack WAV is missing or incompatible.");
    return exportPerformanceVideo(performanceCameraSource(take.folder), audio, take.videoFile(), timeline.spans,
        timeline.originUs, take.sampleRate, take.frames, videoExportControl(), timeline.fps, timeline.framing,
        timeline.processedLatencySamples);
}

void Recorder::requestStop(State reason) noexcept
{
    auto current = state();
    while (accepting(current) && !status.compare_exchange_weak(current, reason))
    {
    }
}

double Recorder::elapsedSeconds() const noexcept
{
    const auto rate = takeRate.load();
    return rate > 0 ? static_cast<double>(captured.load()) / rate : 0.0;
}

std::optional<Recorder::Take> Recorder::latestTake() const
{
    const std::scoped_lock lock(resultMutex);
    return lastTake;
}

juce::String Recorder::notice() const
{
    const std::scoped_lock lock(resultMutex);
    return lastNotice;
}

Recorder::Block Recorder::beginBlock(const juce::AudioBuffer<float>& buffer) noexcept
{
    if ((!processesAudio(state()) && !awaitingWet.load()) || buffer.getNumSamples() == 0)
        return {};

    copying.store(true);
    const auto captureVideo = videoActive.load(std::memory_order_relaxed);
    auto revision = captureVideo ? videoRevision.load() : 0;
    auto current = state();
    // A resume that overlaps this callback belongs to the first block that sees recording again.
    if (captureVideo)
    {
        const auto latest = videoRevision.load();
        if (latest != revision)
        {
            revision = latest;
            current = state();
        }
    }
    const auto drain = !processesAudio(current);
    if (drain && (!drainOpen.load() || !awaitingWet.load()))
    {
        copying.store(false);
        return {};
    }
    if (deviceFormat.load() != takeFormat || buffer.getNumChannels() < std::max(requiredInputs, processedChannels))
    {
        requestStop(State::deviceChanged);
        copying.store(false);
        return {};
    }

    Block block;
    callbackFrames = buffer.getNumSamples();
    if (!armedPorts.empty() && callbackFrames > routeScratch.getNumSamples())
    {
        requestStop(State::deviceChanged);
        drainOpen.store(false);
        copying.store(false);
        return {};
    }
    const auto drainRigs = [&]
    {
        // No new input or transport frames. Keep both rigs on their assigned channels until
        // their delayed output reaches the final accepted source timestamp.
        draining = true;
        firstCount = secondCount = captureOffset = 0;
        block.drainsProject = projectOverdub;
        block.projectRigInput = projectRigInput;
        if (secondRigStem >= 0)
            block.secondRigInput = additionalInputs[static_cast<std::size_t>(secondRigStem)].first;
        return block;
    };
    if (drain)
        return drainRigs();
    draining = false;
    if (current == State::countingIn)
    {
        block.startsCountIn = remainingCountInFrames == countInFrames;
        block.countInFrames = std::min(remainingCountInFrames, buffer.getNumSamples());
        block.countInTempo = countInTempo;
        block.countInMeter = countInMeter;
        remainingCountInFrames -= block.countInFrames;
        const auto played = countInFrames - remainingCountInFrames;
        remainingBeats.store(countInBeats - static_cast<int>(played / framesPerBeat), std::memory_order_relaxed);
        if (remainingCountInFrames == 0 && !status.compare_exchange_strong(current, State::recording))
        {
            copying.store(false);
            return {};
        }
        if (block.countInFrames == buffer.getNumSamples())
        {
            copying.store(false);
            return block;
        }
    }
    if (current == State::preRolling)
    {
        block.projectPreRollFrames = std::min(remainingProjectPreRollFrames, buffer.getNumSamples());
        remainingProjectPreRollFrames -= block.projectPreRollFrames;
        if (remainingProjectPreRollFrames == 0 && !status.compare_exchange_strong(current, State::recording))
        {
            copying.store(false);
            return {};
        }
        if (block.projectPreRollFrames == buffer.getNumSamples())
        {
            // Keep the take alive until the processor confirms playback. There is no FIFO reservation.
            firstCount = secondCount = captureOffset = 0;
            block.projectRigInput = projectRigInput;
            if (secondRigStem >= 0)
                block.secondRigInput = additionalInputs[static_cast<std::size_t>(secondRigStem)].first;
            return block;
        }
    }

    const auto limit = projectFrameLimit > 0 ? projectFrameLimit : takeRate.load() * 60 * maximumMinutes;
    const auto remaining = limit - captured.load();
    const auto beginCapture = block.countInFrames + block.projectPreRollFrames;
    const auto frames = std::min(buffer.getNumSamples() - beginCapture, remaining);
    if (frames == 0 || fifo.getFreeSpace() < frames + pendingFrames)
    {
        requestStop(frames == 0 ? State::limit : State::overrun);
        // This callback still contains delayed output for accepted inputs. Skipping it would
        // match the next callback's wet samples to the wrong source timestamps.
        if (pendingFrames > 0)
            return drainRigs();
        // If pre-roll already began in this callback, keep its playback handoff without committing audio.
        firstCount = secondCount = captureOffset = 0;
        if (block.projectPreRollFrames == 0)
            copying.store(false);
        return block;
    }
    fifo.prepareToWrite(pendingFrames + frames, firstStart, firstCount, secondStart, secondCount);
    if (alignProcessed)
    {
        // Reserve after earlier inputs still waiting for their wet samples, even across FIFO wrap.
        const auto size = fifo.getTotalSize();
        pendingStart = firstStart;
        firstStart = (pendingStart + pendingFrames) % size;
        firstCount = std::min(frames, size - firstStart);
        secondStart = 0;
        secondCount = frames - firstCount;
        for (int i = 0; i < frames; ++i)
        {
            const auto position = (firstStart + i) % size;
            inputTimes[static_cast<std::size_t>(position)] = callbackClock + beginCapture + i;
            // Unavailable output after device loss must never contain a previous ring traversal.
            for (int ch = 0; ch < routeScratch.getNumChannels(); ++ch)
                samples.setSample(firstRouteChannel + ch, position, 0.0f);
            samples.setSample(processedChannel, position, 0.0f);
            samples.setSample(processedChannel + 1, position, 0.0f);
            if (secondRigStem >= 0)
            {
                samples.setSample(secondRigChannel, position, 0.0f);
                samples.setSample(secondRigChannel + 1, position, 0.0f);
            }
        }
    }
    captureOffset = beginCapture;
    if (captureVideo)
        stampVideoBlock(buffer.getNumSamples(), captureOffset, frames, revision);
    copy(buffer, 0, rawChannels, dryInputOffset);
    auto destinationChannel = additionalInputChannel;
    for (const auto input : additionalInputs)
    {
        copy(buffer, destinationChannel, input.channels, input.first);
        destinationChannel += input.channels;
    }
    if (recordMicrophone)
        copy(buffer, microphoneChannel, 1, 1);
    if (recordBackingTrack)
        for (int channel = backingChannel; channel < backingChannel + backingChannels; ++channel)
        {
            samples.clear(channel, firstStart, firstCount);
            samples.clear(channel, secondStart, secondCount);
        }
    block.linkedFrames = linkedBacking.load() ? frames : 0;
    block.capturesPracticeMix = recordPracticeMix;
    block.capturesBackingTrack = recordBackingTrack;
    block.projectRigInput = projectRigInput;
    if (secondRigStem >= 0)
        block.secondRigInput = additionalInputs[static_cast<std::size_t>(secondRigStem)].first;
    block.projectFrames = projectOverdub ? frames : 0;
    return block;
}

const juce::AudioBuffer<float>* Recorder::renderSecondRig(const juce::AudioBuffer<float>& input, const Block& block) noexcept
{
    if (block.secondRigInput < 0)
        return nullptr;
    const auto* wet = secondRig->render(input, block.secondRigInput);
    if (wet == nullptr)
        requestStop(State::overrun);
    else if (alignProcessed)
        alignWet(*wet, secondaryWet, secondRigChannel, 2, secondDryChannel, secondRig->latency());
    else
        copy(*wet, secondRigChannel, 2);
    return wet;
}

void Recorder::stampVideoBlock(int bufferFrames, int offset, int frames, unsigned revision) noexcept
{
    if (videoTimingOverflow)
        return;
    const auto rate = takeRate.load(std::memory_order_relaxed);
    const auto micros = [rate](int samples) { return static_cast<std::int64_t>(samples) * 1000000 / rate; };
    // Input frames are already in the device buffer when the audio callback runs.
    const auto begin = videoTimeUs() - micros(bufferFrames - offset);
    if (videoSpanCount == 0 || revision != lastVideoRevision)
    {
        if (videoSpanCount == videoSpans.size())
        {
            videoTimingOverflow = true;
            return;
        }
        const auto previousEnd = videoSpanCount == 0 ? begin : videoSpans[videoSpanCount - 1].endUs;
        videoSpans[videoSpanCount++] = { std::max(begin, previousEnd), 0, captured.load(), 0 };
        lastVideoRevision = revision;
    }
    auto& span = videoSpans[videoSpanCount - 1];
    span.frames += frames;
    span.endUs = std::max({ span.endUs, begin + micros(frames), span.beginUs + 1 });
}

RigInputTap Recorder::inputGainTap() noexcept
{
    if (!copying.load(std::memory_order_relaxed))
        return {};
    const auto trace = alignProcessed ? std::span(outputDelays).first(std::min(outputDelays.size(),
        static_cast<std::size_t>(callbackFrames))) : std::span<int> {};
    RigInputTap tap { {}, {}, 0, trace };
    if (!armedPorts.empty())
    {
        tap.paths = std::span(routeTaps).first(PathGraph::maxPaths);
        tap.merges = std::span(routeTaps).subspan(PathGraph::maxPaths);
    }
    if (!recordInputGainDI)
        return tap;
    const auto span = [&](int start, int count) -> RigInputTap::Span
    {
        if (count == 0)
            return {};
        return { samples.getWritePointer(inputGainChannel, start),
                 rawChannels == 2 ? samples.getWritePointer(inputGainChannel + 1, start) : nullptr, static_cast<std::size_t>(count) };
    };
    tap.first = span(firstStart, firstCount);
    tap.second = span(secondStart, secondCount);
    tap.offset = static_cast<std::size_t>(captureOffset);
    return tap;
}

void Recorder::copy(const juce::AudioBuffer<float>& buffer, int firstChannel, int channels, int inputChannel) noexcept
{
    for (int i = 0; i < channels; ++i)
    {
        const auto* source = buffer.getReadPointer(std::min(inputChannel + i, buffer.getNumChannels() - 1), captureOffset);
        if (firstCount > 0)
            juce::FloatVectorOperations::copy(samples.getWritePointer(firstChannel + i, firstStart), source, firstCount);
        if (secondCount > 0)
            juce::FloatVectorOperations::copy(samples.getWritePointer(firstChannel + i, secondStart),
                                              source + firstCount, secondCount);
    }
}

void Recorder::alignWet(const juce::AudioBuffer<float>& output, WetCursor& cursor, int destination,
                        int channels, int dry, int fixedDelay) noexcept
{
    const auto reserved = pendingFrames + firstCount + secondCount;
    const auto size = fifo.getTotalSize();
    const auto count = std::min(output.getNumSamples(), size);
    for (int i = 0; i < count && cursor.ready < reserved; ++i)
    {
        const auto delay = fixedDelay >= 0 ? fixedDelay : outputDelays[static_cast<std::size_t>(i)];
        const auto source = callbackClock + i - delay;
        // Increasing latency repeats source positions. Decreasing it can skip some while
        // the routing fade is on the dry path. Consume every accepted input exactly once.
        while (cursor.ready < reserved)
        {
            const auto position = (pendingStart + cursor.ready) % size;
            const auto time = inputTimes[static_cast<std::size_t>(position)];
            if (time > source)
                break;
            const auto skipped = time < source;
            bridgedTransition |= skipped;
            for (int ch = 0; ch < channels; ++ch)
            {
                const auto dryChannel = dry + (dry == 0 && rawChannels == 2 ? ch : 0);
                samples.setSample(destination + ch, position, skipped ? samples.getSample(dryChannel, position)
                    : output.getSample(std::min(ch, output.getNumChannels() - 1), i));
            }
            // Graph taps already share the processed clock. Reuse this position exactly once.
            if (destination == processedChannel)
                for (int ch = 0; ch < routeScratch.getNumChannels(); ++ch)
                    samples.setSample(firstRouteChannel + ch, position, skipped ? 0.0f : routeScratch.getSample(ch, i));
            ++cursor.ready;
        }
    }
}

void Recorder::endBlock(const juce::AudioBuffer<float>& buffer) noexcept
{
    if (!copying.load() || (!draining && firstCount + secondCount == 0))
        return;

    if (alignProcessed)
        alignWet(buffer, primaryWet, processedChannel, processedChannels, 0);
    else
        copy(buffer, processedChannel, processedChannels);
    // Project monitoring still borrows the second rig's buffer until endProjectBlock.
    if (!projectOverdub && (draining || (!recordPracticeMix && !recordBackingTrack)))
        commitBlock();
}

void Recorder::captureRigAutomation(const Values& primary, const Values& duplicates, const RackPlayback& playback,
                                    double tempo, bool bypass) noexcept
{
    if (!copying.load(std::memory_order_relaxed) || !captureAutomation || firstCount + secondCount == 0)
        return;
    const auto frame = captured.load(std::memory_order_relaxed);
    for (std::size_t slot = 0; slot < publishedAssets.size(); ++slot)
    {
        const auto revision = publishedAssets[slot].load(std::memory_order_acquire);
        if (revision != 0 && revision != observedAssets[slot])
        {
            observedAssets[slot] = revision;
            assetStamps.push_back({ frame, revision });
        }
    }
    if (!automationInitialized)
    {
        lastPrimary = primary;
        lastDuplicates = duplicates;
        lastPlayback = playback;
        lastTempo = tempo;
        lastBypass = bypass;
        automationInitialized = true;
        return;
    }
    const auto presetRecall = lastPlayback.tailRecallRevision != playback.tailRecallRevision;
    if (!routingOverflow && (lastPlayback.chain != playback.chain || lastPlayback.removalRevisions != playback.removalRevisions
                             || presetRecall || lastPlayback.spilloverRemovals != playback.spilloverRemovals
                             || lastPlayback.spilloverEq != playback.spilloverEq
                             || lastTempo != tempo || lastBypass != bypass))
    {
        if (routingAutomation.size() == maximumTakeRoutingEvents)
            routingOverflow = true;
        else
        {
            SlotMask removals, repeatedRemovals;
            for (std::size_t i = 0; i < slotCount; ++i)
            {
                const auto advance = playback.removalRevisions[i] - lastPlayback.removalRevisions[i];
                const auto slot = slotBit(static_cast<Slot>(i));
                if (advance != 0)
                    removals |= slot;
                if (advance > 1)
                    repeatedRemovals |= slot;
            }
            routingAutomation.push_back({ frame, playback.chain, removals, tempo, bypass, presetRecall,
                                          playback.spilloverRemovals, repeatedRemovals, playback.spilloverEq });
            lastPlayback = playback;
            lastTempo = tempo;
            lastBypass = bypass;
        }
    }
    if (automationOverflow)
        return;
    const auto compare = [&](const Values& values, Values& previous, bool duplicate)
    {
        for (std::size_t index = 0; index < values.size(); ++index)
            if (values[index] != previous[index])
            {
                if (automation.size() == maximumTakeAutomationEvents)
                {
                    automationOverflow = true;
                    return;
                }
                automation.push_back({ frame, static_cast<int>(index), values[index], duplicate });
                previous[index] = values[index];
            }
    };
    compare(primary, lastPrimary, false);
    if (!automationOverflow)
        compare(duplicates, lastDuplicates, true);
}

void Recorder::noteRigAsset(Slot slot, const juce::File& source, CabinetVoicing cabinet, NamA2Size size)
{
    const auto position = std::find(takeAssetSlots.begin(), takeAssetSlots.end(), slot);
    if (position == takeAssetSlots.end() || !accepting(state()))
        return;
    const std::scoped_lock lock(assetAutomationMutex);
    if (!assetAutomationEnabled || !accepting(state()))
        return;
    if (assetDescriptors.size() == maximumTakeAssetEvents)
    {
        assetOverflow = true;
        return;
    }
    const auto bytes = source == juce::File {} ? 0 : source.getSize();
    const auto modified = source == juce::File {} ? juce::Time {} : source.getLastModificationTime();
    assetDescriptors.push_back({ 0, slot, source, cabinet, bytes, modified, size });
    publishedAssets[static_cast<std::size_t>(position - takeAssetSlots.begin())].store(
        static_cast<unsigned>(assetDescriptors.size()), std::memory_order_release);
}

void Recorder::copyBacking(const juce::AudioBuffer<float>& buffer, int offset, int frames) noexcept
{
    const auto available = firstCount + secondCount - offset;
    if (available <= 0)
        return;
    const auto count = std::min(frames, available);
    const auto first = std::clamp(firstCount - offset, 0, count);
    for (int i = 0; i < backingChannels; ++i)
    {
        const auto* source = buffer.getReadPointer(i);
        if (first > 0)
            juce::FloatVectorOperations::copy(samples.getWritePointer(backingChannel + i, firstStart + offset), source, first);
        if (count > first)
            juce::FloatVectorOperations::copy(samples.getWritePointer(backingChannel + i, secondStart + std::max(0, offset - firstCount)),
                                              source + first, count - first);
    }
}

void Recorder::endMonitorBlock(const juce::AudioBuffer<float>& buffer) noexcept
{
    if (!copying.load() || (!recordPracticeMix && !recordBackingTrack))
        return;
    if (recordPracticeMix)
        copy(buffer, practiceMixChannel, practiceMixChannels);
    commitBlock();
}

void Recorder::commitBlock() noexcept
{
    const auto frames = firstCount + secondCount;
    if (alignProcessed)
    {
        const auto ready = secondRigStem >= 0 ? std::min(primaryWet.ready, secondaryWet.ready) : primaryWet.ready;
        primaryWet.ready -= ready;
        if (secondRigStem >= 0)
            secondaryWet.ready -= ready;
        pendingFrames += frames - ready;
        pendingStart = (pendingStart + ready) % fifo.getTotalSize();
        callbackClock += callbackFrames;
        fifo.finishedWrite(ready);
        awaitingWet.store(pendingFrames > 0);
    }
    else
        fifo.finishedWrite(frames);
    const auto total = captured.fetch_add(frames) + frames;
    if (projectFrameLimit == 0 && total >= takeRate.load() * 60 * maximumMinutes)
        requestStop(State::limit);
    copying.store(false);
}

void Recorder::complete(State finalState, juce::String message, std::optional<Take> take)
{
    videoActive.store(false, std::memory_order_relaxed);
    {
        const std::scoped_lock lock(resultMutex);
        lastNotice = std::move(message);
        if (take)
            lastTake = std::move(take);
    }
    linkedBacking.store(false, std::memory_order_relaxed);
    status.store(finalState);
}

void Recorder::saveTake(juce::File parent, const std::optional<VideoOptions>& videoOptions,
                        const juce::MemoryBlock& rigState, int bits, const juce::String& mixerState, const juce::String& projectJournal,
                        const juce::MemoryBlock& secondRigState)
{
    const auto stamp = juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S");
    const auto folder = parent.getChildFile("Take " + stamp + " " + juce::Uuid().toString());
    if (folder.exists() || folder.isSymbolicLink())
    {
        complete(State::failed, "Recording destination already exists. Start a new take.");
        return;
    }
    if (const auto result = folder.createDirectory(); result.failed())
    {
        complete(State::failed, "Could not create the take folder. " + result.getErrorMessage());
        return;
    }
    Take take { folder, 0, takeRate.load() };
    if (!secondRigState.isEmpty() && !take.secondRigSnapshot().replaceWithData(secondRigState.getData(), secondRigState.getSize()))
    {
        complete(State::failed, "Could not save the second rig snapshot.");
        return;
    }
    bool rigSaved = false;
    if (projectJournal.isNotEmpty())
    {
        if (!writeProjectMetadata(take.projectJournalFile(), projectJournal))
        {
            complete(State::failed, "Could not save the project recording journal.");
            return;
        }
        // Preserve the starting rig even if capture is interrupted before the WAVs are finalized.
        if (rigState.getSize() > 0)
        {
            rigSaved = take.rigFileForSave().replaceWithData(rigState.getData(), rigState.getSize());
            if (!rigSaved)
            {
                complete(State::failed, "Cannot save the starting rig. Check free space and folder permissions.");
                return;
            }
        }
    }
    const auto dryPartial = folder.getChildFile("Dry DI.partial.wav");
    const auto wetPartial = folder.getChildFile("Processed.partial.wav");
    const auto practicePartial = folder.getChildFile("Practice Mix.partial.wav");
    const auto backingPartial = folder.getChildFile("Backing Track.partial.wav");
    const auto microphonePartial = folder.getChildFile("Microphone.partial.wav");
    const auto inputGainPartial = folder.getChildFile("Input Gain DI.partial.wav");
    auto dry = recordDry ? openWave(dryPartial, takeRate.load(), rawChannels, bits) : WaveOutput {};
    auto wet = recordProcessed ? openWave(wetPartial, takeRate.load(), processedChannels, bits) : WaveOutput {};
    auto secondWet = secondRigStem >= 0 ? openWave(take.secondRigFile(true), takeRate.load(), 2, bits) : WaveOutput {};
    auto practiceMix = recordPracticeMix ? openWave(practicePartial, takeRate.load(), practiceMixChannels, bits) : WaveOutput {};
    auto backingTrack = recordBackingTrack ? openWave(backingPartial, takeRate.load(), backingChannels, bits) : WaveOutput {};
    auto microphone = recordMicrophone ? openWave(microphonePartial, takeRate.load(), 1, bits) : WaveOutput {};
    auto inputGain = recordInputGainDI ? openWave(inputGainPartial, takeRate.load(), rawChannels, bits) : WaveOutput {};
    std::vector<WaveOutput> routeWaves;
    for (auto port : armedPorts)
        routeWaves.push_back(openWave(take.routeFile(port, true), takeRate.load(), 2, bits));
    std::vector<WaveOutput> inputStems;
    inputStems.reserve(additionalInputs.size());
    std::array<RecordingWaveform::Stem, maximumRecorderInputs - 1> previewStems {};
    int nextInputChannel = additionalInputChannel;
    for (const auto input : additionalInputs)
    {
        const auto slot = static_cast<int>(inputStems.size());
        const auto save = slot != secondRigStem || recordSecondDry;
        previewStems[inputStems.size()] = { nextInputChannel, save ? input.channels : 0 };
        nextInputChannel += input.channels;
        inputStems.push_back(save ? openWave(take.additionalInputFile(slot, true), takeRate.load(), input.channels, bits) : WaveOutput {});
    }
    juce::String failedStream;
    const auto checked = [&](const WaveOutput& wave, bool succeeded)
    {
        if (!succeeded && failedStream.isEmpty())
            failedStream = wave.file.getFileName();
        return succeeded;
    };
    const auto commitInputs = [&](WaveCommit mode)
    {
        for (auto& wave : routeWaves)
            if (!checked(wave, wave.commit(mode)))
                return false;
        if (secondRigStem >= 0 && !checked(secondWet, secondWet.commit(mode)))
            return false;
        for (std::size_t i = 0; i < inputStems.size(); ++i)
            if (previewStems[i].channels > 0 && !checked(inputStems[i], inputStems[i].commit(mode)))
                return false;
        return true;
    };
    // Count physical WAV channels, including independently optional DI partners.
    const auto storageLow = [&]
    {
        int channels = routeScratch.getNumChannels() + (recordDry ? rawChannels : 0) + (recordProcessed ? processedChannels : 0)
            + (secondRigStem >= 0 ? 2 : 0) + (recordMicrophone ? 1 : 0) + (recordInputGainDI ? rawChannels : 0)
            + (recordPracticeMix ? practiceMixChannels : 0) + (recordBackingTrack ? backingChannels : 0);
        for (const auto& stem : previewStems)
            channels += stem.channels;
        const auto available = recordingSpace(parent);
        diskMinutes.store(estimateDiskMinutes(available, takeRate.load(), bits, channels));
        return available >= 0 && available <= minimumFreeBytes;
    };
    auto mixGood = practiceMix.writer != nullptr;
    auto backingGood = backingTrack.writer != nullptr;
    auto microphoneGood = microphone.writer != nullptr;
    auto inputGainGood = inputGain.writer != nullptr;
    take.hasDry = recordDry;
    take.hasProcessed = recordProcessed;
    bool good = (!recordDry || checked(dry, dry.writer != nullptr)) && (!recordProcessed || checked(wet, wet.writer != nullptr))
        && (secondRigStem < 0 || checked(secondWet, secondWet.writer != nullptr));
    for (std::size_t i = 0; i < inputStems.size(); ++i)
        good = good && (previewStems[i].channels == 0 || checked(inputStems[i], inputStems[i].writer != nullptr));
    for (const auto& wave : routeWaves)
        good = good && checked(wave, wave.writer != nullptr);
    std::optional<PerformanceVideo> video;
    auto videoResult = juce::Result::ok();
    if (good && videoOptions && state() == State::opening)
    {
        video.emplace(folder);
        videoResult = video->start(*videoOptions, [this] { return state() == State::opening; });
        if (videoResult.failed())
            video.reset();
        videoActive.store(video.has_value(), std::memory_order_relaxed);
    }
    bool rangesSaved = true;
    if (good)
    {
        auto expected = State::opening;
        const auto initial = remainingProjectPreRollFrames > 0 ? State::preRolling
            : countInFrames > 0 ? State::countingIn : State::recording;
        status.compare_exchange_strong(expected, initial);
        constexpr int writeBlock = 4096;
        auto nextStorageCheck = std::chrono::steady_clock::now();
        auto nextCheckpoint = nextStorageCheck;
        auto checkpointFrames = take.frames;
        // Make the same accepted prefix readable across all stems before a camera stop
        // or the first durable sync can stall the worker. Keep file syncs out of capture.
        const auto checkpointStems = [&]
        {
            constexpr auto mode = WaveCommit::checkpoint;
            checkpointFrames = take.frames;
            const bool required = (!recordDry || checked(dry, dry.commit(mode)))
                && (!recordProcessed || checked(wet, wet.commit(mode))) && commitInputs(mode);
            mixGood = mixGood && practiceMix.commit(mode);
            backingGood = backingGood && backingTrack.commit(mode);
            microphoneGood = microphoneGood && microphone.commit(mode);
            inputGainGood = inputGainGood && inputGain.commit(mode);
            return required;
        };
        auto deadline = std::chrono::steady_clock::time_point::max();
        while (good)
        {
            const auto current = state();
            const auto now = std::chrono::steady_clock::now();
            if (!accepting(current) && !copying.load())
            {
                // Allow slow callbacks to deliver the final samples, but never hang shutdown
                // waiting for a driver that has stopped issuing callbacks.
                if (deadline == std::chrono::steady_clock::time_point::max())
                    deadline = now + std::chrono::milliseconds(500);
                if (!awaitingWet.load() || deviceFormat.load() != takeFormat || now >= deadline)
                {
                    drainOpen.store(false);
                    if (copying.load())
                        continue;
                    if (awaitingWet.exchange(false))
                    {
                        // Neither cursor can advance after the producer relinquishes the drain.
                        // One rig may have rendered more of the pending block than the other.
                        const auto accepted = captured.load();
                        const auto common = accepted - pendingFrames;
                        take.rigFrames = Take::RigFrames { common + primaryWet.ready,
                            secondRigStem >= 0 ? common + secondaryWet.ready : 0 };
                        if (projectJournal.isNotEmpty())
                            rangesSaved = saveRigFrames(take, projectJournal, accepted);
                        fifo.finishedWrite(pendingFrames);
                    }
                    if (fifo.getNumReady() == 0)
                        break;
                }
            }
            if (accepting(current) && now >= nextStorageCheck)
            {
                nextStorageCheck = now + std::chrono::seconds(1);
                if (video && !video->recording())
                    videoLost.store(true, std::memory_order_relaxed);
                if (storageLow())
                    requestStop(State::lowStorage);
            }
            // Publish the first completed write immediately, including short punches after a
            // long count-in. Refresh only changed WAVs on a separate clock from space checks.
            if (accepting(current) && take.frames != checkpointFrames && now >= nextCheckpoint)
            {
                nextCheckpoint = now + std::chrono::milliseconds(250);
                good = checkpointStems();
                if (!good)
                    break;
            }

            int start1, count1, start2, count2;
            fifo.prepareToRead(writeBlock, start1, count1, start2, count2);
            const auto write = [&](int start, int count)
            {
                if (count == 0)
                    return true;
                const auto writeStem = [&](WaveOutput& output, int channel, int channels)
                {
                    const std::array source { samples.getReadPointer(channel, start),
                                              channels == 2 ? samples.getReadPointer(channel + 1, start) : nullptr };
                    // If metadata replacement failed, keep writing every DI frame but never
                    // let the older journal mistake unrendered padding for recorded output.
                    int length = count;
                    if (!rangesSaved && (channel == processedChannel || channel == secondRigChannel))
                    {
                        const auto end = channel == processedChannel ? take.rigFrames->primary : take.rigFrames->secondary;
                        length = static_cast<int>(std::clamp<std::int64_t>(end - take.frames, 0, count));
                    }
                    return length == 0 || (output.writer && output.writer->writeFromFloatArrays(source.data(), channels, length)
                        && output.status->ok);
                };
                if ((recordDry && !checked(dry, writeStem(dry, 0, rawChannels)))
                    || (recordProcessed && !checked(wet, writeStem(wet, processedChannel, processedChannels)))
                    || (secondRigStem >= 0 && !checked(secondWet, writeStem(secondWet, secondRigChannel, 2))))
                    return false;
                for (std::size_t i = 0; i < inputStems.size(); ++i)
                    if (previewStems[i].channels > 0 && !checked(inputStems[i], writeStem(inputStems[i], previewStems[i].firstChannel, previewStems[i].channels)))
                        return false;
                for (std::size_t i = 0; i < routeWaves.size(); ++i)
                    if (!checked(routeWaves[i], writeStem(routeWaves[i], firstRouteChannel + 2 * static_cast<int>(i), 2)))
                        return false;
                waveform.append(samples, start, count, { 0, recordDry ? rawChannels : 0 },
                    { processedChannel, recordProcessed ? processedChannels : 0 }, std::span(previewStems).first(inputStems.size()),
                    { secondRigChannel, secondRigStem >= 0 ? 2 : 0 });
                if (mixGood)
                    mixGood = writeStem(practiceMix, practiceMixChannel, practiceMixChannels);
                if (backingGood)
                    backingGood = writeStem(backingTrack, backingChannel, backingChannels);
                if (microphoneGood)
                    microphoneGood = writeStem(microphone, microphoneChannel, 1);
                if (inputGainGood)
                    inputGainGood = writeStem(inputGain, inputGainChannel, rawChannels);
                take.frames += count;
                return true;
            };
            good = write(start1, count1) && write(start2, count2);
            fifo.finishedRead(count1 + count2);
            if (count1 + count2 == 0)
                std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
        if (good && take.frames != checkpointFrames)
            good = checkpointStems();
    }
    if (!good)
    {
        drainOpen.store(false);
        requestStop(State::stopping);
        while (copying.load())
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (video)
    {
        saving.store(SaveStage::stoppingCamera, std::memory_order_relaxed);
        videoResult = video->stop(captured.load() > 0);
        videoActive.store(false, std::memory_order_relaxed);
        if (!good || take.frames == 0)
            video.reset();
    }
    if (good && take.frames == 0)
    {
        const auto reason = state();
        dry.writer.reset();
        wet.writer.reset();
        secondWet.writer.reset();
        practiceMix.writer.reset();
        backingTrack.writer.reset();
        microphone.writer.reset();
        inputGain.writer.reset();
        dryPartial.deleteFile();
        wetPartial.deleteFile();
        take.secondRigFile(true).deleteFile();
        take.secondRigSnapshot().deleteFile();
        practicePartial.deleteFile();
        backingPartial.deleteFile();
        microphonePartial.deleteFile();
        inputGainPartial.deleteFile();
        routeWaves.clear();
        for (auto port : armedPorts)
            take.routeFile(port, true).deleteFile();
        inputStems.clear();
        for (std::size_t i = 0; i < additionalInputs.size(); ++i)
            take.additionalInputFile(static_cast<int>(i), true).deleteFile();
        if (projectJournal.isNotEmpty())
        {
            take.projectJournalFile().deleteFile();
            if (rigState.getSize() > 0)
                take.rigFileForSave().deleteFile();
        }
        folder.deleteFile();
        const auto message = reason == State::lowStorage ? "Recording stopped because storage was low."
            : reason == State::playbackInterrupted ? "Project playback stalled before any audio was recorded."
            : "No audio was recorded.";
        complete(reason == State::lowStorage ? State::failed : State::idle, message);
        return;
    }
    saving.store(SaveStage::syncing, std::memory_order_relaxed);
    constexpr auto finalCommit = WaveCommit::durable;
    good = good && (!recordDry || checked(dry, dry.commit(finalCommit))) && (!recordProcessed || checked(wet, wet.commit(finalCommit)))
        && commitInputs(finalCommit);
    mixGood = good && mixGood && practiceMix.commit(finalCommit);
    backingGood = good && backingGood && backingTrack.commit(finalCommit);
    microphoneGood = good && microphoneGood && microphone.commit(finalCommit);
    inputGainGood = good && inputGainGood && inputGain.commit(finalCommit);
    dry.writer.reset();
    wet.writer.reset();
    secondWet.writer.reset();
    practiceMix.writer.reset();
    backingTrack.writer.reset();
    microphone.writer.reset();
    inputGain.writer.reset();
    inputStems.clear();
    routeWaves.clear();
    saving.store(SaveStage::checking, std::memory_order_relaxed);
    // Reopen finalized headers before naming any linked stem as complete. A short write can leave
    // a plausible header with fewer sample frames on disk than the recorder committed.
    const auto verify = [&](const juce::File& file, int channels)
    {
        const auto reader = openTakeStem(file);
        if (reader && reader->sampleRate == take.sampleRate && reader->lengthInSamples == take.frames
            && reader->numChannels == static_cast<unsigned>(channels) && reader->bitsPerSample == static_cast<unsigned>(bits))
            return true;
        failedStream = file.getFileName();
        return false;
    };
    good = good && (!recordDry || verify(dryPartial, rawChannels)) && (!recordProcessed || verify(wetPartial, processedChannels))
        && (secondRigStem < 0 || verify(take.secondRigFile(true), 2));
    for (auto port : armedPorts)
        good = good && verify(take.routeFile(port, true), 2);
    for (std::size_t i = 0; good && i < additionalInputs.size(); ++i)
        if (previewStems[i].channels > 0)
            good = verify(take.additionalInputFile(static_cast<int>(i), true), previewStems[i].channels);
    if (!rangesSaved)
    {
        complete(State::failed, "Could not save rig end positions. Recover the available WAVs in " + folder.getFullPathName());
        return;
    }
    if (!good)
    {
        complete(State::failed, "Incomplete take. Check " + failedStream + " in " + folder.getFullPathName());
        return;
    }
    saving.store(SaveStage::publishing, std::memory_order_relaxed);
    for (std::size_t i = 0; i < additionalInputs.size(); ++i)
    {
        if (previewStems[i].channels == 0)
            continue;
        const auto slot = static_cast<int>(i);
        if (!take.additionalInputFile(slot, true).moveFileTo(take.additionalInputFile(slot)))
        {
            complete(State::failed, "Could not finalize an input WAV. Recover the recording from the project menu.");
            return;
        }
        take.additionalInputs[i] = true;
    }
    if (secondRigStem >= 0 && !take.secondRigFile(true).moveFileTo(take.secondRigFile()))
    {
        complete(State::failed, "Could not finalize the second processed WAV. Recover it from the project menu.");
        return;
    }
    for (auto port : armedPorts)
        if (!take.routeFile(port, true).moveFileTo(take.routeFile(port, false)))
        {
            complete(State::failed, "Could not finalize a routing stem in " + folder.getFullPathName());
            return;
        }
    for (auto port : armedPorts)
        take.routeStems |= 1u << port;
    take.hasSecondRig = secondRigStem >= 0;
    if (recordDry && !dryPartial.moveFileTo(take.dryFile()))
    {
        complete(State::failed, "Could not finalize the WAV files in " + folder.getFullPathName());
        return;
    }
    if (recordProcessed && !wetPartial.moveFileTo(take.wetFile()))
    {
        if (recordDry)
            take.dryFile().moveFileTo(dryPartial);
        complete(State::failed, "Could not finalize the WAV files in " + folder.getFullPathName());
        return;
    }
    take.hasPracticeMix = mixGood && practicePartial.moveFileTo(take.practiceMixFile());
    take.hasBackingTrack = backingGood && backingPartial.moveFileTo(take.backingFile());
    take.hasMicrophone = microphoneGood && microphonePartial.moveFileTo(take.microphoneFile());
    take.hasInputGainDI = inputGainGood && inputGainPartial.moveFileTo(take.inputGainFile());
    saving.store(SaveStage::metadata, std::memory_order_relaxed);
    if ((!recordDry || !recordProcessed)
        && !take.folder.getChildFile("Take.json").replaceWithText(recordDry ? "{\"version\":1,\"guitar\":\"dry\"}"
                                                                           : "{\"version\":1,\"guitar\":\"processed\"}"))
    {
        complete(State::failed, "The stems are in the take folder. Cyfrin Tone could not save the take metadata.");
        return;
    }
    auto message = juce::String("Take saved");
    switch (state())
    {
        case State::limit: message = "Take saved at the 30-minute limit"; break;
        case State::punchComplete: message = "Take saved at the project recording boundary"; break;
        case State::overrun: message = "Take saved early because the disk buffer filled"; break;
        case State::playbackInterrupted: message = "Take saved early because project playback stalled"; break;
        case State::lowStorage: message = "Take saved early because storage was low"; break;
        case State::deviceChanged: message = "Take saved early because the audio device changed"; break;
        default: break;
    }
    if (take.rigFrames)
    {
        const auto describe = [&](const char* name, std::int64_t end)
        {
            if (end < take.frames)
                message += ". " + juce::String(name) + " WAV contains silence from frame " + juce::String(end)
                    + " through " + juce::String(take.frames - 1);
        };
        describe("Processed", take.rigFrames->primary);
        if (take.hasSecondRig)
            describe("Second processed", take.rigFrames->secondary);
        if (projectJournal.isNotEmpty())
            message += ". Missing rig audio excluded from placement.";
    }
    if (bridgedTransition)
        message += ". Dry input bridges a rig latency change.";
    if (recordPracticeMix)
        message += take.hasPracticeMix ? ". Practice mix saved." : ". Practice mix could not be saved.";
    if (recordBackingTrack)
        message += take.hasBackingTrack ? ". Backing track saved." : ". Backing track could not be saved.";
    if (recordMicrophone)
        message += take.hasMicrophone ? ". Microphone saved." : ". Microphone could not be saved.";
    if (recordInputGainDI)
        message += take.hasInputGainDI ? ". Input Gain DI saved." : ". Input Gain DI could not be saved.";
    if (!rigSaved && rigState.getSize() > 0 && !take.rigFileForSave().replaceWithData(rigState.getData(), rigState.getSize()))
        message += " The rig snapshot could not be saved.";
    if (mixerState.isNotEmpty() && !take.mixerFile().replaceWithText(mixerState))
        message += " The mixer snapshot could not be saved.";
    std::vector<TakeAssetEvent> recordedAssets;
    bool assetLimit = false;
    {
        const std::scoped_lock lock(assetAutomationMutex);
        assetLimit = assetOverflow;
        recordedAssets.reserve(assetStamps.size());
        for (const auto& stamp : assetStamps)
        {
            auto event = assetDescriptors[stamp.revision - 1];
            event.frame = stamp.frame;
            recordedAssets.push_back(std::move(event));
        }
    }
    if ((!automation.empty() || !routingAutomation.empty() || !recordedAssets.empty())
        && writeTakeAutomation(take.automationFile(), automation, routingAutomation, recordedAssets).failed())
        message += " Rig automation could not be saved.";
    else if (automationOverflow || routingOverflow || assetLimit)
        message += " Rig automation reached its event limit.";
    if (videoOptions)
    {
        if (video && performanceCameraSource(folder).getSize() > 0)
        {
            if (videoTimingOverflow)
                videoResult = juce::Result::fail("The take had too many pause intervals to align its video.");
            else
            {
                try
                {
                    const auto timing = video->saveTimeline(videoOptions->audio, { videoSpans.data(), videoSpanCount },
                                                            take.sampleRate, take.frames, bits);
                    take.canRecoverCameraMicrophone = timing.wasOk() && video->recordingMicrophone();
                    if (timing.failed() && videoResult.wasOk())
                        videoResult = timing;
                    if (timing.wasOk() && video->recordingMicrophone() && state() != State::lowStorage)
                    {
                        linkedBacking.store(false, std::memory_order_relaxed);
                        status.store(State::exportingVideo);
                        auto control = videoExportControl();
                        control.progress = {};
                        const auto mic = video->saveMicrophone(take.cameraMicrophoneFile(), { videoSpans.data(), videoSpanCount },
                                                              take.sampleRate, take.frames, bits, control);
                        take.hasCameraMicrophone = mic.wasOk();
                        take.canRecoverCameraMicrophone = !take.hasCameraMicrophone;
                    }
                    if (timing.wasOk() && videoResult.wasOk())
                    {
                        if (state() == State::lowStorage)
                            videoResult = juce::Result::fail("Free some space, then retry video export.");
                        else
                        {
                            linkedBacking.store(false, std::memory_order_relaxed);
                            status.store(State::exportingVideo);
                            videoResult = exportVideo(take);
                        }
                    }
                }
                catch (const std::exception&)
                {
                    videoResult = juce::Result::fail("Video export failed.");
                }
            }
        }
        message += videoResult.wasOk() ? " Performance.mp4 saved." : " Video unavailable. " + videoResult.getErrorMessage();
        if (videoOptions->microphone.isNotEmpty())
            message += take.hasCameraMicrophone ? " Camera microphone saved." : " Camera microphone could not be saved.";
        if (videoResult.failed() && performanceCameraSource(folder).getSize() > 0)
            message += " Camera footage was kept in the take folder.";
    }
    video.reset();
    complete(State::saved, std::move(message), std::move(take));
}
} // namespace cyfrin
