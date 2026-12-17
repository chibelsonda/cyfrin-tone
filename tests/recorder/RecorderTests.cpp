#include "apps/plugin/Processor.h"
#include "core/serialization/Wave.h"
#include "features/analyzer/ToneReference.h"
#include "features/practice/PracticeSession.h"
#include "features/recorder/CameraPreview.h"
#include "features/recorder/Recorder.h"
#include "features/recorder/TakeExport.h"
#include "features/recorder/TakeLibrary.h"
#include "features/recorder/TakeReamp.h"
#include "infrastructure/devices/AudioFilePlayer.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>
#include <source_location>
#include <thread>
#include <vector>

namespace
{
using namespace cyfrin;
using namespace std::chrono_literals;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

/// Wait for the writer transition and identify the assertion if the transport stalls.
void waitFor(const Recorder& recorder, Recorder::State state,
             std::source_location caller = std::source_location::current())
{
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (recorder.state() != state && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(2ms);
    if (recorder.state() != state)
        throw std::runtime_error("Recording transport timed out at line " + std::to_string(caller.line())
                                 + " waiting for state " + std::to_string(static_cast<int>(state))
                                 + " from " + std::to_string(static_cast<int>(recorder.state()))
                                 + ". " + recorder.notice().toStdString());
}

std::unique_ptr<juce::AudioFormatReader> openWave(const juce::File& file)
{
    auto stream = file.createInputStream();
    if (!stream)
        return {};
    return std::unique_ptr<juce::AudioFormatReader>(juce::WavAudioFormat().createReaderFor(stream.release(), true));
}

void verifySamples(const juce::AudioFormatReader& reader, const juce::AudioBuffer<float>& actual,
                   const juce::AudioBuffer<float>& expected, int frames)
{
    expect(reader.lengthInSamples == frames, "WAV files disagreed on the take length");
    expect(reader.bitsPerSample == 24, "The take was not recorded at 24-bit depth");
    expect(reader.sampleRate == 48000.0, "The take did not preserve the capture rate");
    for (int channel = 0; channel < actual.getNumChannels(); ++channel)
        for (int i = 0; i < frames; ++i)
            expect(std::abs(actual.getSample(channel, i) - expected.getSample(channel, i)) < 4.0e-7f,
                   "A WAV file did not preserve the corresponding capture tap");
}

void waitForWaveform(const Recorder& recorder, RecordingWaveform::Preview& preview, std::int64_t expectedFrames)
{
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    recorder.copyWaveformTo(preview);
    while (preview.frames < expectedFrames && std::chrono::steady_clock::now() < deadline)
    {
        std::this_thread::sleep_for(2ms);
        recorder.copyWaveformTo(preview);
    }
    expect(preview.frames == expectedFrames && !preview.bins.empty(), "The live waveform did not follow captured frames");
}

/// Keep primary, secondary, and raw peak bins aligned after the writer compacts a long capture.
void recordingWaveformCompaction()
{
    RecordingWaveform waveform;
    constexpr int rate = 8000, framesPerBin = rate / 100, offset = 3;
    constexpr auto count = static_cast<int>(RecordingWaveform::capacity) * framesPerBin + 2 * framesPerBin + 3;
    juce::AudioBuffer<float> buffer(6, offset + count);
    buffer.clear();
    buffer.setSample(0, 0, 1.0f);
    buffer.setSample(0, offset + 13, -0.5f);
    buffer.setSample(1, offset + framesPerBin + 2, 0.75f);
    buffer.setSample(2, offset + 15, 0.21f);
    buffer.setSample(3, offset + count - 1, -0.31f);
    buffer.setSample(4, offset + framesPerBin + 2, -0.38f);
    buffer.setSample(5, offset + framesPerBin + 1, 0.62f);
    const std::array inputs { RecordingWaveform::Stem { 4, 1 } };
    waveform.reset(rate);
    waveform.append(buffer, offset, framesPerBin - 1, { 0, 2 }, { 2, 2 }, inputs, { 5, 1 });
    waveform.append(buffer, offset + framesPerBin - 1, count - framesPerBin + 1, { 0, 2 }, { 2, 2 }, inputs, { 5, 1 });
    RecordingWaveform::Preview preview;
    waveform.copyTo(preview);
    expect(preview.frames == count && preview.framesPerBin == 2 * framesPerBin
           && preview.bins.size() == RecordingWaveform::capacity / 2 + 2,
           "Long recordings did not coarsen waveform bins in bounded storage");
    expect(preview.bins.front().dry.minimum == -0.5f && preview.bins.front().dry.maximum == 0.75f
           && preview.bins.front().processed.maximum == 0.21f && preview.bins.back().processed.minimum == -0.31f
           && preview.bins.front().additional[0].minimum == -0.38f && preview.bins.front().secondRig.maximum == 0.62f,
           "Waveform compaction lost a peak, a channel, or the partially filled last bin");
    waveform.reset(44100);
    waveform.copyTo(preview);
    expect(preview.frames == 0 && preview.bins.empty() && preview.framesPerBin == 441,
           "A new recording kept peaks or timing from the previous take");
}

void processorCapture(const juce::File& folder)
{
    {
        Processor plugin;
        expect(plugin.standaloneRecorder() == nullptr, "The separate recorder was instantiated in the plug-in");
    }

    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    constexpr int blockSize = 512;
    auto initial = processor.values();
    initial[index(Param::input)] = 6.0f;
    processor.setValues(initial);
    processor.prepareToPlay(48000, blockSize);
    auto* recorder = processor.standaloneRecorder();
    juce::MemoryBlock rig;
    processor.getStateInformation(rig);
    expect(recorder && recorder->ready() && recorder->start(folder, { .rigState = rig, .saveInputGainDI = true }),
           "Could not start standalone recording");
    waitFor(*recorder, Recorder::State::recording);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> input(2, blockSize);
    juce::AudioBuffer<float> dryExpected(1, 2 * blockSize), wetExpected(2, 2 * blockSize);
    const auto feed = [&](float amplitude, int segment)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const auto sample = amplitude * static_cast<float>(std::sin(0.12 * i));
            input.setSample(0, i, sample);
            input.setSample(1, i, 0.0f);
            if (segment >= 0)
                dryExpected.setSample(0, segment * blockSize + i, sample);
        }
        processor.processBlock(input, midi);
        if (segment >= 0)
            for (int channel = 0; channel < 2; ++channel)
                wetExpected.copyFrom(channel, segment * blockSize, input, channel, 0, blockSize);
    };
    feed(0.2f, 0);
    RecordingWaveform::Preview preview;
    waitForWaveform(*recorder, preview, blockSize);
    expect(preview.bins.front().dry.maximum > 0.19f, "The dry waveform was empty during recording");
    recorder->togglePause();
    expect(recorder->state() == Recorder::State::paused, "Pause did not change the transport state");
    feed(0.8f, -1);
    recorder->copyWaveformTo(preview);
    expect(preview.frames == blockSize, "The live waveform advanced during the pause");
    auto moved = processor.values();
    moved[index(Param::output)] = -6.0f;
    processor.setValues(moved);
    if (processor.routingState().chain.contains(Slot::chorus))
        processor.removeEffect(Slot::chorus);
    else
        expect(processor.insertEffect(Slot::chorus), "Could not edit the captured routing");
    const auto changedChain = processor.routingState().chain;
    processor.setLocalTempo(143.0);
    recorder->noteRigAsset(Slot::cabinet, {}, { CabinetModel::bedrock, CabinetMicrophone::factory });
    recorder->togglePause();
    feed(0.3f, 1);
    waitForWaveform(*recorder, preview, 2 * blockSize);
    expect(preview.bins.back().dry.maximum < 0.31f && preview.bins.back().dry.maximum > 0.27f,
           "The waveform included paused audio or skipped the resumed input");
    const auto left = wetExpected.findMinMax(0, 0, preview.framesPerBin);
    const auto right = wetExpected.findMinMax(1, 0, preview.framesPerBin);
    expect(preview.bins.front().processed.maximum == std::max({ 0.0f, left.getEnd(), right.getEnd() })
           && preview.bins.front().processed.minimum == std::min({ 0.0f, left.getStart(), right.getStart() }),
           "The processed preview did not use the saved stereo guitar tap");
    recorder->stop();
    waitFor(*recorder, Recorder::State::saved);

    const auto take = recorder->latestTake();
    expect(take && take->frames == 2 * blockSize, "The saved take included paused frames");
    juce::MemoryBlock savedRig;
    expect(rig.getSize() > 0 && take->rigFile().getFileName() == "Rig.ct"
           && take->rigFile().loadFileAsData(savedRig) && savedRig == rig,
           "The take did not preserve its starting rig snapshot");
    std::vector<TakeAutomationEvent> moves;
    std::vector<TakeRoutingEvent> routes;
    std::vector<TakeAssetEvent> assets;
    expect(readTakeAutomation(take->automationFile(), take->frames, moves, &routes, &assets).wasOk()
        && std::any_of(moves.begin(), moves.end(), [](const TakeAutomationEvent& move)
        { return move.frame == blockSize && move.parameter == static_cast<int>(Param::output)
              && !move.duplicate && std::abs(move.value + 6.0f) < 0.01f; }),
        "The take did not preserve the rig parameter move at the first resumed sample");
    expect(routes.size() == 1 && routes[0].frame == blockSize && routes[0].chain == changedChain && routes[0].tempo == 143.0,
           "The take did not preserve routing and tempo at the first resumed sample");
    expect(assets.size() == 1 && assets[0].frame == blockSize && assets[0].slot == Slot::cabinet
        && assets[0].cabinet.model == CabinetModel::bedrock, "The take did not preserve the cabinet change");
    auto dry = openWave(take->dryFile());
    auto wet = openWave(take->wetFile());
    expect(dry && wet && dry->numChannels == 1 && wet->numChannels == 2, "Unexpected recording channel layout");
    juce::AudioBuffer<float> dryActual(1, 2 * blockSize), wetActual(2, 2 * blockSize);
    dry->read(&dryActual, 0, 2 * blockSize, 0, true, false);
    wet->read(&wetActual, 0, 2 * blockSize, 0, true, true);
    verifySamples(*dry, dryActual, dryExpected, 2 * blockSize);
    const auto gained = openWave(take->inputGainFile());
    juce::AudioBuffer<float> afterGain(1, 2 * blockSize);
    expect(take->hasInputGainDI && gained && gained->numChannels == 1 && gained->lengthInSamples == 2 * blockSize
        && gained->read(&afterGain, 0, 2 * blockSize, 0, true, false), "The gain-adjusted DI stem could not reopen");
    const auto gain = juce::Decibels::decibelsToGain(6.0f);
    for (int frame = 0; frame < 2 * blockSize; ++frame)
        expect(std::abs(afterGain.getSample(0, frame) - dryExpected.getSample(0, frame) * gain) < 1e-6f,
               "The Input Gain DI tap changed alignment or missed the engine's input gain");
    verifySamples(*wet, wetActual, wetExpected, 2 * blockSize);

    auto* player = processor.standalonePlayback();
    expect(player && player->load(take->dryFile()).wasOk() && player->play(), "Could not play the saved DI");
    input.clear();
    processor.processBlock(input, midi);
    expect(std::abs(input.getSample(0, 64) - dryExpected.getSample(0, 64)) < 1.0e-5f
           && input.getSample(1, 64) == input.getSample(0, 64), "DI preview did not play on both outputs");
    expect(player->position() > 0.0, "The playback position did not advance");
    player->stop();
    expect(!player->isPlaying(), "Playback did not stop");

    player->prepare(blockSize, 44100.0);
    expect(player->load(take->wetFile()).wasOk() && player->play(), "Could not open the processed take at a different device rate");
    input.clear();
    player->render(input, blockSize);
    expect(input.getMagnitude(0, blockSize) > 0.0001f, "The resampled preview did not contain audio");
    processor.releaseResources();
    expect(!recorder->ready() && !player->isPlaying(), "Device release left the recorder or player active");
}

