#include "core/audio/Engine.h"
#include "features/recorder/ProjectPlayback.h"
#include "features/recorder/Recorder.h"
#include "infrastructure/devices/AudioFilePlayer.h"
#include "infrastructure/devices/AudioFileWriter.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <set>
#include <cerrno>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <unistd.h>

namespace
{
using namespace cyfrin;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
constexpr int rate = 48000, period = 256, delay = 337, limit = 844 * period;
constexpr int queueFrames = 4 * rate;

// The cue operation identifies this take's writer before any WAV opens. The control thread
// arms the gate only after recording starts. No driver, playback or unrelated file write waits.
thread_local bool takeWriter = false, rejectSecondSync = false;
// The recorder owns one writer thread per take. Track WAV descriptors through their
// last header rewrite and publish only the count of fully synchronized stems.
thread_local std::set<int> wavFiles, syncedFiles;
std::atomic<int> syncedStems { 0 };
std::atomic<bool> hold { false }, blocked { false };
std::atomic<int> allowedSyncs { -1 }, waitingForSync { 0 };

void require(bool ok, const juce::String& message)
{
    if (!ok)
        throw std::runtime_error(message.toStdString());
}

/// Bound every wait so even a missing device callback unwinds the writer and its temporary WAVs.
template <typename Predicate>
void waitFor(Predicate ready, const char* message)
{
    const auto deadline = Clock::now() + 6s;
    while (!ready())
    {
        require(Clock::now() < deadline, message);
        std::this_thread::sleep_for(1ms);
    }
}

/// Exactly representable float ramp. A single lost callback changes every following sample.
float signal(int frame)
{
    return static_cast<float>(frame % 65521) / 131072.0f;
}

/// Generate two independent inputs and delayed stereo output on a paced thread or an output-only
/// ALSA callback. The project backing is mixed after both taps. Device buffers receive silence.
struct Session final : juce::AudioIODeviceCallback
{
    Recorder recorder;
    ProjectPlayback playback;
    juce::AudioBuffer<float> audio { 2, period };
    std::atomic<int> callbacks { 0 };
    std::atomic<bool> wrongSize { false };
    int clock = 0, slow = 0;
    double maximumUs = 0;

    void audioDeviceAboutToStart(juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}

    /// Use only fixed-size scratch regardless of the negotiated hardware channel count.
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* output, int channels, int frames,
                                          const juce::AudioIODeviceCallbackContext&) override
    {
        for (int ch = 0; ch < channels; ++ch)
            if (output[ch])
                std::fill_n(output[ch], frames, 0.0f);
        if (frames == period)
            render();
        else
            wrongSize.store(true);
    }

    /// Drive the Recorder handoff with a delay longer than one callback, including rejected blocks.
    void render()
    {
        const auto start = Clock::now();
        for (int i = 0; i < period; ++i)
        {
            audio.setSample(0, i, signal(clock + i));
            audio.setSample(1, i, -signal(clock + i));
        }
        const auto block = recorder.beginBlock(audio);
        std::ranges::fill(recorder.inputGainTap().latency, delay);
        for (int i = 0; i < period; ++i)
        {
            const auto wet = signal(clock + i - delay) * 0.5f;
            audio.setSample(0, i, wet);
            audio.setSample(1, i, -wet);
        }
        recorder.endBlock(audio);
        const auto mixed = playback.mix(audio, 0, block.projectFrames, ProjectPlayback::Mode::overdub);
        if (block.projectFrames > 0 || block.drainsProject)
            recorder.endProjectBlock(mixed == ProjectPlayback::Mix::rendered);
        clock += period;
        const auto us = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
        maximumUs = std::max(us, maximumUs);
        slow += us >= 1.0e6 * period / rate;
        ++callbacks;
    }
};

/// Reopen every stem and check the exact accepted prefix, including the delayed suffix on both channels.
void verify(const juce::File& file, int frames, int channels, float gain)
{
    auto reader = AudioFilePlayer::openReader(file);
    juce::AudioBuffer<float> data(channels, frames);
    require(reader && reader->lengthInSamples == frames && reader->numChannels == static_cast<unsigned>(channels)
            && reader->read(&data, 0, frames, 0, true, channels == 2), "Invalid stem " + file.getFileName());
    for (int i = 0; i < frames; ++i)
        for (int ch = 0; ch < channels; ++ch)
            if (data.getSample(ch, i) != signal(i) * (ch == 0 ? gain : -gain))
                throw std::runtime_error(file.getFileName().toStdString() + " mismatch at frame " + std::to_string(i));
}

