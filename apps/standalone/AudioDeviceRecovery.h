#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_data_structures/juce_data_structures.h>

#include <optional>

namespace cyfrin
{
bool muteUnavailableInput(juce::AudioDeviceManager& devices, juce::Value& muteInput);

class AudioDeviceRecovery final
{
public:
    explicit AudioDeviceRecovery(juce::AudioDeviceManager& devices) : devices(devices) {}

    juce::Result reconnect();

private:
    juce::AudioDeviceManager& devices;
    std::optional<juce::AudioDeviceManager::AudioDeviceSetup> retrySetup;
};
} // namespace cyfrin
