#include "apps/standalone/AudioDeviceStatus.h"

#include <cmath>
#include <utility>

namespace cyfrin
{
namespace
{
juce::String milliseconds(int samples, double sampleRate)
{
    return juce::String(samples * 1000.0 / sampleRate, 1) + " ms";
}

juce::String monitoringLatency(juce::AudioIODevice& device, int rigSamples)
{
    const auto rate = device.getCurrentSampleRate();
    const auto input = device.getInputLatencyInSamples();
    const auto output = device.getOutputLatencyInSamples();
    if (rate <= 0.0)
        return "Monitoring latency unavailable";

    const auto dsp = "DSP latency " + milliseconds(rigSamples, rate);
    if (input < 0 || output < 0 || input + output == 0)
        return "Driver latency unavailable  |  " + dsp;
    return "Estimated monitoring latency " + milliseconds(input + output + rigSamples, rate) + "  |  " + dsp;
}

juce::String noiseDescription(InputNoiseMeasurement::Reading reading)
{
    using State = InputNoiseMeasurement::State;
    switch (reading.state)
    {
        case State::idle:        return "Guitar input noise floor";
        case State::measuring:   return "Measuring noise. Keep the strings quiet.";
        case State::interrupted: return "Measurement interrupted. Check the input and retry.";
        case State::clipped:     return "Input clipped. Lower interface gain and retry.";
        case State::invalid:     return "Invalid input readings. Check the interface.";
        case State::complete:
            if (reading.rms <= 1.0e-6)
                return "Noise floor at or below -120 dBFS RMS";
            return "Noise floor " + juce::String(20.0 * std::log10(reading.rms), 1) + " dBFS RMS";
    }
    return {};
}
} // namespace

AudioDeviceStatus::AudioDeviceStatus(juce::AudioDeviceManager& manager, juce::Value& muted,
                                     InputNoiseMeasurement& measurement, std::function<int()> readRigLatency)
    : devices(manager), recovery(manager), muteInput(muted), noise(measurement), rigLatency(std::move(readRigLatency)),
      inputLevel(manager.getInputLevelGetter())
{
    guide.setText("Choose the input and output, then play a note to check the signal. "
                  "Use computer playback on your interface to hear the processed rig.", juce::dontSendNotification);
    for (auto* label : { &guide, &input, &latency, &dropouts, &recoveryStatus, &noiseStatus })
        addAndMakeVisible(*label);
    reconnectButton.setTooltip("Reopen the interface. This ends an active take.");
    reconnectButton.onClick = [this] { reconnect(); };
    addAndMakeVisible(reconnectButton);
    noiseButton.setTooltip("Measure two seconds of guitar input before rig gain. Keep the strings quiet.");
    noiseButton.onClick = [this] { measureNoise(); };
    addAndMakeVisible(noiseButton);

    timerCallback();
    startTimerHz(8);
}

AudioDeviceStatus::~AudioDeviceStatus()
{
    stopTimer();
    const juce::ScopedLock lock(devices.getAudioCallbackLock());
    noise.cancel();
}

void AudioDeviceStatus::resized()
{
    auto area = getLocalBounds().reduced(10, 4);
    guide.setBounds(area.removeFromTop(42));
    input.setBounds(area.removeFromTop(22));
    latency.setBounds(area.removeFromTop(22));
    dropouts.setBounds(area.removeFromTop(22));
    auto actions = area.removeFromBottom(30);
    reconnectButton.setBounds(actions.removeFromRight(132));
    recoveryStatus.setBounds(actions);
    area.removeFromBottom(4);
    auto measurement = area.removeFromBottom(30);
    noiseButton.setBounds(measurement.removeFromRight(132));
    noiseStatus.setBounds(measurement);
}

void AudioDeviceStatus::reconnect()
{
    const auto result = recovery.reconnect();
    recoveryStatus.setText(result.wasOk() ? "Audio reconnected" : "", juce::dontSendNotification);
    timerCallback();
    if (result.failed())
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::NoIcon,
                                              "Audio reconnect", result.getErrorMessage(), {}, this);
}

void AudioDeviceStatus::measureNoise()
{
    auto* device = devices.getCurrentAudioDevice();
    if (device == nullptr || !device->isPlaying() || device->getActiveInputChannels().isZero())
        return;

    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        noise.start();
    }
    constexpr auto graceMilliseconds = 2000;
    noiseDeadline = juce::Time::getMillisecondCounterHiRes()
        + InputNoiseMeasurement::durationSeconds * 1000 + graceMilliseconds;
    refreshNoise(true);
}

void AudioDeviceStatus::refreshNoise(bool hasInput)
{
    using State = InputNoiseMeasurement::State;
    const auto now = juce::Time::getMillisecondCounterHiRes();
    InputNoiseMeasurement::Reading reading;
    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        reading = noise.reading();
        if (!hasInput || (reading.state == State::measuring && now >= noiseDeadline))
        {
            noise.interrupt();
            reading = noise.reading();
        }
    }
    noiseStatus.setText(noiseDescription(reading), juce::dontSendNotification);
    noiseButton.setEnabled(hasInput && reading.state != State::measuring);
}

void AudioDeviceStatus::timerCallback()
{
    auto* device = devices.getCurrentAudioDevice();
    if (device == nullptr || !device->isPlaying())
    {
        input.setText("Audio stopped. Reconnect your interface and retry.", juce::dontSendNotification);
        latency.setText({}, juce::dontSendNotification);
        dropouts.setText({}, juce::dontSendNotification);
        recoveryStatus.setText({}, juce::dontSendNotification);
        refreshNoise(false);
        return;
    }

    const bool hasInput = !device->getActiveInputChannels().isZero();
    const bool hasOutput = !device->getActiveOutputChannels().isZero();
    const auto detected = inputLevel->getCurrentLevel() >= 0.001;
    juce::String signal = hasInput ? (detected ? "Input signal detected" : "Waiting for input signal")
                                  : "No input channel selected";
    if (hasInput && static_cast<bool>(muteInput.getValue()))
        signal += "  |  Input muted";
    input.setText(signal, juce::dontSendNotification);
    refreshNoise(hasInput);

    if (!hasOutput)
        latency.setText("No output channel selected", juce::dontSendNotification);
    else
        latency.setText(hasInput ? monitoringLatency(*device, rigLatency()) : juce::String {}, juce::dontSendNotification);

#if JUCE_WINDOWS
    // JUCE 8.0.12's Windows backends publish non-atomic driver counters.
    dropouts.setText("Driver dropout monitoring unavailable", juce::dontSendNotification);
#else
    const auto driverXRuns = device->getXRunCount();
    const auto status = driverXRuns >= 0 ? "Driver overruns and underruns " + juce::String(driverXRuns)
                                       : "Callback overruns (estimated) " + juce::String(devices.getXRunCount());
    dropouts.setText(status, juce::dontSendNotification);
#endif
}
} // namespace cyfrin
