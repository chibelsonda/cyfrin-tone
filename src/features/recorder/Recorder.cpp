#include "features/recorder/Recorder.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <exception>

namespace cyfrin
{
namespace
{
struct WaveOutput
{
    juce::FileOutputStream* stream = nullptr;
    std::unique_ptr<juce::AudioFormatWriter> writer;

    bool flush()
    {
        const auto headerWritten = writer->flush();
        stream->flush();
        return headerWritten && stream->getStatus().wasOk();
    }
};

WaveOutput openWave(const juce::File& file, int rate, int channels)
{
    auto fileStream = file.createOutputStream();
    if (!fileStream)
        return {};
    auto* output = fileStream.get();
    std::unique_ptr<juce::OutputStream> stream = std::move(fileStream);
    auto writer = juce::WavAudioFormat().createWriterFor(stream, juce::AudioFormatWriterOptions{}
        .withSampleRate(rate).withNumChannels(channels).withBitsPerSample(24));
    return writer ? WaveOutput { output, std::move(writer) } : WaveOutput {};
}
}

Recorder::~Recorder()
{
    stop();
    if (writer.joinable())
        writer.join();
}

bool Recorder::accepting(State state) noexcept
{
    return state == State::opening || processesAudio(state) || state == State::paused;
}

bool Recorder::busy(State state) noexcept
{
    return accepting(state) || state == State::stopping || state == State::limit
        || state == State::overrun || state == State::deviceChanged;
}

void Recorder::prepare(double rate, int dryChannels, int wetChannels) noexcept
{
    deviceStopped();
    if (std::isfinite(rate) && rate >= 8000.0 && rate <= 192000.0
        && dryChannels >= 1 && dryChannels <= 2 && wetChannels >= 1 && wetChannels <= 2)
    {
        const auto sampleRate = static_cast<unsigned>(std::lround(rate));
        deviceFormat.store((sampleRate << 4u) | (static_cast<unsigned>(wetChannels) << 2u)
                           | static_cast<unsigned>(dryChannels));
    }
}

void Recorder::deviceStopped() noexcept
{
    deviceFormat.store(0);
    requestStop(State::deviceChanged);
}

bool Recorder::start(const juce::File& parent, StartOptions options)
{
    if (busy(state()))
        return false;
    const auto format = deviceFormat.load();
    if (format == 0 || !parent.isDirectory())
        return false;

    if (writer.joinable())
        writer.join();
    takeFormat = format;
    rawChannels = static_cast<int>(format & 3u);
    processedChannels = static_cast<int>((format >> 2u) & 3u);
    recordPracticeMix = options.savePracticeMix;
    const auto rate = static_cast<int>(format >> 4u);
    takeRate.store(rate);
    captured.store(0);
    fifo.reset();
    waveform.reset(rate);
    countInTempo = std::isfinite(options.tempo) ? std::clamp(options.tempo, minimumTempo, maximumTempo) : defaultTempo;
    countInBeats = std::clamp(options.countInBeats, 0, maximumCountInBeats);
    framesPerBeat = 60.0 * rate / countInTempo;
    countInFrames = remainingCountInFrames = static_cast<int>(std::ceil(countInBeats * framesPerBeat));
    remainingBeats.store(countInBeats, std::memory_order_relaxed);
    linkedBacking.store(static_cast<bool>(options.cueBacking));
    status.store(State::opening);
    try
    {
        writer = std::thread([this, parent, cueBacking = std::move(options.cueBacking)]
        {
            try
            {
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
                saveTake(parent);
            }
            catch (const std::exception&)
            {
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
        status.compare_exchange_strong(expected, State::recording);
}

void Recorder::stop() noexcept { requestStop(State::stopping); }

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
    if (!processesAudio(state()) || buffer.getNumSamples() == 0)
        return {};

    copying.store(true);
    auto current = state();
    if (!processesAudio(current))
    {
        copying.store(false);
        return {};
    }
    if (deviceFormat.load() != takeFormat || buffer.getNumChannels() < std::max(rawChannels, processedChannels))
    {
        requestStop(State::deviceChanged);
        copying.store(false);
        return {};
    }

    Block block;
    if (current == State::countingIn)
    {
        block.startsCountIn = remainingCountInFrames == countInFrames;
        block.countInFrames = std::min(remainingCountInFrames, buffer.getNumSamples());
        block.countInTempo = countInTempo;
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

    const auto remaining = takeRate.load() * 60 * maximumMinutes - captured.load();
    const auto frames = std::min(buffer.getNumSamples() - block.countInFrames, remaining);
    if (frames == 0 || fifo.getFreeSpace() < frames)
    {
        requestStop(frames == 0 ? State::limit : State::overrun);
        copying.store(false);
        return block;
    }
    fifo.prepareToWrite(frames, firstStart, firstCount, secondStart, secondCount);
    captureOffset = block.countInFrames;
    copy(buffer, 0, rawChannels);
    block.linkedFrames = linkedBacking.load() ? frames : 0;
    block.capturesPracticeMix = recordPracticeMix;
    return block;
}

void Recorder::copy(const juce::AudioBuffer<float>& buffer, int firstChannel, int channels) noexcept
{
    for (int i = 0; i < channels; ++i)
    {
        const auto* source = buffer.getReadPointer(std::min(i, buffer.getNumChannels() - 1), captureOffset);
        if (firstCount > 0)
            juce::FloatVectorOperations::copy(samples.getWritePointer(firstChannel + i, firstStart), source, firstCount);
        if (secondCount > 0)
            juce::FloatVectorOperations::copy(samples.getWritePointer(firstChannel + i, secondStart),
                                              source + firstCount, secondCount);
    }
}

void Recorder::endBlock(const juce::AudioBuffer<float>& buffer) noexcept
{
    if (!copying.load())
        return;

    copy(buffer, processedChannel, processedChannels);
    if (!recordPracticeMix)
        commitBlock();
}

void Recorder::endPracticeMixBlock(const juce::AudioBuffer<float>& buffer) noexcept
{
    if (!copying.load() || !recordPracticeMix)
        return;

    copy(buffer, practiceMixChannel, practiceMixChannels);
    commitBlock();
}

void Recorder::commitBlock() noexcept
{
    const auto frames = firstCount + secondCount;
    fifo.finishedWrite(frames);
    captured.fetch_add(frames);
    copying.store(false);
}

void Recorder::complete(State finalState, juce::String message, std::optional<Take> take)
{
    {
        const std::scoped_lock lock(resultMutex);
        lastNotice = std::move(message);
        if (take)
            lastTake = std::move(take);
    }
    status.store(finalState);
}

void Recorder::saveTake(juce::File parent)
{
    const auto stamp = juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S");
    const auto folder = parent.getChildFile("Take " + stamp + " " + juce::Uuid().toString().substring(0, 8));
    if (const auto result = folder.createDirectory(); result.failed())
    {
        complete(State::failed, "Could not create the take folder. " + result.getErrorMessage());
        return;
    }
    const auto dryPartial = folder.getChildFile("Dry DI.partial.wav");
    const auto wetPartial = folder.getChildFile("Processed.partial.wav");
    const auto practicePartial = folder.getChildFile("Practice Mix.partial.wav");
    auto dry = openWave(dryPartial, takeRate.load(), rawChannels);
    auto wet = openWave(wetPartial, takeRate.load(), processedChannels);
    auto practiceMix = recordPracticeMix ? openWave(practicePartial, takeRate.load(), practiceMixChannels) : WaveOutput {};
    auto mixGood = practiceMix.writer != nullptr;
    Take take { folder, 0, takeRate.load() };
    bool good = dry.writer != nullptr && wet.writer != nullptr;
    if (good)
    {
        auto expected = State::opening;
        status.compare_exchange_strong(expected, countInFrames > 0 ? State::countingIn : State::recording);
        constexpr int writeBlock = 4096;
        while (good)
        {
            const auto current = state();
            if (!accepting(current) && !copying.load() && fifo.getNumReady() == 0)
                break;

            int start1, count1, start2, count2;
            fifo.prepareToRead(writeBlock, start1, count1, start2, count2);
            const auto write = [&](int start, int count)
            {
                if (count == 0)
                    return true;
                const auto writeStem = [&](WaveOutput& output, int channel, int channels)
                {
                    const std::array source { samples.getReadPointer(channel, start), samples.getReadPointer(channel + 1, start) };
                    return output.writer->writeFromFloatArrays(source.data(), channels, count);
                };
                if (!writeStem(dry, 0, rawChannels) || !writeStem(wet, processedChannel, processedChannels))
                    return false;
                waveform.append(samples, start, count, { 0, rawChannels }, { processedChannel, processedChannels });
                if (mixGood)
                    mixGood = writeStem(practiceMix, practiceMixChannel, practiceMixChannels);
                take.frames += count;
                return true;
            };
            good = write(start1, count1) && write(start2, count2);
            fifo.finishedRead(count1 + count2);
            if (count1 + count2 == 0)
                std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
    }
    if (!good)
    {
        requestStop(State::stopping);
        while (copying.load())
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (good && take.frames == 0)
    {
        dry.writer.reset();
        wet.writer.reset();
        practiceMix.writer.reset();
        dryPartial.deleteFile();
        wetPartial.deleteFile();
        practicePartial.deleteFile();
        folder.deleteFile();
        complete(State::idle, "No audio was recorded.");
        return;
    }
    good = good && dry.flush() && wet.flush();
    mixGood = good && mixGood && practiceMix.flush();
    dry.writer.reset();
    wet.writer.reset();
    practiceMix.writer.reset();
    if (!good)
    {
        complete(State::failed, "Could not write the full take. Partial files are in " + folder.getFullPathName());
        return;
    }
    if (!dryPartial.moveFileTo(take.dryFile()))
    {
        complete(State::failed, "Could not finalize the WAV files in " + folder.getFullPathName());
        return;
    }
    if (!wetPartial.moveFileTo(take.wetFile()))
    {
        take.dryFile().moveFileTo(dryPartial);
        complete(State::failed, "Could not finalize the WAV files in " + folder.getFullPathName());
        return;
    }
    take.hasPracticeMix = mixGood && practicePartial.moveFileTo(take.practiceMixFile());
    auto message = juce::String("Take saved");
    switch (state())
    {
        case State::limit: message = "Take saved at the 30-minute limit"; break;
        case State::overrun: message = "Take saved early because the disk buffer filled"; break;
        case State::deviceChanged: message = "Take saved early because the audio device changed"; break;
        default: break;
    }
    if (recordPracticeMix)
        message += take.hasPracticeMix ? ". Practice mix saved." : ". Practice mix could not be saved.";
    complete(State::saved, std::move(message), std::move(take));
}
} // namespace cyfrin