/// Hold a real write for part of the queue or past exhaustion. The control thread releases
/// storage independently of the callback, which must keep rendering even after the take stops.
void exercise(const juce::File& base, juce::AudioIODevice* device, bool exhaust)
{
    Session session;
    auto& recorder = session.recorder;
    recorder.prepare(rate, 2, 2);
    auto backing = AudioFilePlayer::openReader(base.getChildFile("Backing.wav"));
    require(backing != nullptr, "Cannot open backing");
    session.playback.cue(std::move(backing), 0);
    waitFor([&] { return session.playback.ready(); }, "Backing did not prime");
    require(session.playback.start(ProjectPlayback::Mode::overdub), "Cannot start backing");
    Recorder::StartOptions options;
    syncedStems.store(0);
    options.cueBacking = [] { takeWriter = true; return juce::Result::ok(); };
    options.alignProcessed = options.projectOverdub = true;
    options.projectInput = RecorderInputRange { 0, 1 };
    options.additionalInputs.push_back({ 1, 1 });
    options.projectFrameLimit = limit;
    options.bitsPerSample = 32;
    require(recorder.start(base, options), "Cannot arm writer");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Writer did not open");

    std::jthread paced;
    const auto release = juce::ScopeGuard { [&]
    {
        hold.store(false);
        if (device)
            device->stop();
    } };
    hold.store(true);
    if (device)
        device->start(&session);
    else
        paced = std::jthread([&](std::stop_token stop)
        {
            const auto start = Clock::now();
            while (!stop.stop_requested())
            {
                session.render();
                std::this_thread::sleep_until(start + std::chrono::nanoseconds(1000000000LL * session.clock / rate));
            }
        });
    waitFor([] { return blocked.load(); }, "Writer did not reach the write barrier");
    const auto start = Clock::now();
    const int first = session.callbacks.load();
    RecordingWaveform::Preview preview;
    recorder.copyWaveformTo(preview);
    waitFor([&] { return session.callbacks.load() >= first + (exhaust ? 795 : 495); }, "Callback blocked behind storage");
    const auto reason = recorder.state();
    const auto resumed = Clock::now();
    hold.store(false);
    require(reason == (exhaust ? Recorder::State::overrun : Recorder::State::recording), "Wrong stop reason during stall");
    waitFor([&] { return !Recorder::busy(recorder.state()); }, "Writer did not finalize");
    const auto elapsed = std::chrono::duration<double, std::milli>(Clock::now() - resumed).count();
    if (device)
        device->stop();
    else
    {
        paced.request_stop();
        paced.join();
    }
    const auto xruns = device ? device->getXRunCount() : -1;
    require(recorder.state() == Recorder::State::saved && recorder.notice().contains("buffer filled") == exhaust
            && !recorder.notice().contains("silence"), recorder.notice());
    const auto take = recorder.latestTake().value();
    const int frames = exhaust ? static_cast<int>((preview.frames + queueFrames) / period) * period : limit;
    std::cout << (device ? device->getName() : "Paced") << " hold_ms="
              << std::chrono::duration<double, std::milli>(resumed - start).count()
              << " frames=" << take.frames << " max_render_us=" << session.maximumUs << " over_budget=" << session.slow
              << " xruns=" << xruns << " release_to_saved_ms=" << elapsed << std::endl;
    require(!session.wrongSize && take.frames == frames && session.playback.position() == frames, "Wrong accepted prefix");
    require(syncedStems.load() == 3, "WAV header or payload written after final file synchronization");
    verify(take.dryFile(), frames, 1, 1.0f);
    verify(take.additionalInputFile(0), frames, 1, -1.0f);
    verify(take.wetFile(), frames, 2, 0.5f);
    require(!device || (xruns == 0 && session.slow == 0), "Device missed a deadline");
}

/// Pause each sync after the last callback. Both temporary WAVs must be readable before
/// the first wait and stay private until the second sync succeeds or fails with EIO.
void delayedFinalSync(const juce::File& base, bool fail)
{
    const auto path = base.getChildFile(fail ? "Failed sync" : "Delayed sync");
    require(path.createDirectory().wasOk(), "Cannot create sync fixture");
    Recorder recorder;
    recorder.prepare(rate, 1, 2);
    Recorder::StartOptions options;
    syncedStems.store(0);
    waitingForSync.store(0);
    allowedSyncs.store(0);
    const auto release = juce::ScopeGuard { [] { allowedSyncs.store(-1); } };
    options.bitsPerSample = 32;
    options.cueBacking = [fail]
    {
        takeWriter = true;
        rejectSecondSync = fail;
        return juce::Result::ok();
    };
    require(recorder.start(path, options), "Cannot arm sync fixture");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Sync fixture did not open");
    juce::AudioBuffer<float> block(2, period);
    for (int i = 0; i < period; ++i)
    {
        block.setSample(0, i, signal(i));
        block.setSample(1, i, -signal(i));
    }
    recorder.beginBlock(block);
    // Stop during the reservation so the final block cannot reach a periodic checkpoint.
    recorder.stop();
    recorder.endBlock(block);
    waitFor([] { return waitingForSync.load() == 1; }, "First stem did not reach sync");
    const auto partials = path.findChildFiles(juce::File::findFiles, true, "*.partial.wav");
    require(partials.size() == 2, "A partial WAV is missing before sync");
    for (const auto& file : partials)
        verify(file, period, file.getFileName() == "Processed.partial.wav" ? 2 : 1, 1.0f);
    allowedSyncs.store(1);
    waitFor([] { return waitingForSync.load() == 2; }, "Second stem did not reach sync");
    require(Recorder::finalizingTake(recorder.state()) && recorder.saveStage() == Recorder::SaveStage::syncing
            && syncedStems.load() == 1 && !recorder.latestTake(), "Transport finished before the second sync");
    require(!recorder.start(path, options), "A second take started during sync");
    require(path.findChildFiles(juce::File::findFiles, true, "*.partial.wav").size() == 2,
            "WAV published before all stems were synchronized");
    block.clear();
    recorder.beginBlock(block);
    recorder.endBlock(block);
    allowedSyncs.store(-1);
    waitFor([&] { return !Recorder::busy(recorder.state()); }, "Sync release blocked finalization");
    if (!fail)
    {
        require(recorder.state() == Recorder::State::saved && syncedStems.load() == 2, recorder.notice());
        const auto take = recorder.latestTake().value();
        verify(take.dryFile(), period, 1, 1.0f);
        verify(take.wetFile(), period, 2, 1.0f);
        return;
    }
    require(recorder.state() == Recorder::State::failed && !recorder.latestTake()
            && recorder.notice().contains("Processed.partial.wav"), "Failed sync published a pair or lost the stream name");
    require(path.findChildFiles(juce::File::findFiles, true, "*.partial.wav").size() == 2,
            "Failed sync lost a recoverable stem");
}
} // namespace

