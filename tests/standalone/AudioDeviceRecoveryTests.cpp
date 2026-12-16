#include "apps/standalone/AudioDeviceRecovery.h"

#include <stdexcept>
#include <utility>

namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

constexpr auto driver = "Test audio";
constexpr auto interfaceName = "USB interface";
constexpr auto fallbackName = "Fallback device";

class TestDevice final : public juce::AudioIODevice
{
public:
    TestDevice(const juce::String& name, bool busy) : AudioIODevice(name, driver), unavailable(busy) {}

    juce::StringArray getInputChannelNames() override { return { "In 1", "In 2" }; }
    juce::StringArray getOutputChannelNames() override { return { "Out 1", "Out 2", "Out 3", "Out 4" }; }
    juce::Array<double> getAvailableSampleRates() override { return { 44100.0, 48000.0 }; }
    juce::Array<int> getAvailableBufferSizes() override { return { 128, 256 }; }
    int getDefaultBufferSize() override { return 128; }

    juce::String open(const juce::BigInteger& input, const juce::BigInteger& output, double rate, int size) override
    {
        if (unavailable)
            return "Interface is busy";
        inputs = input;
        outputs = output;
        sampleRate = rate;
        bufferSize = size;
        opened = true;
        return {};
    }

    void start(juce::AudioIODeviceCallback* client) override
    {
        callback = client;
        streamRunning = callback != nullptr;
        if (callback != nullptr)
            callback->audioDeviceAboutToStart(this);
    }

    void stop() override
    {
        streamRunning = false;
        if (auto* client = std::exchange(callback, nullptr))
            client->audioDeviceStopped();
    }

    /// Simulate a backend exiting with its client still attached.
    void loseStream() { streamRunning = false; }

    void close() override { stop(); opened = false; }
    bool isOpen() override { return opened; }
    bool isPlaying() override { return streamRunning; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return bufferSize; }
    double getCurrentSampleRate() override { return sampleRate; }
    int getCurrentBitDepth() override { return 24; }
    juce::BigInteger getActiveOutputChannels() const override { return outputs; }
    juce::BigInteger getActiveInputChannels() const override { return inputs; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }

private:
    const bool unavailable;
    bool opened = false;
    bool streamRunning = false;
    juce::AudioIODeviceCallback* callback = nullptr;
    juce::BigInteger inputs, outputs;
    double sampleRate = 0.0;
    int bufferSize = 0;
};

class TestDriver final : public juce::AudioIODeviceType
{
public:
    TestDriver() : AudioIODeviceType(driver) {}
    void scanForDevices() override
    {
        available = connected ? juce::StringArray { interfaceName, fallbackName } : juce::StringArray { fallbackName };
    }
    juce::StringArray getDeviceNames(bool) const override { return available; }
    int getDefaultDeviceIndex(bool) const override { return 0; }
    int getIndexOfDevice(juce::AudioIODevice* device, bool) const override { return available.indexOf(device->getName()); }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice(const juce::String& output, const juce::String& input) override
    {
        const auto name = output.isNotEmpty() ? output : input;
        return new TestDevice(name, name == interfaceName && busy);
    }

    bool connected = true, busy = false;

private:
    juce::StringArray available;
};

/// Count the lifecycle notifications a standalone processing client receives from the device manager.
class DeviceLifecycle final : public juce::AudioIODeviceCallback
{
public:
    void audioDeviceAboutToStart(juce::AudioIODevice*) override { ++starts; }
    void audioDeviceStopped() override { ++stops; }
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const*, int, int,
                                          const juce::AudioIODeviceCallbackContext&) override {}

    int starts = 0, stops = 0;
};

/// Verify a backend that exits silently still stops its client exactly once and retains the configured route.
void verifyLostStream(juce::AudioDeviceManager& devices, TestDriver& hardware)
{
    const auto expected = devices.getAudioDeviceSetup();
    DeviceLifecycle client;
    devices.addAudioCallback(&client);
    const juce::ScopeGuard remove { [&] { devices.removeAudioCallback(&client); } };
    auto* device = static_cast<TestDevice*>(devices.getCurrentAudioDevice());
    expect(client.starts == 1 && device != nullptr, "Adding a client did not start the expected setup");
    cyfrin::closeStoppedAudioDevice(devices);
    expect(devices.getCurrentAudioDevice() == device && client.stops == 0, "Polling closed a running stream");

    hardware.connected = false;
    device->loseStream();
    cyfrin::closeStoppedAudioDevice(devices);
    cyfrin::closeStoppedAudioDevice(devices);
    expect(devices.getCurrentAudioDevice() == nullptr && client.stops == 1 && devices.getAudioDeviceSetup() == expected,
           "A lost stream did not stop the client once or retain the configured setup");

    cyfrin::AudioDeviceRecovery recovery(devices);
    expect(recovery.reconnect().failed() && client.starts == 1, "The unavailable interface was started");
    hardware.connected = true;
    expect(recovery.reconnect().wasOk() && client.starts == 2 && devices.getAudioDeviceSetup() == expected,
           "The returning interface did not restart the client with its saved channels and rate");
}
} // namespace

