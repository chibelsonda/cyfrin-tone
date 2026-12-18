#include "apps/plugin/Processor.h"
#include "features/practice/PracticeSession.h"
#include "features/recorder/ProjectPlayback.h"
#include "features/recorder/ProjectRecording.h"
#include "infrastructure/devices/AudioFilePlayer.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace
{
using namespace cyfrin;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

void require(bool result, const juce::String& message)
{
    if (!result)
        throw std::runtime_error(message.toStdString());
}

/// Bound the wait for the disk worker, decoder or device. No waiting occurs on the audio thread.
template <typename Predicate>
void waitFor(Predicate ready, const char* error)
{
    const auto deadline = Clock::now() + 8s;
    while (!ready())
    {
        require(Clock::now() < deadline, error);
        std::this_thread::sleep_for(1ms);
    }
}

/// Capture the actual ADC samples for comparison with each raw WAV. The processor renders
/// into separate scratch so no tap, metronome or input signal can reach the device outputs.
class SilentCapture final : public juce::AudioIODeviceCallback
{
public:
    /// Allocate the two-channel reference and four-channel processor workspace before starting ALSA.
    SilentCapture(Processor& target, int period, int length)
        : processor(target), reference(2, length), scratch(4, period) {}

    void audioDeviceAboutToStart(juce::AudioIODevice*) override {}

    /// Follow the standalone device shutdown path after the last callback, including a mid-take stop.
    void audioDeviceStopped() override { processor.releaseResources(); }

    /// The control thread reads only the progress counter until stop has joined the callback.
    void audioDeviceIOCallbackWithContext(const float* const* input, int inputs, float* const* output,
                                          int outputs, int frames, const juce::AudioIODeviceCallbackContext&) override
    {
        const auto start = Clock::now();
        for (int ch = 0; ch < outputs; ++ch)
            if (output[ch])
                std::fill_n(output[ch], frames, 0.0f);
        if (inputs != 2 || !input[0] || !input[1] || outputs != 4 || frames != scratch.getNumSamples())
        {
            invalid.store(true);
            return;
        }
        const auto offset = elapsed.load();
        const auto copy = std::min(frames, reference.getNumSamples() - offset);
        scratch.clear();
        for (int ch = 0; ch < 2; ++ch)
        {
            if (copy > 0)
                reference.copyFrom(ch, offset, input[ch], copy);
            scratch.copyFrom(ch, 0, input[ch], frames);
        }
        midi.clear();
        processor.processBlock(scratch, midi);
        for (int ch = 0; ch < 4; ++ch)
        {
            auto& peak = ch < 2 ? mainPeak : cuePeak;
            peak = std::max(peak, scratch.getMagnitude(ch, 0, frames));
        }
        maximumUs = std::max(maximumUs, std::chrono::duration<double, std::micro>(Clock::now() - start).count());
        elapsed.store(offset + frames);
    }

    Processor& processor;
    juce::AudioBuffer<float> reference, scratch;
    juce::MidiBuffer midi;
    std::atomic<int> elapsed { 0 };
    std::atomic<bool> invalid { false };
    float mainPeak = 0, cuePeak = 0;
    double maximumUs = 0;
};

/// Check physical channel order and timing against the callback copy, allowing two 24-bit
/// quantization steps for JUCE's integer-to-float conversion and the WAV round trip.
void verify(const juce::File& file, const juce::AudioBuffer<float>& reference, int channel, int frames, int rate)
{
    const auto reader = AudioFilePlayer::openReader(file);
    juce::AudioBuffer<float> saved(1, frames);
    require(reader && reader->sampleRate == rate && reader->bitsPerSample == 24 && reader->numChannels == 1
            && reader->lengthInSamples == frames && reader->read(&saved, 0, frames, 0, true, false), "Invalid raw WAV");
    float error = 0;
    for (int i = 0; i < frames; ++i)
    {
        const auto delta = std::abs(saved.getSample(0, i) - reference.getSample(channel, i));
        if (!std::isfinite(delta))
            throw std::runtime_error("Non-finite input");
        error = std::max(error, delta);
    }
    std::cout << " input" << channel + 1 << "_error=" << error;
    require(error <= 2.0f / 8388608, "Input WAV differs from callback");
}

/// Require a real two-in/four-out negotiation. Before a callback is installed JUCE
/// silences playback, and probe mode discards all capture data inside the device backend.
void openDuplex(juce::AudioIODevice& device, int rate, int period)
{
    const auto error = device.open(juce::BigInteger(3), juce::BigInteger(15), rate, period);
    require(error.isEmpty(), error);
    require(device.getCurrentSampleRate() == rate && device.getCurrentBufferSizeSamples() == period
            && device.getActiveInputChannels().toInteger() == 3 && device.getActiveOutputChannels().toInteger() == 15,
            "Device did not negotiate the requested channels, rate and period");
}

/// Run one take with a controlled device close or an exact end inside a block. Reuse the
/// processor on reopen to check that the previous output selection and take cannot carry over.
void capture(Processor& processor, juce::AudioIODevice& device, const juce::File& root, int rate, int period, bool interrupt)
{
    const auto length = 2 * rate + 137;
    SilentCapture callback(processor, period, length);
    processor.setPlayConfigDetails(2, 4, rate, period);
    processor.setMonitorMuted(true);
    processor.prepareToPlay(rate, period);
    auto& recorder = *processor.standaloneRecorder();
    auto& playback = *processor.standaloneProjectPlayback();
    require(playback.cueAvailable() && !playback.cueEnabled() && recorder.inputChannels() == 2, "Wrong device layout");
    playback.setCueEnabled(true);
    processor.standalonePractice()->metronome().setEnabled(true);

    RecordingProject project;
    project.sampleRate = rate;
    project.name = interrupt ? "Interrupted" : "Reopened";
    project.folder = root.getChildFile(project.name);
    ProjectTrack guitar, second;
    guitar.name = "Guitar";
    guitar.role = ProjectTrackRole::guitar;
    second.name = "Second input";
    second.role = ProjectTrackRole::inputTwo;
    project.tracks = { guitar, second };
    const auto takes = project.folder.getChildFile("takes");
    require(takes.createDirectory().wasOk() && project.save().wasOk(), "Cannot prepare disposable project");
    ProjectRecording placement;
    placement.sampleRate = rate;
    placement.projectId = project.id;
    placement.primaryTrack = guitar.id;
    placement.additionalTracks.push_back(second.id);
    placement.dual = true;
    Recorder::StartOptions options;
    options.projectJournal = placement.serialize();
    options.alignProcessed = options.projectOverdub = true;
    options.projectFrameLimit = length;
    options.projectInput = guitar.inputRange();
    options.additionalInputs.push_back(second.inputRange());
    auto status = juce::Result::ok();
    auto reader = openProjectTracks(project, status, length);
    require(reader != nullptr, status.getErrorMessage());
    playback.cueTracks(std::move(reader), project.mixSettings(), 0);
    waitFor([&] { return playback.ready(); }, "Could not prime playback");

    const auto close = juce::ScopeGuard { [&] { device.close(); } };
    openDuplex(device, rate, period);
    require(playback.start(ProjectPlayback::Mode::overdub) && recorder.start(takes, options), "Cannot start overdub");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Writer did not open");
    device.start(&callback);
    waitFor([&] { return callback.invalid || (interrupt && callback.elapsed >= rate) || !Recorder::busy(recorder.state()); },
            "No capture progress");
    device.stop();
    const auto xruns = device.getXRunCount();
    device.close();
    require(!callback.invalid && !playback.cueAvailable(), "Invalid callback or cue still active after close");
    waitFor([&] { return !Recorder::busy(recorder.state()); }, "Writer did not close");
    const auto frames = interrupt ? callback.elapsed.load() : length;
    std::cout << project.name << " rate=" << rate << " period=" << period << " frames=" << frames
              << " xruns=" << xruns << " max_callback_us=" << callback.maximumUs << " main_peak=" << callback.mainPeak
              << " cue_peak=" << callback.cuePeak << " notice=" << recorder.notice() << std::endl;
    const auto take = recorder.latestTake();
    require(recorder.state() == Recorder::State::saved && take && take->frames == frames && frames <= length
            && (interrupt ? recorder.notice().contains("device changed") : !recorder.notice().contains("silence")),
            "Unexpected finalization or frame count");
    require(callback.mainPeak == 0 && callback.cuePeak > 0.001f, "Click isolation failed before output suppression");
    verify(take->dryFile(), callback.reference, 0, frames, rate);
    verify(take->additionalInputFile(0), callback.reference, 1, frames, rate);
    const auto wet = AudioFilePlayer::openReader(take->wetFile());
    require(wet && wet->lengthInSamples == frames && wet->numChannels == 2 && wet->bitsPerSample == 24,
            "Invalid processed stereo stem");
    const auto wetEnd = take->rigFrames ? take->rigFrames->primary : frames;
    require(wetEnd > 0 && wetEnd <= frames && (interrupt || wetEnd == frames), "Wrong processed prefix");
    auto recovered = project;
    const auto journals = findProjectRecoveries(recovered);
    juce::String warning;
    require(journals.size() == 1 && recoverProjectRecording(recovered, journals.front(), warning).wasOk()
            && recovered.tracks[0].clips.size() == 1 && recovered.tracks[0].clips.front().length == wetEnd
            && (wetEnd == frames || warning.contains("Padded audio excluded")), "Lost rig boundary in recovery");
    require(placeProjectRecording(project, placement, *take).wasOk() && project.save().wasOk()
            && RecordingProject::load(project.folder.getChildFile("project.json"), project).wasOk()
            && project.tracks.size() == 3 && project.tracks[2].mute
            && project.tracks[0].clips.size() == 1 && project.tracks[0].clips.front().length == wetEnd
            && project.tracks[1].clips.size() == 1 && project.tracks[1].clips.front().length == frames
            && project.tracks[2].clips.size() == 1 && project.tracks[2].clips.front().length == frames, "Cannot reopen linked take");
    std::cout << " wet_frames=" << wetEnd << " reloaded=1" << std::endl;
    require(xruns == 0 && callback.maximumUs < 1.0e6 * period / rate, "Missed a device deadline");
}
} // namespace