void savedTakeLibrary(const juce::File& folder)
{
    const auto destination = folder.getChildFile("saved-takes");
    expect(scanSavedTakes(destination).empty(), "A missing recording folder returned takes");
    expect(destination.createDirectory().wasOk(), "Could not make a take library");
    const auto capture = [&destination](int frames)
    {
        Recorder recorder;
        recorder.prepare(48000.0, 1, 2);
        expect(recorder.start(destination), "Could not start a library test take");
        waitFor(recorder, Recorder::State::recording);
        juce::AudioBuffer<float> audio(2, frames);
        audio.clear();
        recorder.beginBlock(audio);
        recorder.endBlock(audio);
        recorder.stop();
        waitFor(recorder, Recorder::State::saved);
        return recorder.latestTake().value();
    };
    const auto older = capture(256);
    const auto newer = capture(512);
    expect(older.wetFile().setLastModificationTime(juce::Time(100000))
           && newer.wetFile().setLastModificationTime(juce::Time(200000)), "Could not order test takes by date");

    const auto makeFolder = [&](const char* name)
    {
        Recorder::Take take { destination.getChildFile(name) };
        expect(take.folder.createDirectory().wasOk(), "Could not create a test folder in the library");
        return take;
    };
    const auto partial = makeFolder("partial");
    expect(older.dryFile().copyFileTo(partial.dryFile())
           && older.wetFile().copyFileTo(partial.folder.getChildFile("Processed.partial.wav")), "Could not create a partial take");
    const auto mismatched = makeFolder("mismatched");
    expect(older.dryFile().copyFileTo(mismatched.dryFile()) && newer.wetFile().copyFileTo(mismatched.wetFile()),
           "Could not create a mismatched pair");
    const auto truncated = makeFolder("truncated");
    expect(older.dryFile().copyFileTo(truncated.dryFile()) && older.wetFile().copyFileTo(truncated.wetFile()),
           "Could not create a truncated take");
    {
        auto stream = truncated.wetFile().createOutputStream();
        expect(stream && stream->setPosition(truncated.wetFile().getSize() - 3) && stream->truncate().wasOk(),
               "Could not truncate the processed file");
    }
    const auto corrupt = makeFolder("corrupt");
    expect(older.dryFile().copyFileTo(corrupt.dryFile()) && corrupt.wetFile().replaceWithText(juce::String::repeatedString("?", 64)),
           "Could not create an unreadable stem");

    const auto takes = scanSavedTakes(destination);
    expect(takes.size() == 2, "The scan included incomplete takes or missed a saved take");
    expect(takes[0].folder == newer.folder && takes[1].folder == older.folder, "The take library was not newest-first");
    expect(takes[0].frames == 512 && takes[1].frames == 256 && takes[0].sampleRate == 48000,
           "The scan returned incorrect recorded audio metadata");

    expect(renameSavedTake(takes[0], "Lead guitar").wasOk()
           && renameSavedTake(takes[0], "\n").failed(), "The take library did not validate its display name");
    const auto named = scanSavedTakes(destination).front();
    expect(named.displayName() == "Lead guitar" && named.folder == newer.folder,
           "The renamed take lost its stable folder identity");
    const auto copies = folder.getChildFile("Take copies");
    expect(copies.createDirectory().wasOk(), "Could not create the take-copy library");
    const auto duplicate = duplicateSavedTake(named, copies);
    const auto copied = scanSavedTakes(copies);
    expect(duplicate.status.wasOk() && copied.size() == 1 && copied.front().displayName() == "Lead guitar copy"
           && copied.front().folder != named.folder && copied.front().frames == named.frames,
           "The copied take did not publish as a separate recording");
    const auto sameBytes = [](const juce::File& a, const juce::File& b)
    {
        juce::MemoryBlock original, copy;
        return a.loadFileAsData(original) && b.loadFileAsData(copy) && original == copy;
    };
    expect(sameBytes(named.dryFile(), copied.front().dryFile()) && sameBytes(named.wetFile(), copied.front().wetFile()),
           "Duplicating the take changed the audio files");
}

void configurableTakeExport(const juce::File& folder)
{
    const auto destination = folder.getChildFile("exports");
    expect(destination.createDirectory().wasOk(), "Could not create the export test folder");
    constexpr int frames = 19001;
    Recorder recorder;
    recorder.prepare(48000.0, 1, 2);
    expect(recorder.start(destination), "Could not record a take for export");
    waitFor(recorder, Recorder::State::recording);
    juce::AudioBuffer<float> audio(2, frames);
    for (int i = 0; i < frames; ++i)
        audio.setSample(0, i, 0.7f * std::sin(0.09f * static_cast<float>(i)));
    recorder.beginBlock(audio);
    for (int i = 0; i < frames; ++i)
    {
        audio.setSample(0, i, -0.2f * audio.getSample(0, i));
        audio.setSample(1, i, 0.5f * std::cos(0.04f * static_cast<float>(i)));
    }
    recorder.endBlock(audio);
    recorder.stop();
    waitFor(recorder, Recorder::State::saved);
    const auto take = recorder.latestTake().value();

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const auto verify = [&](const juce::File& source, const juce::File& output, int channels, unsigned depth)
    {
        auto original = openWave(source);
        expect(original != nullptr, "Export made the original recording unreadable");
        const std::unique_ptr<juce::AudioFormatReader> exported(formats.createReaderFor(output));
        expect(exported && exported->numChannels == static_cast<unsigned>(channels) && exported->bitsPerSample == depth
            && exported->sampleRate == 48000.0 && exported->lengthInSamples == frames,
            "Export changed the source frame count, channel count, or sample rate, or used the wrong bit depth");

        std::vector<int> inputLeft(frames), inputRight(frames), outputLeft(frames), outputRight(frames);
        const std::array input { inputLeft.data(), inputRight.data() };
        const std::array result { outputLeft.data(), outputRight.data() };
        expect(original->read(input.data(), channels, 0, frames, false)
            && exported->read(result.data(), channels, 0, frames, false), "Could not decode an exported stem");
        for (int channel = 0; channel < channels; ++channel)
            for (int frame = 0; frame < frames; ++frame)
            {
                const auto sample = input[static_cast<std::size_t>(channel)][frame];
                const auto expected = depth == 16 ? sample & ~0xffff : sample;
                expect(result[static_cast<std::size_t>(channel)][frame] == expected, "Export changed a decoded PCM sample");
            }
    };

    constexpr std::array choices {
        TakeExportOptions { TakeStems::both, TakeExportFormat::wav, 24 },
        TakeExportOptions { TakeStems::both, TakeExportFormat::flac, 24 },
        TakeExportOptions { TakeStems::dry, TakeExportFormat::wav, 16 },
        TakeExportOptions { TakeStems::processed, TakeExportFormat::flac, 16 }
    };
    juce::File wavPair;
    for (const auto& choice : choices)
    {
        float progress = 0.0f;
        int progressUpdates = 0;
        const auto result = exportTake(take, destination, choice, { {}, [&](float next)
        {
            expect(next >= progress && next <= 1.0f, "Export progress moved backward or exceeded 100 percent");
            progress = next;
            ++progressUpdates;
        } });
        if (result.status.failed())
            throw std::runtime_error(result.status.getErrorMessage().toStdString());
        expect(progressUpdates >= 3 && progress == 1.0f, "Export did not report progress through publication");
        const juce::String extension = choice.format == TakeExportFormat::wav ? ".wav" : ".flac";
        const auto dry = result.folder.getChildFile("Dry DI - Export" + extension);
        const auto wet = result.folder.getChildFile("Processed - Export" + extension);
        if (choice.stems == TakeStems::both)
            expect(result.folder.getNumberOfChildFiles(juce::File::findFiles) == 2, "Both stems left extra files in the export");
        else
            expect(result.folder.getNumberOfChildFiles(juce::File::findFiles) == 1, "A single-stem export wrote extra files");
        if (choice.stems != TakeStems::processed)
            verify(take.dryFile(), dry, 1, static_cast<unsigned>(choice.bitsPerSample));
        if (choice.stems != TakeStems::dry)
            verify(take.wetFile(), wet, 2, static_cast<unsigned>(choice.bitsPerSample));
        if (choice.format == TakeExportFormat::wav && choice.stems == TakeStems::both)
            wavPair = result.folder;
    }

    const auto again = exportTake(take, destination, choices.front());
    expect(again.status.wasOk() && again.folder != wavPair, "A repeated export reused the output folder");
    verify(take.dryFile(), wavPair.getChildFile("Dry DI - Export.wav"), 1, 24);
    expect(scanSavedTakes(destination).size() == 1, "A WAV export appeared as an original take");

    const auto existingExports = destination.getNumberOfChildFiles(juce::File::findDirectories);
    bool cancel = false;
    float canceledProgress = 0.0f;
    const auto canceled = exportTake(take, destination, choices.front(), { [&] { return cancel; }, [&](float next)
    {
        canceledProgress = next;
        cancel = next > 0.5f;
    } });
    expect(canceled.status.getErrorMessage() == "Export canceled." && canceled.folder == juce::File {}
        && canceledProgress > 0.5f && canceledProgress < 1.0f
        && destination.getNumberOfChildFiles(juce::File::findDirectories) == existingExports,
        "Canceling the second stem did not clean up both partial exports");
    verify(take.wetFile(), wavPair.getChildFile("Processed - Export.wav"), 2, 24);

    const TakeEdit edit { 16, 272, 32, 32, -6.0f, 100 };
    TakeEdit reopened;
    expect(saveTakeEdit(take, edit).wasOk() && loadTakeEdit(take, reopened).wasOk() && reopened == edit,
           "A reopened take lost its edit or manual sync offset");
    expect(saveTakeEdit(take, { 20, 10 }).failed() && loadTakeEdit(take, reopened).wasOk() && reopened == edit,
           "An invalid edit replaced a saved edit");
    const auto edited = exportTake(take, destination, { TakeStems::dry, TakeExportFormat::wav, 32, reopened });
    const auto editedAudio = openWave(edited.folder.getChildFile("Dry DI - Export.wav"));
    const auto original = openWave(take.dryFile());
    juce::AudioBuffer<float> trimmed(1, 256), beforeEdit(1, 256);
    expect(edited.status.wasOk() && editedAudio && original && original->lengthInSamples == frames
        && editedAudio->lengthInSamples == 256 && editedAudio->usesFloatingPointData
        && editedAudio->read(&trimmed, 0, 256, 0, true, false) && original->read(&beforeEdit, 0, 256, 16, true, false),
        "A take edit changed the source WAV or wrote the wrong length");
    expect(trimmed.getSample(0, 0) == 0.0f && trimmed.getSample(0, 255) == 0.0f
        && std::abs(trimmed.getSample(0, 90) - 0.501187f * beforeEdit.getSample(0, 90)) < 1e-6f,
        "Exported audio did not apply fades and gain inside the trimmed range");

    const Recorder::Take broken { folder.getChildFile("missing-processed"), frames, 48000 };
    expect(broken.folder.createDirectory().wasOk() && take.dryFile().copyFileTo(broken.dryFile()),
           "Could not create a take with a missing stem");
    const auto before = destination.getNumberOfChildFiles(juce::File::findDirectories | juce::File::findFiles);
    expect(exportTake(broken, destination, choices.front()).status.failed(), "Export accepted a missing processed stem");
    expect(destination.getNumberOfChildFiles(juce::File::findDirectories | juce::File::findFiles) == before,
           "A failed pair export left partial output behind");
}

void captureBitDepths(const juce::File& folder)
{
    Recorder recorder;
    recorder.prepare(96000, 1, 2);
    expect(!recorder.start(folder, { .bitsPerSample = 8 }), "Recorder accepted an unsupported bit depth");
    juce::AudioBuffer<float> samples(2, 256);
    samples.clear();
    samples.setSample(0, 0, 1.25f);
    for (const auto bits : { 16, 32 })
    {
        expect(recorder.start(folder, { .bitsPerSample = bits }), "Could not open the selected recording format");
        waitFor(recorder, Recorder::State::recording);
        recorder.beginBlock(samples);
        recorder.endBlock(samples);
        recorder.stop();
        waitFor(recorder, Recorder::State::saved);
        const auto take = recorder.latestTake().value();
        const auto saved = scanSavedTakes(folder);
        expect(std::any_of(saved.begin(), saved.end(), [&](const Recorder::Take& candidate) { return candidate.folder == take.folder; }),
               "The take library did not reopen the selected capture format");
        for (const auto& file : { take.dryFile(), take.wetFile() })
        {
            const auto reader = openWave(file);
            expect(reader && reader->bitsPerSample == static_cast<unsigned>(bits) && reader->sampleRate == 96000
                && reader->usesFloatingPointData == (bits == 32), "Recorder wrote the wrong sample format");
            if (bits == 32)
            {
                juce::AudioBuffer<float> decoded(2, 1);
                expect(reader->read(&decoded, 0, 1, 0, true, true) && decoded.getSample(0, 0) == 1.25f,
                       "Float recording clipped a sample above unity");
            }
        }
    }
    expect(recorder.start(folder, { .saveDry = false }), "Could not start a processed-only take");
    waitFor(recorder, Recorder::State::recording);
    recorder.beginBlock(samples);
    recorder.endBlock(samples);
    recorder.stop();
    waitFor(recorder, Recorder::State::saved);
    const auto take = recorder.latestTake().value();
    expect(!take.dryFile().exists() && take.wetFile().existsAsFile(), "Disabled Dry DI was written");
    const auto takes = scanSavedTakes(folder);
    expect(std::any_of(takes.begin(), takes.end(), [&](const Recorder::Take& saved)
        { return saved.folder == take.folder && !saved.hasDry && saved.hasProcessed; }),
        "Processed-only recording could not reopen");
    const auto interrupted = folder.getChildFile("Interrupted take");
    const auto partial = interrupted.getChildFile("Processed.partial.wav");
    const auto legacyRig = interrupted.getChildFile("Rig.cyfrin");
    juce::MemoryBlock rig;
    juce::AudioProcessor::copyXmlToBinary(juce::XmlElement("CyfrinTone"), rig);
    expect(interrupted.createDirectory().wasOk() && take.wetFile().copyFileTo(partial)
           && legacyRig.replaceWithData(rig.getData(), rig.getSize()) && Recorder::Take { interrupted }.rigFile() == legacyRig,
           "Could not stage an interrupted take with a legacy rig");
    const auto recovered = recoverTakeAudio(interrupted, folder);
    const auto restored = scanSavedTakes(folder);
    expect(recovered.status.wasOk() && partial.existsAsFile()
        && std::any_of(restored.begin(), restored.end(), [&](const Recorder::Take& saved)
            { return saved.folder == recovered.folder && saved.frames == take.frames && !saved.hasDry && saved.hasProcessed; }),
        "Recovery did not publish a readable take while preserving the original partial WAV");
    const auto recoveredRig = Recorder::Take { recovered.folder }.rigFile();
    juce::MemoryBlock recoveredState;
    expect(legacyRig.existsAsFile() && recoveredRig.getFileName() == "Rig.ct"
           && recoveredRig.loadFileAsData(recoveredState) && recoveredState == rig,
           "Recovery did not preserve the legacy rig in a new .ct snapshot");
}

