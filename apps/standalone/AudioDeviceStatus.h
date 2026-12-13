#pragma once

#include "apps/standalone/AudioDeviceRecovery.h"
#include "apps/standalone/InputNoiseMeasurement.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>

namespace cyfrin
{
class AudioDeviceStatus final : public juce::Component, private juce::Timer
{
public:
    static constexpr int panelHeight = 190;

    AudioDeviceStatus(juce::AudioDeviceManager& devices, juce::Value& muteInput,
                      InputNoiseMeasurement& noise, std::function<int()> rigLatency);
    ~AudioDeviceStatus() override;

    void resized() override;

private:
    void timerCallback() override;
    void reconnect();
    void measureNoise();
    void refreshNoise(bool hasInput);

    juce::AudioDeviceManager& devices;
    AudioDeviceRecovery recovery;
    juce::Value& muteInput;
    InputNoiseMeasurement& noise;
    const std::function<int()> rigLatency;
    const juce::AudioDeviceManager::LevelMeter::Ptr inputLevel;
    juce::Label guide, input, latency, dropouts;
    juce::Label recoveryStatus;
    juce::TextButton reconnectButton { "Reconnect audio" };
    juce::Label noiseStatus;
    juce::TextButton noiseButton { "Measure noise" };
    double noiseDeadline = 0.0;
};
} // namespace cyfrin
