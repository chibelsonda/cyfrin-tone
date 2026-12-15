#pragma once

#include "features/neural-modeling/NamReampTransport.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <functional>

namespace cyfrin
{
/// Message-thread bridge to the standalone device. The window owns the callback and clears its editor before this bridge is destroyed.
class NamReampDevice final
{
public:
    /// Active channel labels in callback order and the revision used to reject stale selections.
    struct Routes
    {
        juce::String deviceName;
        juce::StringArray inputs, outputs;
        std::uint64_t revision = 0;
        double rate = 0.0;
    };

    /// Completed audio and new overruns or underruns reported by the device during the send.
    struct CompletedTake
    {
        NamReampTake audio;
        int driverXRuns = 0; ///< Zero when the device reports no new events or has no native counter.
    };

    /// Borrow the device and transport for this window. The start guard returns an empty string when a send is permitted.
    NamReampDevice(juce::AudioDeviceManager& devices, NamReampTransport& transport,
                   std::function<juce::String()> canStart);
    /// Describe the current device without modifying its settings.
    Routes routes() const;
    /**
     * @brief Validate the route and start guard, snapshot the native counter, and hand the buffers to the callback.
     * @param take Prepared mono source and equally sized return storage at 48 kHz.
     * @param revision Device revision from the route selection.
     * @param input Zero-based index in the enabled callback inputs.
     * @param output Zero-based index in the enabled callback outputs.
     * @param gain Linear send gain in (0, 1].
     * @return An empty string on success, or a message explaining why the send was refused.
     */
    juce::String start(NamReampTake&& take, std::uint64_t revision, int input, int output, float gain);
    /// Report progress without moving the audio buffers.
    NamReampTransport::Progress progress() const;
    /// Retrieve a complete take and sample the same device's native counter. Discard interrupted buffers.
    std::optional<CompletedTake> takeCompleted();
    /// Interrupt the current send and discard any retained device buffers on the message thread.
    void cancel();

private:
    juce::AudioDeviceManager& devices;
    NamReampTransport& transport;
    std::function<juce::String()> startGuard;
    std::uint64_t armedRevision = 0;
    int driverXRunsAtArm = -1; ///< Message-thread snapshot. A negative count means the backend has no counter.
};
} // namespace cyfrin
