#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <optional>

namespace cyfrin
{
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