/// Require explicit device selection. Keep the short input captures inside a private Linux
/// shared-memory directory that is removed on normal return and exception unwinding.
int main(int argc, char** argv)
{
    try
    {
        juce::ScopedJuceInitialiser_GUI init;
        const auto probe = argc == 3 && juce::String(argv[1]) == "--probe";
        require(probe || (argc == 5 && juce::String(argv[1]) == "--capture"),
                "Usage: --probe ALSA_NAME or --capture ALSA_NAME RATE PERIOD");
        const juce::String name(argv[2]);
        std::unique_ptr<juce::AudioIODeviceType> type(juce::AudioIODeviceType::createAudioIODeviceType_ALSA());
        require(type != nullptr, "ALSA unavailable");
        type->scanForDevices();
        require(type->getDeviceNames(true).contains(name) && type->getDeviceNames(false).contains(name), "No matching duplex device");
        std::unique_ptr<juce::AudioIODevice> device(type->createDevice(name, name));
        require(device != nullptr, "Cannot create duplex device");
        if (probe)
        {
            for (int rate : { 44100, 48000, 96000, 44100, 96000, 48000 })
            {
                std::cout << "Opening " << rate << " Hz at 256 frames" << std::endl;
                openDuplex(*device, rate, 256);
                device->close();
            }
            return 0;
        }
        const auto rate = juce::String(argv[3]).getIntValue(), period = juce::String(argv[4]).getIntValue();
        require(rate >= 44100 && rate <= 96000 && period >= 64 && period <= 1024, "Invalid rate or period");
        char path[] = "/dev/shm/cyfrin-duplex-XXXXXX";
        require(mkdtemp(path) != nullptr, "Cannot create private test directory");
        const juce::File root(path);
        const auto cleanup = juce::ScopeGuard { [&] { root.deleteRecursively(); } };
        juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
        Processor processor;
        juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
        capture(processor, *device, root, rate, period, true);
        capture(processor, *device, root, rate, period, false);
        require(root.deleteRecursively(), "Cannot remove private test directory");
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