void captureIndependentMicrophone(const juce::File& folder)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    auto layout = processor.getBusesLayout();
    layout.inputBuses.set(0, juce::AudioChannelSet::stereo());
    expect(processor.setBusesLayout(layout), "Could not open two standalone input channels");
    constexpr int frames = 512;
    processor.prepareToPlay(48000, frames);
    auto& recorder = *processor.standaloneRecorder();
    expect(recorder.canUseMicrophone(), "Two interface inputs did not enable separate microphone capture");
    recorder.setMicrophoneInputEnabled(true);
    expect(recorder.start(folder, { .savePracticeMix = true, .saveMicrophone = true }), "Could not start an independent microphone take");
    waitFor(recorder, Recorder::State::recording);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> input(2, frames);
    input.clear();
    juce::FloatVectorOperations::fill(input.getWritePointer(1), 0.35f, frames);
    processor.processBlock(input, midi);
    recorder.stop();
    waitFor(recorder, Recorder::State::saved);
    const auto take = recorder.latestTake().value();
    const auto dry = openWave(take.dryFile());
    const auto wet = openWave(take.wetFile());
    const auto microphone = openWave(take.microphoneFile());
    const auto mix = openWave(take.practiceMixFile());
    expect(take.hasMicrophone && dry && wet && microphone && mix && dry->numChannels == 1
           && microphone->numChannels == 1 && microphone->lengthInSamples == frames,
           "The microphone take was missing a mono source or aligned audio");
    for (auto* stem : { dry.get(), wet.get(), mix.get(), microphone.get() })
    {
        juce::AudioBuffer<float> output(static_cast<int>(stem->numChannels), frames);
        expect(stem->read(&output, 0, frames, 0, true, stem->numChannels > 1), "Could not read a microphone take stem");
        expect(std::abs(output.getSample(0, 400) - (stem == microphone.get() ? 0.35f : 0.0f)) < 1e-5f,
               "The microphone signal leaked into the guitar rig or the muted practice mix");
    }
    const auto saved = scanSavedTakes(folder);
    expect(std::any_of(saved.begin(), saved.end(), [&](const Recorder::Take& candidate)
        { return candidate.folder == take.folder && candidate.hasMicrophone; }), "The take library lost the microphone stem");
    processor.releaseResources();
}