extern "C" int __real_fsync(int);

/// A successful sync covers only the writes that precede it, including any RIFF header.
extern "C" int __wrap_fsync(int fd)
{
    if (takeWriter && wavFiles.contains(fd))
    {
        const auto index = static_cast<int>(syncedFiles.size());
        if (allowedSyncs.load() == index)
        {
            waitingForSync.store(index + 1);
            while (allowedSyncs.load() == index)
                std::this_thread::sleep_for(1ms);
        }
        if (rejectSecondSync && index == 1)
        {
            rejectSecondSync = false;
            errno = EIO;
            return -1;
        }
    }
    const int result = __real_fsync(fd);
    if (takeWriter && result == 0 && wavFiles.contains(fd) && syncedFiles.insert(fd).second)
        ++syncedStems;
    return result;
}

extern "C" ssize_t __real_write(int, const void*, size_t);

/// GNU linker interception for this executable alone. Forward the unchanged buffer on release.
extern "C" ssize_t __wrap_write(int fd, const void* bytes, size_t size)
{
    if (takeWriter && hold.load())
    {
        blocked.store(true);
        while (hold.load())
            std::this_thread::sleep_for(1ms);
        blocked.store(false);
    }
    const auto written = __real_write(fd, bytes, size);
    if (takeWriter && written > 0)
    {
        if (written >= 4 && std::memcmp(bytes, "RIFF", 4) == 0)
            wavFiles.insert(fd);
        if (syncedFiles.erase(fd))
            --syncedStems;
    }
    return written;
}

/// Default to a software clock. Hardware requires an explicitly selected ALSA output and never opens input.
int main(int argc, char** argv)
{
    try
    {
        juce::ScopedJuceInitialiser_GUI init;
        std::unique_ptr<juce::AudioIODeviceType> type;
        std::unique_ptr<juce::AudioIODevice> device;
        if (argc != 1)
        {
            type.reset(juce::AudioIODeviceType::createAudioIODeviceType_ALSA());
            require(type != nullptr, "ALSA unavailable");
            type->scanForDevices();
            const auto names = type->getDeviceNames(false);
            if (argc == 2 && juce::String(argv[1]) == "--list")
            {
                std::cout << names.joinIntoString("\n") << '\n';
                return 0;
            }
            require(argc == 3 && juce::String(argv[1]) == "--alsa" && names.contains(argv[2]), "Select --alsa NAME from --list");
            device.reset(type->createDevice(argv[2], {}));
            require(device != nullptr, "Cannot create ALSA device");
            const auto error = device->open({}, juce::BigInteger(3), rate, period);
            require(error.isEmpty(), error);
            require(device->getCurrentSampleRate() == rate && device->getCurrentBufferSizeSamples() == period
                    && device->getActiveInputChannels().isZero(), "Unexpected device format");
        }
        const auto base = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Writer stall", {}, true);
        require(base.createDirectory().wasOk(), "Cannot create disposable session");
        const auto cleanup = juce::ScopeGuard { [&] { base.deleteRecursively(); } };
        juce::AudioBuffer<float> backing(2, 5 * rate);
        for (int ch = 0; ch < 2; ++ch)
            std::fill_n(backing.getWritePointer(ch), backing.getNumSamples(), 0.125f);
        juce::WavAudioFormat wav;
        const auto options = juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(24);
        const auto status = writeAudioFile(base.getChildFile("Backing.wav"), wav, options, [&](auto& writer)
        {
            return writer.writeFromAudioSampleBuffer(backing, 0, backing.getNumSamples())
                ? juce::Result::ok() : juce::Result::fail("Cannot write backing");
        });
        require(status.wasOk(), status.getErrorMessage());
        exercise(base, device.get(), false);
        exercise(base, device.get(), true);
        delayedFinalSync(base, false);
        delayedFinalSync(base, true);
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