void runAudioDeviceRecoveryTests()
{
    juce::AudioDeviceManager devices;
    auto mock = std::make_unique<TestDriver>();
    auto* hardware = mock.get();
    devices.addAudioDeviceType(std::move(mock));
    expect(devices.initialise(1, 2, nullptr, false).isEmpty(), "Unable to initialise the test driver");

    auto preferred = devices.getAudioDeviceSetup();
    preferred.inputDeviceName = preferred.outputDeviceName = interfaceName;
    preferred.sampleRate = 48000.0;
    preferred.bufferSize = 256;
    preferred.useDefaultInputChannels = preferred.useDefaultOutputChannels = false;
    preferred.inputChannels = 0b10;
    preferred.outputChannels = 0b1100;
    expect(devices.setAudioDeviceSetup(preferred, true).isEmpty(), "Could not save the preferred interface");

    auto fallback = preferred;
    fallback.inputDeviceName = fallback.outputDeviceName = fallbackName;
    fallback.sampleRate = 44100.0;
    fallback.bufferSize = 128;
    expect(devices.setAudioDeviceSetup(fallback, false).isEmpty(), "Could not open the fallback interface");

    cyfrin::AudioDeviceRecovery recovery(devices);
    hardware->connected = false;
    auto* runningFallback = devices.getCurrentAudioDevice();
    auto result = recovery.reconnect();
    expect(result.failed() && result.getErrorMessage().contains(interfaceName)
               && devices.getCurrentAudioDevice() == runningFallback && runningFallback->isPlaying(),
           "An absent interface interrupted playback on the fallback");

    hardware->connected = hardware->busy = true;
    result = recovery.reconnect();
    expect(result.failed() && result.getErrorMessage() == "Interface is busy" && devices.getAudioDeviceSetup() == fallback
               && devices.getCurrentAudioDevice() != nullptr && devices.getCurrentAudioDevice()->isPlaying(),
           "A failed reopen did not restore the fallback");

    hardware->busy = false;
    expect(recovery.reconnect().wasOk() && devices.getAudioDeviceSetup() == preferred,
           "Returning interface did not recover its saved rate, buffer and channels");
    verifyLostStream(devices, *hardware);
    devices.getCurrentAudioDevice()->stop();
    expect(recovery.reconnect().wasOk() && devices.getCurrentAudioDevice()->isPlaying()
               && devices.getAudioDeviceSetup() == preferred,
           "Reconnect left the previously stopped stream inactive");

    expect(devices.initialiseWithDefaultDevices(1, 2).isEmpty() && devices.createStateXml() == nullptr,
           "Could not create an implicit default setup");
    const auto implicit = devices.getAudioDeviceSetup();
    hardware->busy = true;
    expect(recovery.reconnect().failed() && devices.getCurrentAudioDevice() == nullptr,
           "Reopen reported success for a busy implicit default device");
    hardware->busy = false;
    expect(recovery.reconnect().wasOk() && devices.getAudioDeviceSetup() == implicit,
           "Retry lost the implicit default setup after an open failure");

    juce::Value muted(false);
    expect(cyfrin::muteUnavailableInput(devices, muted) && !static_cast<bool>(muted.getValue()),
           "The input was muted while the interface was running with an active input");
    auto playbackOnly = implicit;
    playbackOnly.inputDeviceName.clear();
    playbackOnly.inputChannels.clear();
    expect(devices.setAudioDeviceSetup(playbackOnly, false).isEmpty(), "Could not open a playback-only device");
    expect(!cyfrin::muteUnavailableInput(devices, muted) && static_cast<bool>(muted.getValue())
               && devices.getCurrentAudioDevice()->isPlaying(),
           "Missing input did not mute the input while playback continued");

    expect(devices.setAudioDeviceSetup(implicit, false).isEmpty(), "Could not restore the input device");
    expect(cyfrin::muteUnavailableInput(devices, muted) && static_cast<bool>(muted.getValue()),
           "Returning input automatically unmuted the interface");
    muted.setValue(false);
    expect(cyfrin::muteUnavailableInput(devices, muted) && !static_cast<bool>(muted.getValue()),
           "The restored input could not be unmuted");

    devices.closeAudioDevice();
    expect(!cyfrin::muteUnavailableInput(devices, muted) && static_cast<bool>(muted.getValue()),
           "A stopped audio device left the input unmuted");
}
