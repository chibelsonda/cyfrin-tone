#include "apps/plugin/Processor.h"
#include "core/serialization/Wave.h"
#include "features/practice/PracticeSession.h"
#include "features/recorder/Recorder.h"
#include "features/recorder/TakeExport.h"
#include "features/recorder/TakeLibrary.h"
#include "features/recorder/TakeReamp.h"
#include "infrastructure/devices/AudioFilePlayer.h"

#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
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

void waitFor(const Recorder& recorder, Recorder::State state)
{
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (recorder.state() != state && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(2ms);
    if (recorder.state() != state)
        throw std::runtime_error("Recording transport timed out. " + recorder.notice().toStdString());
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

void recordingWaveformCompaction()
{
    RecordingWaveform waveform;
    constexpr int rate = 8000, framesPerBin = rate / 100, offset = 3;
    constexpr auto count = static_cast<int>(RecordingWaveform::capacity) * framesPerBin + 2 * framesPerBin + 3;
    juce::AudioBuffer<float> buffer(4, offset + count);
    buffer.clear();
    buffer.setSample(0, 0, 1.0f);
    buffer.setSample(0, offset + 13, -0.5f);
    buffer.setSample(1, offset + framesPerBin + 2, 0.75f);
    buffer.setSample(2, offset + 15, 0.21f);
    buffer.setSample(3, offset + count - 1, -0.31f);
    waveform.reset(rate);
    waveform.append(buffer, offset, framesPerBin - 1, { 0, 2 }, { 2, 2 });
    waveform.append(buffer, offset + framesPerBin - 1, count - framesPerBin + 1, { 0, 2 }, { 2, 2 });
    RecordingWaveform::Preview preview;
    waveform.copyTo(preview);
    expect(preview.frames == count && preview.framesPerBin == 2 * framesPerBin
           && preview.bins.size() == RecordingWaveform::capacity / 2 + 2,
           "Long recordings did not coarsen waveform bins in bounded storage");
    expect(preview.bins.front().dry.minimum == -0.5f && preview.bins.front().dry.maximum == 0.75f
           && preview.bins.front().processed.maximum == 0.21f && preview.bins.back().processed.minimum == -0.31f,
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
    processor.prepareToPlay(48000, blockSize);
    auto* recorder = processor.standaloneRecorder();
    expect(recorder && recorder->ready() && recorder->start(folder), "Could not start standalone recording");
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
    auto dry = openWave(take->dryFile());
    auto wet = openWave(take->wetFile());
    expect(dry && wet && dry->numChannels == 1 && wet->numChannels == 2, "Unexpected recording channel layout");
    juce::AudioBuffer<float> dryActual(1, 2 * blockSize), wetActual(2, 2 * blockSize);
    dry->read(&dryActual, 0, 2 * blockSize, 0, true, false);
    wet->read(&wetActual, 0, 2 * blockSize, 0, true, true);
    verifySamples(*dry, dryActual, dryExpected, 2 * blockSize);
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
        const auto result = exportTake(take, destination, choice);
        if (result.status.failed())
            throw std::runtime_error(result.status.getErrorMessage().toStdString());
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

    const Recorder::Take broken { folder.getChildFile("missing-processed"), frames, 48000 };
    expect(broken.folder.createDirectory().wasOk() && take.dryFile().copyFileTo(broken.dryFile()),
           "Could not create a take with a missing stem");
    const auto before = destination.getNumberOfChildFiles(juce::File::findDirectories | juce::File::findFiles);
    expect(exportTake(broken, destination, choices.front()).status.failed(), "Export accepted a missing processed stem");
    expect(destination.getNumberOfChildFiles(juce::File::findDirectories | juce::File::findFiles) == before,
           "A failed pair export left partial output behind");
}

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
           && reader->lengthInSamples == frames, "Reamp did not preserve timing or write a stereo 24-bit WAV");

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

    expect(ir.deleteFile(), "Could not remove the test cabinet IR");
    const auto before = renders.getNumberOfChildFiles(juce::File::findDirectories);
    expect(reampTake(take, renders, rig).status.failed(), "Reamp silently substituted a missing asset");
    expect(renders.getNumberOfChildFiles(juce::File::findDirectories) == before,
           "A failed reamp left an output folder");
    processor.releaseResources();
}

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

    recorder.prepare(48000.0, 2, 2);
    expect(recorder.start(folder), "Could not start after reconnecting the audio device");
    waitFor(recorder, Recorder::State::recording);
    recorder.beginBlock(audio);
    recorder.endBlock(audio);
    juce::AudioBuffer<float> oversized(2, 65536);
    oversized.clear();
    recorder.beginBlock(oversized);
    recorder.endBlock(oversized);
    waitFor(recorder, Recorder::State::saved);
    expect(recorder.latestTake()->frames == 128 && recorder.notice().contains("buffer filled"),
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
    recorder.endPracticeMixBlock(audio);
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
} // namespace

void runPracticeTests(const juce::File& folder, const juce::File& mp3);
void runTunerTests(const juce::File& backing);
void runLooperTests(const juce::File& folder);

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
        else
        {
            recordingWaveformCompaction();
            processorCapture(folder.path);
            savedTakeLibrary(folder.path);
            configurableTakeExport(folder.path);
            offlineReamp(folder.path);
            interruptedCapture(folder.path);
            countInCaptureOffset(folder.path);
            practiceMixDeviceStop(folder.path);
            std::cout << "Recorder tests passed.\n";
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
