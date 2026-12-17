#pragma once

#include "apps/standalone/AudioDeviceRecovery.h"
#include "apps/standalone/AudioLoopbackMeasurement.h"
#include "apps/standalone/AudioPeakHold.h"
#include "apps/standalone/AudioSetupControls.h"
#include "apps/standalone/InputNoiseMeasurement.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>

namespace cyfrin
{
/// Standalone levels and diagnostics pages that read the current device and measurement state on the message thread.
class AudioDeviceStatus final : public juce::Component, private juce::Timer
{
public:
    AudioDeviceStatus(juce::AudioDeviceManager& devices, juce::Value& muteInput,
                      InputNoiseMeasurement& noise, InputGainCalibration& calibration,
                      AudioPeakHold& peaks, AudioLoopbackMeasurement& loopback,
                      std::function<juce::AudioProcessor*()> processor);
    ~AudioDeviceStatus() override;

    static constexpr int levelsHeight = 140 + AudioSetupControls::panelHeight;
    juce::Component& diagnosticsPage() noexcept { return diagnostics; }
    void resized() override;
    std::function<void(bool)> onInputAvailability;

private:
    class DiagnosticsPage final : public juce::Component
    {
    public:
        explicit DiagnosticsPage(AudioDeviceStatus& status) : owner(status) {}
        void resized() override;

    private:
        AudioDeviceStatus& owner;
    };

    /// Refresh the diagnostics on the message thread, preferring the current device's loopback result.
    void timerCallback() override;
    void reconnect();
    void measureNoise();
    void refreshNoise(bool hasInput);
    /// Arm the raw guitar measurement unless a competing diagnostic owns the input.
    void measureInput();
    /// Snapshot the reading under the callback lock, then notify the host outside the lock.
    void applyInputTrim();
    /// Interrupt a stale measurement and update the Levels controls from a copied reading.
    void refreshCalibration(bool hasInput);
    void refreshPeaks(bool hasInput, bool hasOutput);
    void measureLoopback();
    void refreshLoopback(bool hasChannels);

    juce::AudioDeviceManager& devices;
    AudioDeviceRecovery recovery;
    juce::Value& muteInput;
    InputNoiseMeasurement& noise;
    InputGainCalibration& calibration;
    AudioPeakHold& peaks;
    AudioLoopbackMeasurement& loopback;
    const std::function<juce::AudioProcessor*()> processor;
    const juce::AudioDeviceManager::LevelMeter::Ptr inputLevel;
    AudioSetupControls setupControls;
    juce::Label guide, input, inputPeak, outputPeak, latency, dropouts;
    juce::Label recoveryStatus;
    juce::TextButton reconnectButton { "Reconnect audio" };
    juce::Label noiseStatus;
    juce::TextButton noiseButton { "Measure noise" };
    juce::Label loopbackGuide, loopbackStatus;
    juce::TextButton loopbackButton { "Measure loopback" };
    AudioLoopbackMeasurement::Result measuredLoopback;
    double noiseDeadline = 0.0, calibrationDeadline = 0.0, loopbackDeadline = 0.0;
    DiagnosticsPage diagnostics { *this };
};
} // namespace cyfrin