/// Compare live and offline timing, recall reamp links and verify delayed echoes beyond four seconds.
void offlineReamp(const juce::File& folder)
{
    constexpr int rate = 44100, dryFrames = 4097, blockSize = 512;
    const auto destination = folder.getChildFile("reamp");
    const auto renders = folder.getChildFile("reamp outputs outside the take library");
    expect(destination.createDirectory().wasOk() && renders.createDirectory().wasOk(), "Could not create the reamp test destinations");
    Recorder recorder;
    recorder.prepare(rate, 1, 2);
    expect(recorder.start(destination), "Could not start the reamp test take");
    waitFor(recorder, Recorder::State::recording);
    juce::AudioBuffer<float> audio(2, dryFrames);
    for (int i = 0; i < dryFrames; ++i)
        audio.setSample(0, i, 0.17f + 0.12f * std::sin(0.086f * static_cast<float>(i)));
    recorder.beginBlock(audio);
    audio.clear();
    recorder.endBlock(audio);
    recorder.stop();
    waitFor(recorder, Recorder::State::saved);
    const auto take = recorder.latestTake().value();

    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    processor.prepareToPlay(48000.0, blockSize);
    processor.selectCabinetConvolution(CabinetConvolution::lowLatency);

    const auto ir = folder.getChildFile("test reamp cabinet.wav");
    writeWave(ir.getFullPathName().toStdString(), { 48000, { 0.8f, 0.3f, -0.2f, -0.1f }, {} });
    processor.requestAsset(Slot::cabinet, ir);
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while ((processor.assetStatus(Slot::cabinet).loading || processor.cabinetModeStatus().active != CabinetConvolution::lowLatency)
           && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(2ms);
    expect(processor.assetStatus(Slot::cabinet).custom && processor.cabinetModeStatus().active == CabinetConvolution::lowLatency,
           "The custom cabinet or low-latency convolution was unavailable");

    expect(processor.insertEffect(Slot::delay) && processor.duplicateEffect(Slot::delay), "Could not add the paired delay stages");
    processor.splitRoutingBefore(Slot::delay);
    processor.moveEffectToSection(Slot::delay2, ChainSection::branchB);
    expect(processor.insertEffect(Slot::throughZeroFlanger, Slot::delay)
           && processor.getLatencySamples() == static_cast<int>(Engine::latencyFor(CabinetConvolution::lowLatency)
                                                           + ThroughZeroFlanger::referenceDelay(48000.0)),
           "Could not add the through-zero stage or report its reamp latency");
    auto settings = processor.values();
    settings[index(Param::delaySync)] = 1.0f;
    settings[index(Param::delayMix)] = 65.0f;
    settings[index(Param::branchBlend)] = 37.0f;
    processor.setValues(settings);
    processor.setLocalTempo(137);
    const auto rig = processor.snapshotReampRig();
    expect(rig.playback.chain.parallel.active() && rig.playback.chain.contains(Slot::delay2) && rig.tempo == 137.0,
           "The reamp snapshot missed the parallel chain or tempo");

    // The live processor at the file rate is the reference for the same rig.
    processor.prepareToPlay(rate, blockSize);
    const auto latency = processor.getLatencySamples();
    expect(latency == static_cast<int>(Engine::latencyFor(CabinetConvolution::lowLatency)
                                       + ThroughZeroFlanger::referenceDelay(rate)),
           "The reamp reference did not update its latency for the file's sample rate");
    const auto frames = dryFrames + rate * reampTailSeconds;
    juce::AudioBuffer<float> expected(2, frames + latency);
    expected.clear();
    const auto dry = openWave(take.dryFile());
    expect(dry && dry->read(&expected, 0, dryFrames, 0, true, false), "Could not read the reamp input fixture");
    juce::MidiBuffer midi;
    for (int start = 0; start < expected.getNumSamples(); start += blockSize)
    {
        juce::AudioBuffer<float> block(expected.getArrayOfWritePointers(), 2, start,
            std::min(blockSize, expected.getNumSamples() - start));
        processor.processBlock(block, midi);
    }
    expect(expected.getMagnitude(latency + dryFrames, frames - dryFrames) > 0.001f, "The reference delay did not produce a tail");

    processor.standalonePractice()->metronome().setEnabled(true);
    processor.setLocalTempo(80);
    settings[index(Param::bypass)] = 1.0f;
    processor.setValues(settings);
    const auto reamped = reampTake(take, renders, rig);
    if (reamped.status.failed())
        throw std::runtime_error(reamped.status.getErrorMessage().toStdString());
    const auto file = reamped.folder.getChildFile("Reamped.wav");
    const auto reader = openWave(file);
    expect(reader && reader->sampleRate == rate && reader->numChannels == 2 && reader->bitsPerSample == 24
           && reader->lengthInSamples >= frames && savedReampTailSeconds(take, file) > 0, "Reamp did not preserve timing or write a stereo 24-bit WAV");

    juce::AudioBuffer<float> actual(2, frames);
    expect(reader->read(&actual, 0, frames, 0, true, true), "Could not read the reamped WAV");
    for (int channel = 0; channel < 2; ++channel)
        for (int frame = 0; frame < frames; ++frame)
            expect(std::abs(actual.getSample(channel, frame) - expected.getSample(channel, frame + latency)) < 4.0e-7f,
                   "The reamped output differs from the live rig and its compensated tail");
    expect(processor.values()[index(Param::bypass)] > 0.5f && processor.displayTempo() == 80.0,
           "Reamping modified the live rig");
    expect(scanSavedTakes(destination).size() == 1, "Reamping changed the list of original takes");
    expect(reamped.warning.isEmpty() && scanReampVersions(take) == std::vector { file },
           "A reamp in another folder was not linked to its original take");

    const auto legacy = destination.getChildFile(take.folder.getFileName() + " - Reamped (2)");
    const auto legacyFile = legacy.getChildFile("Reamped.wav");
    expect(legacy.createDirectory().wasOk() && file.copyFileTo(legacyFile)
           && legacyFile.setLastModificationTime(juce::Time(100000)), "Could not create an older reamp fixture");
    expect(scanReampVersions(take) == std::vector { legacyFile, file }, "The original take missed an older sibling reamp");
    const auto moved = renders.getChildFile("older reamp moved to a different folder.wav");
    const auto corrupt = renders.getChildFile("incomplete reamp.wav");
    expect(file.copyFileTo(moved) && file.copyFileTo(corrupt), "Could not create the external reamp fixtures");
    {
        auto stream = corrupt.createOutputStream();
        expect(stream && stream->setPosition(corrupt.getSize() - 3) && stream->truncate().wasOk(),
               "Could not truncate the reamp fixture");
    }
    expect(linkReampVersion(take, corrupt) == ReampLink::incompatible && linkReampVersion(take, take.dryFile()) == ReampLink::incompatible,
           "The reamp library accepted a truncated or misaligned version");
    expect(linkReampVersion(take, moved) == ReampLink::saved && linkReampVersion(take, moved) == ReampLink::saved,
           "Could not link an existing reamp by path");
    expect(scanReampVersions(take).size() == 3, "Linking the same version twice changed the number of available renders");
    expect(moved.deleteFile() && scanReampVersions(take) == std::vector { legacyFile, file },
           "Refreshing the reamp list retained a missing file");

    const Recorder::Take sessionTake { folder.getChildFile("take with unavailable link storage"), take.frames, take.sampleRate };
    expect(sessionTake.folder.createDirectory().wasOk() && sessionTake.folder.getChildFile("Reamp links").create().wasOk(),
           "Could not make the session-only reamp fixture");
    expect(linkReampVersion(sessionTake, file) == ReampLink::sessionOnly
           && scanReampVersions(sessionTake, std::array { file }) == std::vector { file },
           "Unavailable link storage prevented audition in the current session");

    auto* player = processor.standalonePlayback();
    expect(player != nullptr && player->load(scanReampVersions(take).back()).wasOk() && player->play(),
           "Could not audition the linked reamp");
    juce::AudioBuffer<float> preview(2, blockSize);
    preview.clear();
    processor.processBlock(preview, midi);
    for (int channel = 0; channel < 2; ++channel)
        for (int frame = 0; frame < blockSize; ++frame)
            expect(std::abs(preview.getSample(channel, frame) - actual.getSample(channel, frame)) < 1.0e-6f,
                   "The reamp audition did not play the selected WAV cleanly");
    player->stop();

    // The second paired echo arrives six seconds after the source at the minimum supported tempo.
    auto longEcho = rig;
    longEcho.playback.chain = { defaultRackOrder, slotBit(Slot::pingPong) };
    longEcho.primary = defaults();
    for (const auto parameter : { Param::pingPongOn, Param::pingPongPairs, Param::pingPongSync, Param::pingPongDottedQuarter })
        longEcho.primary[index(parameter)] = 1.0f;
    longEcho.primary[index(Param::pingPongMix)] = 100.0f;
    longEcho.primary[index(Param::pingPongFeedback)] = 0.0f;
    longEcho.tempo = 30.0;
    const auto extended = reampTake(take, renders, longEcho, false, false);
    const auto echoFile = extended.folder.getChildFile("Reamped.wav");
    const auto echoReader = openWave(echoFile);
    juce::AudioBuffer<float> echoAudio(2, dryFrames);
    expect(extended.status.wasOk() && savedReampTailSeconds(take, echoFile) >= 6 && echoReader
           && echoReader->read(&echoAudio, 0, dryFrames, rate * 6, true, true)
           && echoAudio.getMagnitude(0, dryFrames) > 0.0001f, "Reamp cut off the second slow paired echo");

    const auto swappedIr = folder.getChildFile("Alternate test cabinet.wav");
    writeWave(swappedIr.getFullPathName().toStdString(), { rate, { -0.4f, 0.2f, 0.05f }, {} });
    SignalRouting recordedRouting;
    recordedRouting.restore(rig.playback.chain);
    expect(recordedRouting.remove(Slot::throughZeroFlanger), "Could not create a routing automation fixture");
    constexpr auto eventFrame = 2 * blockSize + 17;
    const std::array routingEvents { TakeRoutingEvent { eventFrame, recordedRouting.state().chain,
        slotBit(Slot::throughZeroFlanger), rig.tempo, rig.midiBypass } };
    const std::array assetEvents { TakeAssetEvent { eventFrame, Slot::cabinet, swappedIr, {},
        swappedIr.getSize(), swappedIr.getLastModificationTime() } };
    expect(writeTakeAutomation(take.automationFile(), {}, routingEvents, assetEvents).wasOk(), "Could not save a recorded rig fixture");
    const auto withMoves = reampTake(take, renders, rig, true);
    if (withMoves.status.failed())
        throw std::runtime_error(withMoves.status.getErrorMessage().toStdString());
    const auto withMovesReader = openWave(withMoves.folder.getChildFile("Reamped.wav"));
    juce::AudioBuffer<float> withMovesAudio(2, dryFrames);
    expect(withMovesReader && withMovesReader->lengthInSamples >= frames && withMoves.warning.contains("changed DSP latency")
        && withMovesReader->read(&withMovesAudio, 0, dryFrames, 0, true, true), "Reamp did not publish the recorded rig changes");
    expect(std::abs(withMovesAudio.getSample(0, eventFrame / 2) - actual.getSample(0, eventFrame / 2)) < 1e-6f,
           "Rig automation affected audio before the saved event");
    bool changedOutput = false;
    for (int sample = eventFrame + blockSize; sample < dryFrames; ++sample)
        changedOutput = changedOutput || std::abs(withMovesAudio.getSample(0, sample) - actual.getSample(0, sample)) > 1e-3f;
    expect(changedOutput, "Recorded rig changes did not affect reamped audio");

    // The bypassed rack emits the unprocessed impulse at the active delay of each route.
    constexpr int alignmentFrames = 24576;
    constexpr std::array impulses { 2048, 10240, 20480 };
    Recorder::Take changingDelay { folder.getChildFile("Changing latency"), alignmentFrames, rate };
    expect(changingDelay.folder.createDirectory().wasOk(), "Could not create the latency fixture");
    Wave alignmentDI { rate, std::vector<float>(alignmentFrames), {} };
    for (const auto impulse : impulses)
        alignmentDI.left[impulse] = 0.5f;
    writeWave(changingDelay.dryFile().getFullPathName().toStdString(), alignmentDI);
    const std::array delayMoves {
        TakeRoutingEvent { 6144, recordedRouting.state().chain, slotBit(Slot::throughZeroFlanger), rig.tempo, true },
        TakeRoutingEvent { 14336, rig.playback.chain, {}, rig.tempo, true }
    };
    expect(writeTakeAutomation(changingDelay.automationFile(), {}, delayMoves).wasOk(),
           "Could not save both latency transitions");
    auto bypassed = rig;
    bypassed.midiBypass = true;
    const auto aligned = reampTake(changingDelay, renders, bypassed, true);
    const auto alignedReader = openWave(aligned.folder.getChildFile("Reamped.wav"));
    juce::AudioBuffer<float> alignmentAudio(2, alignmentFrames);
    expect(aligned.status.wasOk() && alignedReader && aligned.warning.contains("aligned each delay interval")
           && alignedReader->lengthInSamples == alignmentFrames + reampTailSeconds * rate
           && alignedReader->read(&alignmentAudio, 0, alignmentFrames, 0, true, true),
           "Could not read the latency-compensated reamp");
    for (int frame = 0; frame < alignmentFrames; ++frame)
        expect(std::abs(alignmentAudio.getSample(0, frame) - alignmentDI.left[frame]) < 1.0e-6f
               && std::abs(alignmentAudio.getSample(1, frame) - alignmentDI.left[frame]) < 1.0e-6f,
               "Reamp shifted or repeated an impulse across a latency change");
    expect(swappedIr.deleteFile() && reampTake(take, renders, rig, true).status.failed(),
           "Reamp silently substituted a missing recorded asset");

    expect(ir.deleteFile(), "Could not remove the test cabinet IR");
    const auto before = renders.getNumberOfChildFiles(juce::File::findDirectories);
    expect(reampTake(take, renders, rig).status.failed(), "Reamp silently substituted a missing asset");
    expect(renders.getNumberOfChildFiles(juce::File::findDirectories) == before,
           "A failed reamp left an output folder");
    processor.releaseResources();
}

/// Verify both live recovery WAVs can be read while the writer still accepts audio.
void checkpointWhileRecording(const juce::File& folder)
{
    const auto parent = folder.getChildFile("Live checkpoints");
    expect(parent.createDirectory().wasOk(), "Could not create a checkpoint test folder");
    Recorder recorder;
    recorder.prepare(48000, 2, 2);
    expect(recorder.start(parent, { .bitsPerSample = 32 }), "Could not start the checkpoint test take");
    waitFor(recorder, Recorder::State::recording);
    const auto takes = parent.findChildFiles(juce::File::findDirectories, false);
    expect(takes.size() == 1, "The checkpoint test did not open a take folder");
    const auto directory = takes.getFirst();

    constexpr int frames = 512;
    juce::AudioBuffer<float> audio(2, frames);
    for (int channel = 0; channel < 2; ++channel)
        juce::FloatVectorOperations::fill(audio.getWritePointer(channel), 0.25f, frames);
    recorder.beginBlock(audio);
    for (int channel = 0; channel < 2; ++channel)
        juce::FloatVectorOperations::fill(audio.getWritePointer(channel), -0.125f, frames);
    recorder.endBlock(audio);

    const auto readable = [&](const char* name, float signal)
    {
        const auto reader = openWave(directory.getChildFile(name));
        juce::AudioBuffer<float> buffer(2, 1);
        return reader && reader->lengthInSamples == frames && reader->read(&buffer, 0, 1, frames - 1, true, true)
            && buffer.getSample(0, 0) == signal && buffer.getSample(1, 0) == signal;
    };
    const auto deadline = std::chrono::steady_clock::now() + 4s;
    bool checkpointed = false;
    while (recorder.state() == Recorder::State::recording && std::chrono::steady_clock::now() < deadline)
    {
        checkpointed = readable("Dry DI.partial.wav", 0.25f) && readable("Processed.partial.wav", -0.125f);
        if (checkpointed)
            break;
        std::this_thread::sleep_for(10ms);
    }
    expect(checkpointed && recorder.state() == Recorder::State::recording, "The live WAV checkpoint was incomplete");
    recorder.stop();
    waitFor(recorder, Recorder::State::saved);
    expect(recorder.latestTake()->frames == frames, "Finalization lost the checkpointed samples");
}

/// Check the saved prefix after a device stop or FIFO exhaustion, including recovery at a higher sample rate.
void interruptedCapture(const juce::File& folder)
{
    Recorder recorder;
    recorder.prepare(48000.0, 2, 2);
    expect(!recorder.start(folder.getChildFile("missing")), "The recorder accepted a missing destination");
    expect(recorder.start(folder), "Could not start a stereo take");
    waitFor(recorder, Recorder::State::recording);
    juce::AudioBuffer<float> audio(2, 128);
    audio.clear();
    recorder.beginBlock(audio);
    recorder.deviceStopped();
    recorder.endBlock(audio);
    waitFor(recorder, Recorder::State::saved);
    expect(recorder.latestTake()->frames == 128 && recorder.notice().contains("device changed"),
           "An in-flight block was lost when the audio device stopped");

    constexpr int highRate = 96000;
    recorder.prepare(highRate, 2, 2);
    expect(recorder.start(folder), "Could not start at the new sample rate after reconnecting the audio device");
    waitFor(recorder, Recorder::State::recording);
    // Reserve a known backlog in a single block so writer scheduling cannot hide an undersized FIFO.
    juce::AudioBuffer<float> backlog(2, highRate * 3 / 2);
    backlog.clear();
    recorder.beginBlock(backlog);
    recorder.endBlock(backlog);
    juce::AudioBuffer<float> oversized(2, highRate * 2 + 1);
    oversized.clear();
    recorder.beginBlock(oversized);
    recorder.endBlock(oversized);
    waitFor(recorder, Recorder::State::saved);
    expect(recorder.latestTake()->frames == backlog.getNumSamples() && recorder.latestTake()->sampleRate == highRate
           && recorder.notice().contains("buffer filled"),
           "A full recording buffer did not preserve the completed portion");

    const auto lastFolder = recorder.latestTake()->folder;
    expect(recorder.start(folder), "Could not start another take after a buffer overrun");
    recorder.stop();
    waitFor(recorder, Recorder::State::idle);
    expect(recorder.latestTake()->folder == lastFolder, "An empty take replaced the previous recording");
}

void countInCaptureOffset(const juce::File& folder)
{
    Recorder recorder;
    recorder.prepare(8000, 1, 2);
    expect(recorder.start(folder, { .countInBeats = 4, .tempo = 320.0 }), "Recorder could not arm a count-in");
    waitFor(recorder, Recorder::State::countingIn);
    juce::AudioBuffer<float> audio(2, 256);
    audio.clear();
    for (int i = 0; i < 23; ++i)
    {
        const auto leadIn = recorder.beginBlock(audio);
        expect(leadIn.countInFrames == 256, "The recorder shortened a full count-in block");
        recorder.endBlock(audio);
    }
    RecordingWaveform::Preview preview;
    recorder.copyWaveformTo(preview);
    expect(preview.bins.empty() && preview.frames == 0, "The count-in appeared in the recording waveform");
    // At 8 kHz and 320 BPM, four beats cover 6000 frames, leaving 112 in the last callback.
    constexpr int remaining = 112;
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
    {
        juce::FloatVectorOperations::fill(audio.getWritePointer(channel), -0.7f, remaining);
        juce::FloatVectorOperations::fill(audio.getWritePointer(channel, remaining), 0.25f, 256 - remaining);
    }
    const auto split = recorder.beginBlock(audio);
    expect(split.countInFrames == remaining, "The recorder quantized the count-in to a callback");
    juce::FloatVectorOperations::fill(audio.getWritePointer(0, remaining), -0.25f, 256 - remaining);
    juce::FloatVectorOperations::fill(audio.getWritePointer(1, remaining), 0.5f, 256 - remaining);
    recorder.endBlock(audio);
    recorder.stop();
    waitFor(recorder, Recorder::State::saved);
    const auto take = recorder.latestTake();
    constexpr auto frames = 256 - remaining;
    waitForWaveform(recorder, preview, frames);
    expect(preview.bins.front().dry.minimum == 0 && preview.bins.front().dry.maximum == 0.25f
           && preview.bins.front().processed.minimum == -0.25f && preview.bins.front().processed.maximum == 0.5f,
           "The waveform did not start at the exact count-in boundary");
    expect(take && take->frames == frames, "The saved take included count-in frames");
    auto dry = openWave(take->dryFile());
    auto wet = openWave(take->wetFile());
    expect(dry && wet && dry->lengthInSamples == frames && wet->lengthInSamples == frames, "The count-in changed stem lengths");
    juce::AudioBuffer<float> input(1, frames), processed(2, frames);
    expect(dry->read(&input, 0, frames, 0, true, false) && wet->read(&processed, 0, frames, 0, true, true),
           "Could not read recorded samples after the count-in");
    for (int i = 0; i < frames; ++i)
        expect(std::abs(input.getSample(0, i) - 0.25f) < 1.0e-6f
            && std::abs(processed.getSample(0, i) + 0.25f) < 1.0e-6f
            && std::abs(processed.getSample(1, i) - 0.5f) < 1.0e-6f,
            "Recording taps picked up audio before the count-in boundary");
}

void practiceMixDeviceStop(const juce::File& folder)
{
    constexpr int frames = 256;
    Recorder recorder;
    recorder.prepare(48000.0, 1, 1);
    expect(recorder.start(folder, { .savePracticeMix = true }), "Could not start a mono-device practice mix");
    waitFor(recorder, Recorder::State::recording);

    juce::AudioBuffer<float> audio(1, frames);
    const auto fill = [&](float amplitude)
    {
        juce::FloatVectorOperations::fill(audio.getWritePointer(0), amplitude, frames);
    };
    fill(0.2f);
    const auto block = recorder.beginBlock(audio);
    recorder.deviceStopped();
    fill(0.4f);
    recorder.endBlock(audio);
    const auto elapsedBeforeMix = recorder.elapsedSeconds();
    fill(0.6f);
    recorder.endMonitorBlock(audio);
    waitFor(recorder, Recorder::State::saved);

    const auto take = recorder.latestTake();
    expect(block.capturesPracticeMix && elapsedBeforeMix == 0.0 && take && take->hasPracticeMix && take->frames == frames
        && recorder.notice().contains("device changed"), "The recorder published or lost an incomplete practice-mix block");
    const auto mix = openWave(take->practiceMixFile());
    const auto processed = openWave(take->wetFile());
    expect(mix && processed && mix->numChannels == 2 && processed->numChannels == 1,
           "A mono device did not save a stereo practice mix and a mono guitar stem");
    juce::AudioBuffer<float> actual(2, frames);
    expect(mix->read(&actual, 0, frames, 0, true, true), "Could not read the dual-mono practice mix");
    for (int i = 0; i < frames; ++i)
        expect(std::abs(actual.getSample(0, i) - 0.6f) < 3.0e-7f && actual.getSample(0, i) == actual.getSample(1, i),
               "A mono practice mix did not preserve the monitor signal in both channels");
}

void cameraFailureKeepsAudio(const juce::File& folder)
{
    Recorder recorder;
    recorder.prepare(48000.0, 1, 1);
    const VideoOptions video { folder.getChildFile("missing-camera").getFullPathName(), VideoAudio::practiceMix };
    expect(recorder.start(folder, { .video = video }), "Could not open a take with optional video");
    waitFor(recorder, Recorder::State::recording);
    expect(!recorder.isCapturingVideo(), "An unavailable camera was reported as recording");
    juce::AudioBuffer<float> audio(1, 256);
    audio.clear();
    const auto block = recorder.beginBlock(audio);
    recorder.endBlock(audio);
    recorder.endMonitorBlock(audio);
    recorder.stop();
    waitFor(recorder, Recorder::State::saved);
    const auto take = recorder.latestTake();
    expect(take && take->hasPracticeMix && take->frames == 256 && block.capturesPracticeMix
        && take->dryFile().existsAsFile() && take->wetFile().existsAsFile() && !take->videoFile().exists()
        && recorder.notice().contains("Video unavailable"), "Camera failure did not preserve and report the WAV take");
}

bool runMediaTool(const juce::StringArray& arguments, juce::String& output)
{
    juce::ChildProcess process;
    if (!process.start(arguments))
        return false;
    output = process.readAllProcessOutput();
    return process.getExitCode() == 0;
}

#if JUCE_LINUX
/// Exercise idle preview, recording handoff, recovery after camera loss, and final release using one exclusive synthetic device.
void cameraPreviewHandoff(const juce::File& folder)
{
    const auto path = juce::SystemStats::getEnvironmentVariable("PATH", {});
    juce::File realFfmpeg;
    for (const auto& directory : juce::StringArray::fromTokens(path, ":", ""))
    {
        if (!juce::File::isAbsolutePath(directory))
            continue;
        const auto candidate = juce::File(directory).getChildFile("ffmpeg");
        if (candidate.existsAsFile())
        {
            realFfmpeg = candidate;
            break;
        }
    }
    expect(realFfmpeg.existsAsFile(), "Could not locate FFmpeg for the camera preview test");
    const auto tools = folder.getChildFile("camera tools");
    const auto fixture = tools.getChildFile("ffmpeg");
    const auto cameraLock = tools.getChildFile("device.lock");
    const auto captureFolder = folder.getChildFile("Preview take");
    expect(tools.createDirectory().wasOk() && captureFolder.createDirectory().wasOk(), "Could not prepare the preview test folders");

    // The wrapper supplies real-time video in place of V4L2 and models an exclusively opened device.
    const auto script = R"script(#!/bin/bash
set -eu
args=()
while (($#)); do
    if [[ "$1" == -f && "${2-}" == v4l2 ]]; then
        args+=(-f lavfi)
        shift 2
        colour=blue
        duration=
        clock=
        if [[ "${1-}" == -timestamps ]]; then
            shift 2
            colour=red
            # Match the capture clock origin while preserving the 30 FPS timestamps.
            # Arrival-time stamping can duplicate timestamps when FFmpeg catches up.
            clock=',setpts=PTS+RTCSTART/(TB*1000000)'
            if [[ "${2-}" == */'Disconnected webcam' ]]; then
                duration=:d=2
            fi
        fi
        [[ "$1" == -i ]]
        shift 2
        exec 9>"$CYFRIN_TEST_PREVIEW_LOCK"
        flock -n 9
        args+=(-i "color=c=$colour:s=160x90:r=30$duration,realtime$clock")
    else
        args+=("$1")
        shift
    fi
done
exec "$CYFRIN_TEST_PREVIEW_FFMPEG" "${args[@]}"
)script";
    expect(fixture.replaceWithText(script, false, false, "\n") && fixture.setExecutePermission(true),
           "Could not prepare the synthetic camera wrapper");
    expect(setenv("CYFRIN_TEST_PREVIEW_FFMPEG", realFfmpeg.getFullPathName().toRawUTF8(), 1) == 0
        && setenv("CYFRIN_TEST_PREVIEW_LOCK", cameraLock.getFullPathName().toRawUTF8(), 1) == 0
        && setenv("PATH", (tools.getFullPathName() + ":" + path).toRawUTF8(), 1) == 0,
        "Could not activate the synthetic camera wrapper");
    const juce::ScopeGuard restore { [&]
    {
        setenv("PATH", path.toRawUTF8(), 1);
        unsetenv("CYFRIN_TEST_PREVIEW_LOCK");
        unsetenv("CYFRIN_TEST_PREVIEW_FFMPEG");
    } };

    const auto preview = std::make_shared<CameraPreview>();
    const auto camera = captureFolder.getChildFile("Synthetic webcam").getFullPathName();
    const auto waitForColour = [&preview](bool red, const char* message)
    {
        const auto deadline = std::chrono::steady_clock::now() + 7s;
        while (std::chrono::steady_clock::now() < deadline)
        {
            const auto image = preview->snapshot().frame;
            if (image.isValid())
            {
                const auto pixel = image.getPixelAt(image.getWidth() / 2, image.getHeight() / 2);
                if ((red ? pixel.getRed() : pixel.getBlue()) > 200)
                    return;
            }
            std::this_thread::sleep_for(20ms);
        }
        throw std::runtime_error(juce::String(message).toStdString() + " " + preview->snapshot().message.toStdString());
    };
    const auto expectSmoothPreview = [&preview](const char* phase)
    {
        // Give the decoder time to settle after the first image, while requiring a full two-second cadence check.
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        const auto deadline = started + 4s;
        std::deque<Clock::time_point> updates;
        auto previous = preview->snapshot().frame;
        std::size_t best = 0;
        for (auto now = Clock::now(); now < deadline; now = Clock::now())
        {
            auto frame = preview->snapshot().frame;
            if (frame.isValid() && frame != previous)
            {
                previous = std::move(frame);
                updates.push_back(now);
            }
            while (!updates.empty() && now - updates.front() >= 2s)
                updates.pop_front();
            if (now - started >= 2s)
            {
                best = std::max(best, updates.size());
                if (best >= 40)
                    return;
            }
            std::this_thread::sleep_for(5ms);
        }
        throw std::runtime_error(std::string("The ") + phase + " preview delivered at most " + std::to_string(best)
                                 + " updates in a two-second window from a 30 FPS feed. Expected at least 40.");
    };

    preview->show(camera);
    waitForColour(false, "No live image before recording.");
    expectSmoothPreview("idle");
    PerformanceVideo capture(captureFolder);
    const auto started = capture.start({ camera, VideoAudio::processed, preview }, [] { return true; });
    if (started.failed())
        throw std::runtime_error(started.getErrorMessage().toStdString());
    waitForColour(true, "No live image from the recording stream.");
    expectSmoothPreview("recording");
    const auto stopped = capture.stop(true);
    if (stopped.failed())
        throw std::runtime_error(stopped.getErrorMessage().toStdString());
    waitForColour(false, "The idle camera did not restart after recording.");

    juce::String output;
    expect(runMediaTool({ "ffprobe", "-v", "error", "-show_entries", "stream=codec_name", "-of", "compact",
                          performanceCameraSource(captureFolder).getFullPathName() }, output)
        && output.contains("codec_name=h264"), "Using preview interrupted the recorded camera stream");

    const auto disconnectedCamera = captureFolder.getChildFile("Disconnected webcam").getFullPathName();
    preview->show(disconnectedCamera);
    waitForColour(false, "The camera fixture did not open before the disconnect test.");
    Recorder recorder;
    recorder.prepare(48000.0, 1, 2);
    Recorder::StartOptions options;
    options.video = VideoOptions { disconnectedCamera, VideoAudio::processed, preview };
    expect(recorder.start(captureFolder, options), "Could not start a take for the camera disconnect test");
    waitFor(recorder, Recorder::State::recording);
    expect(recorder.isCapturingVideo(), "The camera disconnect fixture never started recording");

    constexpr int blockSize = 480;
    juce::AudioBuffer<float> guitar(2, blockSize);
    const auto recordGuitarBlock = [&](float level)
    {
        for (int channel = 0; channel < guitar.getNumChannels(); ++channel)
        {
            guitar.clear(channel, 0, blockSize);
            guitar.setSample(channel, 0, level);
        }
        recorder.beginBlock(guitar);
        recorder.endBlock(guitar);
    };
    recordGuitarBlock(0.25f);
    const auto disconnectDeadline = std::chrono::steady_clock::now() + 5s;
    int blocks = 1;
    while (recorder.isCapturingVideo() && std::chrono::steady_clock::now() < disconnectDeadline)
    {
        std::this_thread::sleep_for(10ms);
        recordGuitarBlock(0.25f);
        ++blocks;
    }
    expect(!recorder.isCapturingVideo() && recorder.state() == Recorder::State::recording,
           "When the camera stream ended, the recorder did not switch to audio only");
    recordGuitarBlock(-0.5f);
    recorder.stop();
    waitFor(recorder, Recorder::State::saved);
    const auto take = recorder.latestTake();
    expect(take && take->frames == (blocks + 1) * blockSize && recorder.notice().contains("camera stopped")
        && !take->videoFile().exists() && hasPerformanceVideoTimeline(take->folder),
        "The recorder did not report the disconnect and preserve the incomplete take");
    const auto dry = openWave(take->dryFile()), processed = openWave(take->wetFile());
    expect(dry && processed && dry->lengthInSamples == take->frames && processed->lengthInSamples == take->frames,
           "The camera disconnect lost or shortened a guitar WAV");
    expect(dry->read(&guitar, 0, blockSize, blocks * blockSize, true, false)
        && std::abs(guitar.getSample(0, 0) + 0.5f) < 1e-6f,
        "The saved WAV did not include guitar recorded after the camera disconnected");
    expect(runMediaTool({ "ffprobe", "-v", "error", "-show_entries", "stream=codec_name", "-of", "compact",
                          performanceCameraSource(take->folder).getFullPathName() }, output)
        && output.contains("codec_name=h264"), "A camera disconnect discarded the footage captured before it");
    waitForColour(false, "The idle camera preview did not return after a disconnect.");

    preview->show({});
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (!runMediaTool({ "flock", "-n", cameraLock.getFullPathName(), "true" }, output))
    {
        expect(std::chrono::steady_clock::now() < deadline, "Turning preview off kept the camera open");
        std::this_thread::sleep_for(20ms);
    }
}
#endif

int performanceVideoExport(const juce::File& folder)
{
    const auto mac = parseFfmpegCameras(CameraBackend::avFoundation,
        "[AVFoundation indev @ 0x1] AVFoundation video devices:\n"
        "[AVFoundation indev @ 0x1] [0] Built-in Camera\n"
        "[AVFoundation indev @ 0x1] [1] Capture screen 0\n"
        "[AVFoundation indev @ 0x1] AVFoundation audio devices:\n"
        "[AVFoundation indev @ 0x1] [0] Microphone\n");
    expect(mac.size() == 1 && mac[0].name == "Built-in Camera" && mac[0].device == "0",
           "The AVFoundation camera list included a screen or an audio device");
    const auto windows = parseFfmpegCameras(CameraBackend::directShow,
        "[dshow @ 0x1] \"USB Camera\" (video)\n"
        "[dshow @ 0x1]   Alternative name \"@device_pnp_camera\"\n"
        "[dshow @ 0x1] \"USB Audio\" (audio)\n"
        "[dshow @ 0x1]   Alternative name \"@device_pnp_audio\"\n");
    expect(windows.size() == 1 && windows[0].name == "USB Camera" && windows[0].device == "@device_pnp_camera",
           "The DirectShow camera list lost the unique video device identifier");
    const auto winMic = parseFfmpegCameras(CameraBackend::directShow,
        "[dshow @ 0x1] \"Camera\" (video)\n[dshow @ 0x1] \"Camera Mic\" (audio)\n"
        "[dshow @ 0x1] Alternative name \"@device_cm_mic\"\n", true);
    const auto macMic = parseFfmpegCameras(CameraBackend::avFoundation,
        "[AVFoundation @ 0x1] AVFoundation video devices:\n[AVFoundation @ 0x1] [0] Camera\n"
        "[AVFoundation @ 0x1] AVFoundation audio devices:\n[AVFoundation @ 0x1] [1] Camera Mic\n", true);
    const auto alsaMic = parseAlsaCaptureDevices("01-00: Speakers : Speakers : playback 1\n02-03: Camera Mic : USB Audio : capture 1\n");
    expect(winMic.size() == 1 && winMic[0].device == "@device_cm_mic" && macMic.size() == 1 && macMic[0].device == "1"
        && alsaMic.size() == 1 && alsaMic[0].device == "plughw:2,3", "Camera microphone discovery lost or mixed up input devices");
    const auto macModes = parseFfmpegCameraModes(CameraBackend::avFoundation,
        "[avfoundation @ 0x1] Supported modes:\n[avfoundation @ 0x1] 1920x1080@[29.970030 60.000000]fps\n"
        "[avfoundation @ 0x1] 640x480@[1.000000 30.000000]fps\n");
    expect(macModes.size() == 2 && macModes[0].height == 1080 && macModes[0].fps == 30 && macModes[1].fps == 60,
           "AVFoundation camera modes lost the advertised resolution or rates");
    const auto winModes = parseFfmpegCameraModes(CameraBackend::directShow,
        "[dshow @ 0x1]   pixel_format=yuyv422 min s=1280x720 fps=24 max s=1280x720 fps=30\n"
        "[dshow @ 0x1]   vcodec=mjpeg min s=1280x720 fps=24 max s=1280x720 fps=30\n"
        "[dshow @ 0x1]   vcodec=mjpeg min s=320x240 fps=24 max s=3840x2160 fps=60\n");
    expect(winModes.size() == 2 && winModes[0].format == "mjpeg" && winModes[0].codec && winModes[1].fps == 30,
           "DirectShow did not prefer supported compressed modes or excluded fixed camera modes");
    expect(preferredCameraMode(macModes) == macModes[0], "Camera selection did not prefer 1080p at 30 FPS");
    expect(preferredCameraMode(winModes) == winModes[1], "Camera selection missed an advertised 720p at 30 FPS mode");
    expect(preferredCameraMode(std::span(winModes).first(1)) == CameraMode {},
           "Camera selection did not keep compatible mode when neither preferred format was available");
    juce::String output;
    if (!runMediaTool({ "ffmpeg", "-version" }, output) || !runMediaTool({ "ffprobe", "-version" }, output))
    {
        std::cout << "FFmpeg and ffprobe are required for the video export test.\n";
        return 77;
    }
    const auto camera = folder.getChildFile("Camera fixture.mkv");
    const auto audio = folder.getChildFile("Practice mix fixture.wav");
    const auto video = folder.getChildFile("Performance.mp4");
    const auto raw = folder.getChildFile("Decoded frames.rgb");
    // Red is count-in, lime is the first interval, blue is paused, yellow is resumed.
    const auto fixture = "color=red:s=32x32:r=30:d=0.5[a];color=lime:s=32x32:r=30:d=0.5[b];"
                         "color=blue:s=32x32:r=30:d=0.5[c];color=yellow:s=32x32:r=30:d=0.5[d];"
                         "[a][b][c][d]concat=n=4:v=1:a=0,setpts=PTS+0.2/TB";
    if (!runMediaTool({ "ffmpeg", "-v", "error", "-copyts", "-f", "lavfi", "-i", fixture, "-c:v", "libx264", "-threads", "1",
                        "-fps_mode", "vfr", "-avoid_negative_ts", "disabled", camera.getFullPathName() }, output)
        || !runMediaTool({ "ffmpeg", "-v", "error", "-f", "lavfi", "-i", "sine=f=800:r=48000:d=1", "-c:a", "pcm_s24le",
                           audio.getFullPathName() }, output))
        throw std::runtime_error("Could not create video test media. " + output.toStdString());

    constexpr std::int64_t clockOrigin = 15000000;
    // The two camera spans each last 0.5 seconds. Their audio sample ranges deliberately differ.
    constexpr std::array segments { VideoSpan { clockOrigin + 700000, clockOrigin + 1200000, 0, 28800 },
                                    VideoSpan { clockOrigin + 1700000, clockOrigin + 2200000, 28800, 19200 } };
    const auto cameraMic = folder.getChildFile("Raw camera microphone.mkv");
    const auto micStem = folder.getChildFile("Camera Mic Test.wav");
    expect(runMediaTool({ "ffmpeg", "-v", "error", "-f", "lavfi", "-i",
        "aevalsrc='if(between(t,0.7,1.2),0.23,if(between(t,1.7,2.2),-0.31,0.8))':s=48000:d=2.4",
        "-c:a", "pcm_s24le", cameraMic.getFullPathName() }, output), "Could not create the camera microphone fixture");
    const auto microphone = exportCameraMicrophone(cameraMic, micStem, segments, clockOrigin, 48000, 48000, 24);
    if (microphone.failed())
        throw std::runtime_error(microphone.getErrorMessage().toStdString());
    const auto micReader = openWave(micStem);
    juce::AudioBuffer<float> micSamples(1, 48000);
    expect(micReader && micReader->lengthInSamples == 48000 && micReader->sampleRate == 48000.0
        && micReader->read(&micSamples, 0, 48000, 0, true, false)
        && std::abs(micSamples.getSample(0, 14000) - 0.23f) < 0.01f
        && std::abs(micSamples.getSample(0, 38000) + 0.31f) < 0.01f,
        "Camera microphone extraction lost alignment or kept audio from a paused interval");
    expect(!exportCameraMicrophone(cameraMic, micStem, segments, clockOrigin, 48000, 48000, 24).wasOk(),
           "Camera microphone extraction overwrote a published stem");
    const Recorder::Take micTake { folder.getChildFile("Recover camera microphone"), 48000, 48000 };
    expect(micTake.folder.createDirectory().wasOk() && cameraMic.copyFileTo(performanceCameraSource(micTake.folder))
        && audio.copyFileTo(micTake.dryFile()) && audio.copyFileTo(micTake.wetFile())
        && writePerformanceVideoTimeline(micTake.folder, VideoAudio::processed, segments, clockOrigin, 48000, 48000,
                                         30, VideoLayout::original, 24).wasOk(), "Could not create a camera microphone recovery take");
    const auto missingMic = scanSavedTakes(folder);
    expect(std::any_of(missingMic.begin(), missingMic.end(), [&](const Recorder::Take& item)
        { return item.folder == micTake.folder && item.canRecoverCameraMicrophone; }), "A missing camera microphone stem was not recoverable");
    Recorder micRecovery;
    expect(micRecovery.retryCameraMicrophone(micTake), "Could not retry camera microphone recovery");
    waitFor(micRecovery, Recorder::State::saved);
    const auto recoveredMic = openWave(micTake.cameraMicrophoneFile());
    expect(recoveredMic && recoveredMic->lengthInSamples == micTake.frames && !micRecovery.retryCameraMicrophone(micTake),
           "Camera microphone recovery failed to publish the original stem safely");
    float progress = 0.0f;
    const auto result = exportPerformanceVideo(camera, audio, video, segments, clockOrigin, 48000, 48000,
        { {}, [&](float amount) { progress = amount; } });
    if (result.failed())
        throw std::runtime_error(result.getErrorMessage().toStdString());
    expect(progress == 1.0f, "Video export did not report completion");
    if (!runMediaTool({ "ffprobe", "-v", "error", "-show_entries", "stream=codec_name,start_time,duration",
                          "-of", "compact", video.getFullPathName() }, output)
        || !output.contains("codec_name=h264|start_time=0.000000|duration=1.000000")
        || !output.contains("codec_name=aac|start_time=0.000000|duration=1.000000"))
        throw std::runtime_error("The MP4 streams were not aligned. " + output.toStdString());
    expect(runMediaTool({ "ffmpeg", "-v", "error", "-i", video.getFullPathName(), "-vf", "scale=2:2",
                          "-c:v", "rawvideo", "-threads", "1", "-f", "rawvideo", "-pix_fmt", "rgb24",
                          raw.getFullPathName() }, output), "Could not decode the saved performance video");
    juce::MemoryBlock pixels;
    expect(raw.loadFileAsData(pixels) && pixels.getSize() == 30 * 12, "The saved video did not contain 30 frames");
    for (unsigned frame = 0; frame < 30; ++frame)
    {
        const auto* rgb = static_cast<const unsigned char*>(pixels.getData()) + frame * 12;
        expect(rgb[1] > 220 && rgb[2] < 35 && (frame < 18 ? rgb[0] < 35 : rgb[0] > 220),
               "The video kept count-in or paused frames, or misaligned the resume point");
    }
    const auto canceledOutput = folder.getChildFile("Canceled after launch.mp4");
    bool cancelEncoder = false;
    const auto canceledResult = exportPerformanceVideo(camera, audio, canceledOutput, segments, clockOrigin, 48000, 48000,
        { [&] { return cancelEncoder; }, [&](float) { cancelEncoder = true; } });
    expect(canceledResult.failed() && canceledResult.getErrorMessage().contains("canceled") && !canceledOutput.exists(),
           "Canceling an active encoder published an incomplete MP4");
    const auto empty = folder.getChildFile("Empty.mp4");
    constexpr std::array outsideMedia { VideoSpan { clockOrigin + 4000000, clockOrigin + 5000000, 0, 48000 } };
    expect(exportPerformanceVideo(camera, audio, empty, outsideMedia, clockOrigin, 48000, 48000).failed()
        && !empty.exists(), "Export reported an audio-only MP4 as a saved video");

    const auto shortVideo = folder.getChildFile("Incomplete.mp4");
    constexpr std::array shortCoverage { VideoSpan { clockOrigin + 700000, clockOrigin + 3400000, 0, 48000 } };
    const auto shortResult = exportPerformanceVideo(camera, audio, shortVideo, shortCoverage, clockOrigin, 48000, 48000);
    expect(shortResult.failed() && shortResult.getErrorMessage().contains("ended before") && !shortVideo.exists(),
           "Export published video that ended substantially before the audio");

    const Recorder::Take take { folder.getChildFile("Recovered Take"), 48000, 48000, true };
    expect(take.folder.createDirectory().wasOk() && camera.copyFileTo(performanceCameraSource(take.folder))
        && audio.copyFileTo(take.dryFile()) && audio.copyFileTo(take.wetFile()) && audio.copyFileTo(take.practiceMixFile()),
        "Could not create a camera recovery take");
    expect(writePerformanceVideoTimeline(take.folder, VideoAudio::practiceMix, segments, clockOrigin, 48000, 48000,
                                         24, VideoLayout::portrait).wasOk()
        && hasPerformanceVideoTimeline(take.folder), "Could not save recovery timing");

    Recorder retry;
    expect(retry.retryVideoExport(take), "Could not start a video retry without an active audio device");
    retry.cancelVideoExport();
    waitFor(retry, Recorder::State::saved);
    expect(retry.notice().contains("canceled") && !take.videoFile().exists()
        && hasPerformanceVideoTimeline(take.folder) && take.practiceMixFile().existsAsFile(),
        "Canceling export did not leave a recoverable take");
    expect(retry.retryVideoExport(take), "Could not retry after canceling video export");
    waitFor(retry, Recorder::State::saved);
    expect(take.videoFile().existsAsFile() && hasPerformanceVideoTimeline(take.folder) && retry.videoExportProgress() == 1.0f
        && !retry.retryVideoExport(take), "Retry did not publish the MP4 or preserve the original take");
    expect(runMediaTool({ "ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height,r_frame_rate",
                          "-of", "compact", take.videoFile().getFullPathName() }, output)
           && output.contains("width=18|height=32") && output.contains("r_frame_rate=24/1"),
           "Retry did not preserve the recorded frame rate and framing");
    const auto thumbnails = makeTakeThumbnails(take.videoFile(), take.seconds());
    expect(thumbnails.size() == 6 && std::all_of(thumbnails.begin(), thumbnails.end(), [](const auto& image)
        { return image.isValid(); }), "Could not create the take's timeline picture frames");
    const auto previewWindow = decodeTakePreviewSecond(take.videoFile(), 0);
    expect(previewWindow.isValid() && previewWindow.getWidth() == takePreviewWidth * 4
        && previewWindow.getHeight() == takePreviewHeight * 3, "Saved video review did not decode the requested time window");

    const auto portrait = folder.getChildFile("Portrait.mp4");
    VideoDelivery reopened { .layout = VideoLayout::landscape };
    expect(readVideoDeliverySettings(take.folder, reopened).wasOk() && reopened.layout == VideoLayout::landscape,
           "A take without delivery settings should use the dialog defaults");
    const VideoDelivery delivery { .layout = VideoLayout::portrait, .resolution = 720, .frameRate = 24,
        .quality = 28, .sampleRate = 44100, .audioBitrate = 128 };
    expect(retry.deliverVideo(take, portrait, delivery), "Could not start a portrait video delivery");
    waitFor(retry, Recorder::State::saved);
    expect(runMediaTool({ "ffprobe", "-v", "error", "-show_entries", "stream=width,height,r_frame_rate,sample_rate",
                          "-of", "compact", portrait.getFullPathName() }, output)
        && output.contains("width=720|height=1280") && output.contains("r_frame_rate=24/1") && output.contains("sample_rate=44100"),
        "Portrait delivery did not honor the selected video and audio settings");
    expect(readVideoDeliverySettings(take.folder, reopened).wasOk() && reopened.layout == delivery.layout
        && reopened.resolution == delivery.resolution && reopened.frameRate == delivery.frameRate
        && reopened.quality == delivery.quality && reopened.sampleRate == delivery.sampleRate
        && reopened.audioBitrate == delivery.audioBitrate,
        "The take did not reopen with the successful delivery settings");
    const auto settingsFile = take.folder.getChildFile("Video Export.json");
    const auto savedSettings = settingsFile.loadFileAsString();
    const auto canceledVideo = folder.getChildFile("Canceled delivery.mp4");
    expect(retry.deliverVideo(take, canceledVideo, { .layout = VideoLayout::square }), "Could not start a cancelable delivery");
    retry.cancelVideoExport();
    waitFor(retry, Recorder::State::saved);
    expect(!canceledVideo.exists() && settingsFile.loadFileAsString() == savedSettings,
           "Canceling a delivery should preserve the last successful settings");
    expect(!retry.deliverVideo(take, portrait, delivery), "Video delivery would overwrite an existing export");
    const auto trimmedVideo = folder.getChildFile("Trimmed with offset.mp4");
    const VideoDelivery adjusted { .edit = TakeEdit { 4800, 38400, 0, 0, 0.0f, 100 } };
    expect(retry.deliverVideo(take, trimmedVideo, adjusted), "Could not start a trimmed video delivery");
    waitFor(retry, Recorder::State::saved);
    expect(runMediaTool({ "ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "default=nw=1:nk=1",
                          trimmedVideo.getFullPathName() }, output) && std::abs(output.getDoubleValue() - 0.7) <= 0.04,
        "The video with manual adjustment did not preserve the trimmed duration");
    expect(settingsFile.loadFileAsString() == savedSettings, "An original-quality export replaced the custom delivery settings");
    const auto invalid = folder.getChildFile("Invalid video.mp4");
    expect(exportVideoDelivery(take.videoFile(), invalid, 48000, 48000, { .layout = VideoLayout::square, .frameRate = 25 }).failed()
        && !invalid.exists(), "Invalid video settings created an output");
    expect(settingsFile.replaceWithText(R"({"version":2})"), "Could not write unsupported delivery metadata");
    VideoDelivery defaults { .layout = VideoLayout::landscape };
    expect(readVideoDeliverySettings(take.folder, defaults).failed() && defaults.layout == VideoLayout::landscape
        && defaults.frameRate == 30, "Unsupported delivery settings should leave the dialog defaults intact");

    if (runMediaTool({ "ffmpeg", "-encoders" }, output) && output.contains("libmp3lame"))
    {
        const auto mp3 = exportTake(take, folder, { TakeStems::both, TakeExportFormat::mp3 });
        expect(mp3.status.wasOk()
            && runMediaTool({ "ffprobe", "-v", "error", "-show_entries", "stream=codec_name", "-of", "compact",
                              mp3.folder.getChildFile("Processed - Export.mp3").getFullPathName() }, output)
            && output.contains("codec_name=mp3"), "MP3 export did not write a playable stem");
    }

    const auto reamped = folder.getChildFile("Reamped.wav");
    const auto reampedVideo = take.folder.getChildFile("Performance - Reamped.mp4");
    const auto reampTone = "sine=f=440:r=48000:d=" + juce::String(1 + reampTailSeconds);
    expect(runMediaTool({ "ffmpeg", "-v", "error", "-f", "lavfi", "-i", reampTone,
                          "-ac", "2", "-c:a", "pcm_s24le", reamped.getFullPathName() }, output),
           "Could not create a reamp fixture with the render tail");
    expect(retry.exportReampedVideo(take, reamped), "Could not start a reamped video export");
    waitFor(retry, Recorder::State::saved);
    if (!reampedVideo.existsAsFile() || !take.videoFile().existsAsFile() || !reamped.existsAsFile())
        throw std::runtime_error("Reamping the video did not preserve the originals and save a new MP4. "
                                 + retry.notice().toStdString());

    const auto pictureHashes = [](const juce::File& media, juce::String& hashes)
    {
        return runMediaTool({ "ffprobe", "-v", "error", "-select_streams", "v:0", "-show_packets", "-show_data_hash", "sha256",
                              "-show_entries", "packet=data_hash", "-of", "compact", media.getFullPathName() }, hashes);
    };
    juce::String originalPicture, newPicture;
    expect(pictureHashes(take.videoFile(), originalPicture) && pictureHashes(reampedVideo, newPicture)
        && originalPicture.contains("SHA256:") && originalPicture == newPicture, "Replacing the audio changed the video packets");
    expect(runMediaTool({ "ffprobe", "-v", "error", "-select_streams", "a:0", "-show_entries", "stream=channels,start_time,duration",
                          "-of", "compact", reampedVideo.getFullPathName() }, output)
        && output.contains("channels=2|start_time=0.000000|duration=1.000000"),
        "The reamped soundtrack did not match the video duration or stereo channels");
    expect(retry.exportReampedVideo(take, reamped), "A second reamped video export was rejected");
    waitFor(retry, Recorder::State::saved);
    expect(reampedVideo.existsAsFile() && take.folder.getChildFile("Performance - Reamped(2).mp4").existsAsFile(),
           "A repeated reamped video export overwrote the earlier version");
    expect(audio.copyFileTo(take.backingFile()) && retry.exportReampedVideo(take, reamped, -6.0f),
           "Could not start a video export with independent backing");
    waitFor(retry, Recorder::State::saved);
    const auto mixedVideo = take.folder.getChildFile("Performance - Reamped Mix.mp4");
    if (!mixedVideo.existsAsFile())
        throw std::runtime_error("Reamped video mix failed. " + retry.notice().toStdString());
    expect(pictureHashes(mixedVideo, newPicture) && originalPicture == newPicture,
           "Adding backing to the reamp changed the original picture");
    const auto mixWave = folder.getChildFile("Rendered Soundtrack.wav");
    expect(runMediaTool({ "ffmpeg", "-v", "error", "-i", mixedVideo.getFullPathName(), "-map", "0:a:0", mixWave.getFullPathName() }, output),
           "Could not decode the reamped soundtrack mix");
    auto mixed = openWave(mixWave);
    constexpr int checkFrames = 24000;
    juce::AudioBuffer<float> waveform(1, checkFrames);
    expect(mixed && mixed->read(&waveform, 0, checkFrames, 12000, true, false), "Could not inspect the reamped soundtrack mix");
    const auto amplitudeAt = [&](double hz)
    {
        double sine = 0.0, cosine = 0.0;
        const auto coefficient = 2.0 * std::numbers::pi * hz / 48000.0;
        for (int i = 0; i < checkFrames; ++i)
        {
            const auto sample = waveform.getSample(0, i);
            sine += sample * std::sin(i * coefficient);
            cosine += sample * std::cos(i * coefficient);
        }
        return 2.0 * std::hypot(sine, cosine) / checkFrames;
    };
    expect(amplitudeAt(440.0) > 0.05 && amplitudeAt(800.0) > 0.02, "The reamped soundtrack did not contain both source stems");
    expect(runMediaTool({ "ffmpeg", "-v", "error", "-f", "lavfi", "-i", "sine=f=1200:r=48000:d=1", "-c:a", "pcm_s24le",
                          take.cameraMicrophoneFile().getFullPathName() }, output)
        && retry.exportReampedVideo(take, reamped, -6.0f, {}, -6.0f), "Could not include the camera microphone in a reamped video");
    waitFor(retry, Recorder::State::saved);
    const auto micVideo = take.folder.getChildFile("Performance - Reamped Mix(2).mp4");
    const auto micMix = folder.getChildFile("Soundtrack with Camera Mic.wav");
    expect(pictureHashes(micVideo, newPicture) && originalPicture == newPicture
        && runMediaTool({ "ffmpeg", "-v", "error", "-i", micVideo.getFullPathName(), "-map", "0:a:0", micMix.getFullPathName() }, output),
        "Mixing camera microphone audio changed the original video packets or failed to save the soundtrack");
    mixed = openWave(micMix);
    expect(mixed && mixed->read(&waveform, 0, checkFrames, 12000, true, false)
        && amplitudeAt(440.0) > 0.05 && amplitudeAt(800.0) > 0.02 && amplitudeAt(1200.0) > 0.02,
        "The reamped video mix did not include all three audio stems");
    const auto referenceGuitar = amplitudeAt(440.0);
    const auto referenceBacking = amplitudeAt(800.0);
    TakeEdit reampEdit { 6000, 39600, 4800, 4800, -6.0f, 125 };
    reampEdit.trackGains[static_cast<std::size_t>(TakeTrack::processed)] = -6.0f;
    expect(saveTakeEdit(take, reampEdit).wasOk() && retry.exportReampedVideo(take, reamped, -6.0f),
           "Could not start a reamped export with saved timeline edits");
    waitFor(retry, Recorder::State::saved);
    const auto editedReamp = take.folder.getChildFile("Performance - Reamped Mix(3).mp4");
    const auto editedAudio = folder.getChildFile("Edited soundtrack.wav");
    expect(runMediaTool({ "ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "default=nw=1:nk=1",
                          editedReamp.getFullPathName() }, output) && std::abs(output.getDoubleValue() - 0.7) <= 0.045
        && runMediaTool({ "ffmpeg", "-v", "error", "-i", editedReamp.getFullPathName(), "-map", "0:a:0",
                          editedAudio.getFullPathName() }, output), "The reamped export did not preserve the edit duration");
    mixed = openWave(editedAudio);
    expect(mixed && mixed->read(&waveform, 0, checkFrames, 4800, true, false)
        && std::abs(amplitudeAt(440.0) / referenceGuitar - 0.25) < 0.08
        && std::abs(amplitudeAt(800.0) / referenceBacking - 0.50) < 0.12,
        "The reamped export did not preserve the common and per-track gains");
    const auto midRms = waveform.getRMSLevel(0, 0, checkFrames);
    expect(mixed->read(&waveform, 0, 480, 0, true, false) && waveform.getRMSLevel(0, 0, 480) < 0.18f * midRms
        && mixed->read(&waveform, 0, 480, 33120, true, false) && waveform.getRMSLevel(0, 0, 480) < 0.18f * midRms,
        "The reamped export did not preserve the timeline fades");
    const auto firstYellow = [&](const juce::File& media, const char* name)
    {
        const auto decoded = folder.getChildFile(name);
        juce::MemoryBlock rgb;
        expect(runMediaTool({ "ffmpeg", "-v", "error", "-i", media.getFullPathName(), "-vf", "scale=2:2", "-an",
                              "-c:v", "rawvideo", "-threads", "1", "-f", "rawvideo", "-pix_fmt", "rgb24",
                              decoded.getFullPathName() }, output) && decoded.loadFileAsData(rgb),
               "Could not inspect the edited reamp's video offset");
        const auto* data = static_cast<const unsigned char*>(rgb.getData());
        for (std::size_t frame = 0; frame < rgb.getSize() / 12; ++frame)
            if (data[frame * 12] > 220 && data[frame * 12 + 1] > 220)
                return static_cast<int>(frame);
        return -1;
    };
    // At 24 fps the positive offset and the start trim each span exactly three frames.
    const auto originalYellow = firstYellow(take.videoFile(), "Original colors.rgb");
    const auto editedYellow = firstYellow(editedReamp, "Edited colors.rgb");
    expect(originalYellow >= 0 && editedYellow >= 0 && std::abs(originalYellow - editedYellow) <= 1,
           "The reamped export did not preserve the saved video offset");
   #if JUCE_LINUX
    cameraPreviewHandoff(folder);
   #endif
    std::cout << "Performance video export and preview passed.\n";
    return 0;
}
int longPerformanceVideoExport(const juce::File& folder)
{
    juce::String output;
    if (!runMediaTool({ "ffmpeg", "-version" }, output) || !runMediaTool({ "ffprobe", "-version" }, output))
        return 77;
    constexpr int rate = 8000, fps = 30, duration = 1800;
    constexpr std::int64_t origin = 18000000;
    constexpr std::array spans { VideoSpan { origin + 200000, origin + 900320000, 0, rate * 900 },
                                 VideoSpan { origin + 905000000, origin + 1805360000, rate * 900, rate * 900 } };
    const auto camera = folder.getChildFile("Extended camera.mkv");
    const auto audio = folder.getChildFile("Extended audio.wav");
    const auto video = folder.getChildFile("Extended performance.mp4");
    const auto videoSource = "color=black:s=16x16:r=30:d=1805.4,"
        "drawbox=color=white:t=fill:enable='between(t,1.2,1.3)+between(t,1804.36,1804.46)'";
    const auto audioSource = "aevalsrc='if(between(t,1.2,1.29)+between(t,1799.2,1799.29),0.65*sin(2*PI*800*t),0)':s=8000:d=1800";
    expect(runMediaTool({ "ffmpeg", "-v", "error", "-f", "lavfi", "-i", videoSource, "-c:v", "libx264",
                          "-preset", "ultrafast", "-threads", "1", camera.getFullPathName() }, output)
        && runMediaTool({ "ffmpeg", "-v", "error", "-f", "lavfi", "-i", audioSource, "-c:a", "pcm_s16le",
                          audio.getFullPathName() }, output), "Could not create the 30-minute timing fixture");
    const auto encoded = exportPerformanceVideo(camera, audio, video, spans, origin, rate, rate * duration,
                                                {}, fps, VideoLayout::original, rate / 5);
    if (encoded.failed())
        throw std::runtime_error(encoded.getErrorMessage().toStdString());
    expect(runMediaTool({ "ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=nb_frames",
                          "-of", "default=nw=1:nk=1", video.getFullPathName() }, output)
        && output.trim().getIntValue() == fps * duration, "The long take lost video frames");
    const auto measure = [&](const juce::String& start, const juce::String& suffix)
    {
        const auto gray = folder.getChildFile("Frames " + suffix + ".gray");
        const auto pcm = folder.getChildFile("Audio " + suffix + ".pcm");
        expect(runMediaTool({ "ffmpeg", "-v", "error", "-ss", start, "-i", video.getFullPathName(), "-t", "1",
                              "-map", "0:v:0", "-vf", "scale=2:2,format=gray", "-threads", "1", "-f", "rawvideo",
                              gray.getFullPathName() }, output)
            && runMediaTool({ "ffmpeg", "-v", "error", "-ss", start, "-i", video.getFullPathName(), "-t", "1",
                              "-map", "0:a:0", "-ac", "1", "-ar", "8000", "-f", "s16le", pcm.getFullPathName() }, output),
               "Could not decode a timing measurement window");
        juce::MemoryBlock pixels, samples;
        expect(gray.loadFileAsData(pixels) && pcm.loadFileAsData(samples), "Could not read the timing measurement");
        const auto* image = static_cast<const std::uint8_t*>(pixels.getData());
        const auto* signal = static_cast<const std::uint8_t*>(samples.getData());
        std::size_t flash = 0, click = 0;
        while (flash < pixels.getSize() / 4 && image[flash * 4] < 175)
            ++flash;
        while (click < samples.getSize() / 2)
        {
            const auto value = static_cast<std::int16_t>(juce::ByteOrder::littleEndianShort(signal + click * 2));
            if (std::abs(static_cast<int>(value)) >= 6000)
                break;
            ++click;
        }
        expect(flash < pixels.getSize() / 4 && click < samples.getSize() / 2, "A flash or audio transient was lost");
        return 1000.0 * (static_cast<double>(flash) / fps - static_cast<double>(click) / rate);
    };
    const auto startOffset = measure("0.5", "start"), endOffset = measure("1798.5", "end");
    std::cout << "30-minute generated-media offsets: start " << startOffset << " ms, end " << endOffset
              << " ms, drift " << endOffset - startOffset << " ms.\n";
    expect(std::abs(startOffset) < 50.0 && std::abs(endOffset) < 50.0 && std::abs(endOffset - startOffset) < 34.0,
           "The 30-minute generated take exceeded one frame of drift or 50 ms of offset");

    const auto checkPreview = [&](int second, bool hasFlash)
    {
        const auto preview = decodeTakePreviewSecond(video, second);
        expect(preview.isValid() && preview.getWidth() == takePreviewWidth * 4 && preview.getHeight() == takePreviewHeight * 3,
               "The saved video preview could not decode a position in the long take");
        int firstFlash = takePreviewFps;
        for (int frame = 0; frame < takePreviewFps; ++frame)
        {
            const auto x = (frame % 4) * takePreviewWidth + takePreviewWidth / 2;
            const auto y = (frame / 4) * takePreviewHeight + takePreviewHeight / 2;
            if (preview.getPixelAt(x, y).getRed() > 175)
                firstFlash = std::min(firstFlash, frame);
        }
        expect(hasFlash ? firstFlash < 3 : firstFlash == takePreviewFps, "The long take preview decoded a different time window");
    };
    checkPreview(1, true);
    checkPreview(duration - 1, true);
    checkPreview(duration / 2, false);
    checkPreview(1, true);
    std::cout << "Long take preview passed forward and backward seeks.\n";
    return 0;
}

void lowStorageRecording(const juce::File& folder)
{
    constexpr juce::int64 mib = 1024 * 1024;
    expect(folder.getVolumeTotalSize() == 24 * mib && folder.getBytesFreeOnVolume() >= 23 * mib,
           "Set TMPDIR to a fresh, isolated 24 MiB volume for this test");

    Recorder recorder;
    recorder.prepare(48000.0, 1, 2);
    juce::AudioBuffer<float> block(2, 4096);
    block.clear();
    block.setSample(0, 0, 0.5f);
    const auto startAndCapture = [&]
    {
        expect(recorder.start(folder), "Could not start a take on the isolated volume");
        waitFor(recorder, Recorder::State::recording);
        recorder.beginBlock(block);
        recorder.endBlock(block);
    };
    startAndCapture();

    const auto filler = folder.getChildFile("Storage fixture.bin");
    {
        auto output = filler.createOutputStream();
        expect(output != nullptr, "Could not create a storage fixture on the isolated volume");
        const std::array<char, 64 * 1024> zeros {};
        for (int index = 0; index < 192; ++index)
            expect(output->write(zeros.data(), zeros.size()), "Could not use space on the isolated volume");
        output->flush();
        expect(output->getStatus().wasOk(), "Could not flush the storage fixture");
    }
    const auto freeBytes = folder.getBytesFreeOnVolume();
    expect(freeBytes > 0 && freeBytes < 16 * mib, "The test did not cross the recording storage reserve");
    waitFor(recorder, Recorder::State::saved);
    const auto take = recorder.latestTake();
    expect(take && recorder.notice().contains("storage was low"), "Recorder did not report the low-storage stop");
    const auto dry = openWave(take->dryFile()), processed = openWave(take->wetFile());
    expect(dry && processed && dry->lengthInSamples == block.getNumSamples() && processed->lengthInSamples == block.getNumSamples(),
           "The low-storage stop did not preserve the captured guitar WAVs");

    expect(recorder.start(folder), "Could not request a take below the storage reserve");
    waitFor(recorder, Recorder::State::failed);
    expect(recorder.notice().contains("Free at least 16 MiB")
        && folder.getNumberOfChildFiles(juce::File::findDirectories) == 1,
        "Recorder opened a new take below the storage reserve");
    expect(filler.deleteFile(), "Could not release the test's storage fixture");
    startAndCapture();
    recorder.stop();
    waitFor(recorder, Recorder::State::saved);
    expect(scanSavedTakes(folder).size() == 2, "Recorder could not save another take after freeing storage");
    std::cout << "Low-storage recording stop, start refusal, and recovery passed.\n";
}
} // namespace

void runPracticeTests(const juce::File& folder, const juce::File& mp3);
void runLiveTailReampTests(const juce::File& folder);
void runTunerTests(const juce::File& backing);
void runLooperTests(const juce::File& folder);
void runSpectrumTests();
void runOscilloscopeTests();
void runGearBrowserTests();
void runAudioDeviceRecoveryTests();
void runInputNoiseMeasurementTests();
void runPresetFavoritesTests(const juce::File& folder);
void runUserPresetsTests(const juce::File& folder);
void runPresetMetadataTests(const juce::File& folder);
void runRecentPresetsTests(const juce::File& folder);
void runSetlistTests(const juce::File& folder);
void runLiveNavigationMidiTests();
void runLiveScenesTests(const juce::File& folder);
void runMelodicLeadTests(const juce::File& folder, const juce::File& reference);
void runArtistLeadPresetTests(const cyfrin::Wave& dry, const juce::File& bundledSweetChild);
void runNoiseControlRecallTests(const juce::File& folder);
void runCabinetRoomRecallTests(const juce::File& folder);
void runCabinetMicPositionTests(const juce::File& folder);
void runNamA2SizeRecallTests(const juce::File& folder, const juce::File& capture);
void runStudioToneCalibrationTests(const cyfrin::Wave& dry);
void runStudioToneRankingTests(const cyfrin::Wave& dry);
void runNamSavedComparisonTests(const juce::File& folder);

/** @brief Run the requested desktop feature suite in a disposable directory. */
int main(int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI juce;
    struct TemporaryDirectory
    {
        juce::File path = juce::File::getSpecialLocation(juce::File::tempDirectory)
                              .getChildFile("cyfrin-recorder-tests-" + juce::Uuid().toString());
        ~TemporaryDirectory() { path.deleteRecursively(); }
    } folder;
    try
    {
        expect(folder.path.createDirectory().wasOk(), "Could not create the test directory");
        const auto mode = argc > 1 ? std::string_view(argv[1]) : std::string_view {};
        if (mode == "--video")
            return performanceVideoExport(folder.path);
        if (mode == "--long-video")
            return longPerformanceVideoExport(folder.path);
        if (mode == "--low-storage")
        {
            lowStorageRecording(folder.path);
            return 0;
        }
        if (mode == "--practice")
        {
            expect(argc == 3, "Provide the absolute path to the Practice MP3 fixture");
            runPracticeTests(folder.path, juce::File(argv[2]));
            std::cout << "Practice tests passed.\n";
        }
        else if (mode == "--tuner")
        {
            expect(argc == 3, "Provide the absolute path to the tuner backing fixture");
            runTunerTests(juce::File(argv[2]));
            std::cout << "Tuner tests passed.\n";
        }
        else if (mode == "--looper")
        {
            runLooperTests(folder.path);
            std::cout << "Looper tests passed.\n";
        }
        else if (mode == "--spectrum")
        {
            runSpectrumTests();
            std::cout << "Spectrum tests passed.\n";
        }
        else if (mode == "--studio-tone-calibration")
        {
            expect(argc == 3, "Provide the dry guitar WAV");
            runStudioToneCalibrationTests(cyfrin::readToneReferenceWave(argv[2]));
            std::cout << "Studio tone calibration tests passed.\n";
        }
        else if (mode == "--studio-tone-ranking")
        {
            expect(argc == 3, "Provide the dry guitar WAV");
            runStudioToneRankingTests(cyfrin::readToneReferenceWave(argv[2]));
            std::cout << "Studio tone ranking tests passed.\n";
        }
        else if (mode == "--nam-saved-comparison")
        {
            runNamSavedComparisonTests(folder.path);
            std::cout << "Saved NAM comparison tests passed.\n";
        }
        else if (mode == "--oscilloscope")
        {
            runOscilloscopeTests();
            std::cout << "Oscilloscope tests passed.\n";
        }
        else if (mode == "--gear-browser")
        {
            runGearBrowserTests();
            std::cout << "Gear browser tests passed.\n";
        }
        else if (mode == "--audio-device-recovery")
        {
            runAudioDeviceRecoveryTests();
            std::cout << "Audio device recovery tests passed.\n";
        }
        else if (mode == "--input-noise-measurement")
        {
            runInputNoiseMeasurementTests();
            std::cout << "Input noise measurement tests passed.\n";
        }
        else if (mode == "--preset-favorites")
        {
            runPresetFavoritesTests(folder.path);
            std::cout << "Preset favorites tests passed.\n";
        }
        else if (mode == "--user-presets")
        {
            runUserPresetsTests(folder.path);
            runPresetMetadataTests(folder.path);
            std::cout << "User preset tests passed.\n";
        }
        else if (mode == "--recent-presets")
        {
            runRecentPresetsTests(folder.path);
            std::cout << "Recent preset tests passed.\n";
        }
        else if (mode == "--setlists")
        {
            runSetlistTests(folder.path);
            runLiveNavigationMidiTests();
            std::cout << "Setlist tests passed.\n";
        }
        else if (mode == "--live-scenes")
        {
            runLiveScenesTests(folder.path);
            std::cout << "Live scene tests passed.\n";
        }
        else if (mode == "--melodic-lead" && argc == 3)
        {
            runMelodicLeadTests(folder.path, juce::File(juce::String::fromUTF8(argv[2])));
            std::cout << "Melodic Lead tests passed.\n";
        }
        else if (mode == "--noise-control-recall")
            runNoiseControlRecallTests(folder.path);
        else if (mode == "--cabinet-room")
            runCabinetRoomRecallTests(folder.path);
        else if (mode == "--cabinet-mic-position")
            runCabinetMicPositionTests(folder.path);
        else if (mode == "--nam-a2-size" && argc == 3)
            runNamA2SizeRecallTests(folder.path, juce::File(juce::String::fromUTF8(argv[2])));
        else if (mode == "--artist-lead-presets")
        {
            expect(argc == 4, "Provide the dry guitar WAV and bundled Sweet Child preset");
            runArtistLeadPresetTests(cyfrin::readToneReferenceWave(argv[2]), juce::File(juce::String::fromUTF8(argv[3])));
            std::cout << "Artist lead preset tests passed.\n";
        }
        else
        {
            recordingWaveformCompaction();
            processorCapture(folder.path);
            savedTakeLibrary(folder.path);
            configurableTakeExport(folder.path);
            captureBitDepths(folder.path);
            captureIndependentMicrophone(folder.path);
            offlineReamp(folder.path);
            runLiveTailReampTests(folder.path);
            checkpointWhileRecording(folder.path);
            interruptedCapture(folder.path);
            countInCaptureOffset(folder.path);
            practiceMixDeviceStop(folder.path);
            cameraFailureKeepsAudio(folder.path);
            std::cout << "Recorder tests passed.\n";
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
