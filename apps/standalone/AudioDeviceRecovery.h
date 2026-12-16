#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_data_structures/juce_data_structures.h>

#include <optional>

namespace cyfrin
{
/// Close an inactive device on the message thread so JUCE delivers its stop callback and keeps the last setup for retry.
void closeStoppedAudioDevice(juce::AudioDeviceManager& devices);

/// Mute the input control when the selected setup has no usable input channel. Return whether input remains available.
bool muteUnavailableInput(juce::AudioDeviceManager& devices, juce::Value& muteInput);

/// Reopens the standalone device setup and retains enough state for recovery after a failed change.
class AudioDeviceRecovery final
{
public:
    explicit AudioDeviceRecovery(juce::AudioDeviceManager& devices) : devices(devices) {}

    /// Attempt to reopen the current or saved device configuration and report any device error.
    juce::Result reconnect();

private:
    juce::AudioDeviceManager& devices;
    std::optional<juce::AudioDeviceManager::AudioDeviceSetup> retrySetup;
};
} // namespace cyfrin
