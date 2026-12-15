#include "features/neural-modeling/NamReampDevice.h"

namespace cyfrin
{
namespace
{
/// JUCE callbacks supply enabled channel buffers in ascending hardware-channel order.
juce::StringArray enabledChannels(const juce::BigInteger& enabled, const juce::StringArray& names)
{
    juce::StringArray result;
    for (int channel = enabled.findNextSetBit(0); channel >= 0; channel = enabled.findNextSetBit(channel + 1))
    {
        const auto number = juce::String(channel + 1);
        result.add(names[channel].isEmpty() ? "Channel " + number : number + "  " + names[channel]);
    }
    return result;
}

/// Read the backend's native count on the message thread. Callback timing estimates cannot establish a driver dropout.
int driverXRuns(juce::AudioDeviceManager& devices) noexcept
{
    const auto* device = devices.getCurrentAudioDevice();
    return device == nullptr ? -1 : device->getXRunCount();
}
} // namespace

NamReampDevice::NamReampDevice(juce::AudioDeviceManager& manager, NamReampTransport& capture,
                               std::function<juce::String()> canStart)
    : devices(manager), transport(capture), startGuard(std::move(canStart))
{
}

NamReampDevice::Routes NamReampDevice::routes() const
{
    Routes result;
    if (auto* device = devices.getCurrentAudioDevice(); device != nullptr && device->isPlaying())
    {
        result.deviceName = device->getName();
        result.rate = device->getCurrentSampleRate();
        result.inputs = enabledChannels(device->getActiveInputChannels(), device->getInputChannelNames());
        result.outputs = enabledChannels(device->getActiveOutputChannels(), device->getOutputChannelNames());
    }
    const juce::ScopedLock lock(devices.getAudioCallbackLock());
    result.revision = transport.deviceRevision();
    return result;
}

juce::String NamReampDevice::start(NamReampTake&& take, std::uint64_t revision, int input, int output, float gain)
{
    const auto current = routes();
    if (current.revision != revision || current.rate != take.source.rate
        || !juce::isPositiveAndBelow(input, current.inputs.size()) || !juce::isPositiveAndBelow(output, current.outputs.size()))
        return "Select the send and return again on a running 48 kHz device.";

    const juce::ScopedLock lock(devices.getAudioCallbackLock());
    // Validate again after taking the lock so a restart cannot arm a stale route.
    if (transport.deviceRevision() != revision)
        return "The audio device changed. Select the channels again.";
    if (const auto reason = startGuard(); reason.isNotEmpty())
        return reason;
    const auto baseline = driverXRuns(devices);
    if (!transport.start(std::move(take), input, output, gain))
        return "Could not start the hardware capture.";
    armedRevision = revision;
    driverXRunsAtArm = baseline;
    return {};
}

NamReampTransport::Progress NamReampDevice::progress() const
{
    const juce::ScopedLock lock(devices.getAudioCallbackLock());
    return transport.progress();
}

std::optional<NamReampDevice::CompletedTake> NamReampDevice::takeCompleted()
{
    std::optional<NamReampTake> finished;
    bool complete = false;
    int newXRuns = 0;
    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        complete = transport.progress().state == NamReampTransport::State::complete;
        // A reopened backend can reset the counter even when the audio finished before it was collected.
        if (complete && transport.deviceRevision() == armedRevision && driverXRunsAtArm >= 0)
        {
            const auto current = driverXRuns(devices);
            if (current > driverXRunsAtArm)
                newXRuns = current - driverXRunsAtArm;
        }
        finished = transport.takeFinished();
    }
    // Large buffers that were interrupted are freed after releasing the callback lock.
    if (!complete || !finished)
        return std::nullopt;
    return CompletedTake { std::move(*finished), newXRuns };
}

void NamReampDevice::cancel()
{
    std::optional<NamReampTake> discarded;
    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        transport.interrupt();
        discarded = transport.takeFinished();
    }
}
} // namespace cyfrin
