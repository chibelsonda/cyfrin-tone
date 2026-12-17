#include "apps/standalone/AudioDeviceStatus.h"

#include "apps/plugin/Processor.h"
#include "features/recorder/Recorder.h"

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

/// The diagnostic pulse bypasses the rig. Add its DSP delay once to the current hardware round trip.
juce::String monitoringLatency(juce::AudioIODevice& device, const juce::AudioProcessor* processor)
{
    const auto rate = device.getCurrentSampleRate();
    const auto input = device.getInputLatencyInSamples();
    const auto output = device.getOutputLatencyInSamples();
    if (rate <= 0.0)
        return "Monitoring latency unavailable";

    const auto rigSamples = processor != nullptr ? processor->getLatencySamples() : 0;
    const auto dsp = "DSP latency " + milliseconds(rigSamples, rate);
    if (const auto* rig = dynamic_cast<const Processor*>(processor))
        if (const auto measured = rig->measuredLoopbackFrames(juce::roundToInt(rate)); measured > 0)
            return "Loopback + DSP " + milliseconds(measured + rigSamples, rate) + "  |  " + dsp;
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

void showPeak(juce::Label& label, const juce::String& direction, bool hasChannels, AudioPeakHold::Reading reading,
              const juce::String& clipAdvice)
{
    const auto level = reading.peak < 1.0e-6f       ? juce::String("-inf")
                     : reading.peak >= AudioPeakHold::clipLevel && reading.peak < 1.0f
                         ? juce::String("0.0")
                         : juce::String(20.0 * std::log10(reading.peak), 1);
    auto text = direction + " peak  " + level + " dBFS";
    if (reading.clipped)
        text += "  |  CLIP  " + clipAdvice;
    label.setText(hasChannels ? text : juce::String {}, juce::dontSendNotification);
    label.setColour(juce::Label::textColourId,
                    hasChannels && reading.clipped ? juce::Colour(0xffffa080)
                                                   : label.getLookAndFeel().findColour(juce::Label::textColourId));
}

bool recordingTake(juce::AudioProcessor* processor)
{
    auto* engine = dynamic_cast<Processor*>(processor);
    auto* recorder = engine != nullptr ? engine->standaloneRecorder() : nullptr;
    if (recorder == nullptr)
        return false;
    using State = Recorder::State;
    const auto state = recorder->state();
    return state == State::opening || state == State::countingIn || state == State::preRolling
        || state == State::recording || state == State::paused;
}

juce::String loopbackDescription(AudioLoopbackMeasurement::Result result)
{
    using Outcome = AudioLoopbackMeasurement::Outcome;
    switch (result.outcome)
    {
        case Outcome::measured:
            return "Measured loopback " + milliseconds(result.delayFrames, result.sampleRate)
                + " (" + juce::String(result.delayFrames) + " samples)";
        case Outcome::noReturn:  return "No return. Check the loopback cable and channels.";
        case Outcome::ambiguous: return "Multiple returns. Turn off direct monitoring.";
        case Outcome::clipped:   return "Return clipped. Lower the interface input gain.";
        case Outcome::invalid:   return "Invalid return. Check the audio interface.";
    }
    return {};
}
} // namespace

AudioDeviceStatus::AudioDeviceStatus(juce::AudioDeviceManager& manager, juce::Value& muted,
                                     InputNoiseMeasurement& measurement, InputGainCalibration& inputCalibration,
                                     AudioPeakHold& peakHold,
                                     AudioLoopbackMeasurement& loopbackMeasurement,
                                     std::function<juce::AudioProcessor*()> readProcessor)
    : devices(manager), recovery(manager), muteInput(muted), noise(measurement), calibration(inputCalibration), peaks(peakHold),
      loopback(loopbackMeasurement), processor(std::move(readProcessor)),
      inputLevel(manager.getInputLevelGetter()), setupControls(dynamic_cast<Processor*>(processor()))
{
    guide.setText("Choose the input and output, then play a note to check the signal. "
                  "Use computer playback on your interface to hear the processed rig.", juce::dontSendNotification);
    loopbackGuide.setText("For loopback, connect the first enabled line output to the first enabled line input. "
                         "Turn off hardware direct monitoring.", juce::dontSendNotification);
    for (auto* label : { &guide, &input, &inputPeak, &outputPeak })
        addAndMakeVisible(*label);
    for (auto* label : { &latency, &dropouts, &recoveryStatus, &noiseStatus, &loopbackGuide, &loopbackStatus })
        diagnostics.addAndMakeVisible(*label);
    inputPeak.setTooltip("Highest enabled input peak before mute and rig gain. Peaks and clipping hold for two seconds.");
    outputPeak.setTooltip("Highest app playback peak before the driver. Peaks and clipping hold for two seconds.");
    setupControls.onMeasureInput = [this] { measureInput(); };
    setupControls.onApplyTrim = [this] { applyInputTrim(); };
    addAndMakeVisible(setupControls);
    reconnectButton.setTooltip("Reopen the interface. This ends an active take.");
    reconnectButton.onClick = [this] { reconnect(); };
    diagnostics.addAndMakeVisible(reconnectButton);
    noiseButton.setTooltip("Measure two seconds of guitar input before rig gain. Keep the strings quiet.");
    noiseButton.onClick = [this] { measureNoise(); };
    diagnostics.addAndMakeVisible(noiseButton);
    loopbackButton.setTooltip("Measure the interface's round trip with a brief test signal. App playback pauses during the test.");
    loopbackButton.onClick = [this] { measureLoopback(); };
    diagnostics.addAndMakeVisible(loopbackButton);

    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        peaks.setEnabled(true);
    }
    timerCallback();
    startTimerHz(8);
}

AudioDeviceStatus::~AudioDeviceStatus()
{
    stopTimer();
    const juce::ScopedLock lock(devices.getAudioCallbackLock());
    noise.cancel();
    calibration.cancel();
    peaks.setEnabled(false);
    loopback.interrupt();
}

void AudioDeviceStatus::resized()
{
    auto area = getLocalBounds().reduced(14, 12);
    guide.setBounds(area.removeFromTop(42));
    input.setBounds(area.removeFromTop(22));
    inputPeak.setBounds(area.removeFromTop(22));
    outputPeak.setBounds(area.removeFromTop(22));
    area.removeFromTop(8);
    setupControls.setBounds(area.removeFromTop(AudioSetupControls::panelHeight));
}

void AudioDeviceStatus::DiagnosticsPage::resized()
{
    auto area = getLocalBounds().reduced(14, 12);
    owner.latency.setBounds(area.removeFromTop(28));
    owner.dropouts.setBounds(area.removeFromTop(24));
    area.removeFromTop(12);
    owner.loopbackGuide.setBounds(area.removeFromTop(42));
    const auto placeAction = [&](juce::Label& status, juce::TextButton& action)
    {
        auto row = area.removeFromTop(32);
        action.setBounds(row.removeFromRight(132));
        row.removeFromRight(8);
        status.setBounds(row);
        area.removeFromTop(6);
    };
    placeAction(owner.loopbackStatus, owner.loopbackButton);
    placeAction(owner.noiseStatus, owner.noiseButton);
    placeAction(owner.recoveryStatus, owner.reconnectButton);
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
        if (loopback.active() || calibration.reading().state == InputGainCalibration::State::measuring)
            return;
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
    bool busy;
    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        reading = noise.reading();
        if (!hasInput || (reading.state == State::measuring && now >= noiseDeadline))
        {
            noise.interrupt();
            reading = noise.reading();
        }
        busy = loopback.active() || calibration.reading().state == InputGainCalibration::State::measuring;
    }
    noiseStatus.setText(noiseDescription(reading), juce::dontSendNotification);
    noiseButton.setEnabled(hasInput && reading.state != State::measuring && !busy);
}

void AudioDeviceStatus::measureInput()
{
    const auto hasInput = muteUnavailableInput(devices, muteInput);
    if (!hasInput)
        return;

    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        if (loopback.active() || noise.reading().state == InputNoiseMeasurement::State::measuring)
            return;
        calibration.start();
    }
    constexpr auto graceMilliseconds = 2000;
    calibrationDeadline = juce::Time::getMillisecondCounterHiRes()
        + InputGainCalibration::durationSeconds * 1000 + graceMilliseconds;
    refreshCalibration(hasInput);
}

void AudioDeviceStatus::applyInputTrim()
{
    InputGainCalibration::Reading reading;
    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        reading = calibration.reading();
    }
    setupControls.applyCalibration(reading);
    timerCallback();
}

void AudioDeviceStatus::refreshCalibration(bool hasInput)
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    InputGainCalibration::Reading reading;
    bool busy;
    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        if (!hasInput || (calibration.reading().state == InputGainCalibration::State::measuring
                          && now >= calibrationDeadline))
            calibration.interrupt();
        reading = calibration.reading();
        busy = loopback.active() || noise.reading().state == InputNoiseMeasurement::State::measuring;
    }
    setupControls.refreshCalibration(reading, hasInput && !busy);
}

void AudioDeviceStatus::refreshPeaks(bool hasInput, bool hasOutput)
{
    AudioPeakHold::Reading captured, playback;
    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        captured = peaks.input();
        playback = peaks.output();
    }

    showPeak(inputPeak, "Input", hasInput, captured, "Lower interface gain");
    showPeak(outputPeak, "Output", hasOutput, playback, "Lower app output level");
}

void AudioDeviceStatus::measureLoopback()
{
    bool canceled;
    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        canceled = loopback.active();
        if (canceled)
            loopback.interrupt();
        else if (noise.reading().state == InputNoiseMeasurement::State::measuring
                 || calibration.reading().state == InputGainCalibration::State::measuring)
            return;
    }
    if (!canceled)
    {
        auto* device = devices.getCurrentAudioDevice();
        if (device == nullptr || !device->isPlaying() || device->getActiveInputChannels().isZero()
            || device->getActiveOutputChannels().isZero() || !static_cast<bool>(muteInput.getValue())
            || recordingTake(processor()))
            return;

        auto capture = AudioLoopbackMeasurement::prepare(device->getCurrentSampleRate());
        if (!capture)
            return;
        if (auto* activeProcessor = dynamic_cast<Processor*>(processor()))
            activeProcessor->setMeasuredLoopbackFrames(0, 0);
        loopbackDeadline = juce::Time::getMillisecondCounterHiRes() + 2500.0;
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        loopback.start(std::move(*capture));
    }
    timerCallback();
}

void AudioDeviceStatus::refreshLoopback(bool hasChannels)
{
    using State = AudioLoopbackMeasurement::State;
    const auto muted = static_cast<bool>(muteInput.getValue());
    const auto takeActive = recordingTake(processor());
    const auto now = juce::Time::getMillisecondCounterHiRes();
    State state;
    bool measuringInput;
    std::optional<AudioLoopbackMeasurement::Capture> capture;
    {
        const juce::ScopedLock lock(devices.getAudioCallbackLock());
        if (!hasChannels || (loopback.active() && (!muted || takeActive || now >= loopbackDeadline)))
            loopback.interrupt();
        capture = loopback.takeCapture();
        state = loopback.state();
        measuringInput = noise.reading().state == InputNoiseMeasurement::State::measuring
            || calibration.reading().state == InputGainCalibration::State::measuring;
    }
    if (capture)
    {
        measuredLoopback = AudioLoopbackMeasurement::analyse(*capture);
        if (auto* activeProcessor = dynamic_cast<Processor*>(processor()))
            activeProcessor->setMeasuredLoopbackFrames(
                measuredLoopback.outcome == AudioLoopbackMeasurement::Outcome::measured ? measuredLoopback.delayFrames : 0,
                juce::roundToInt(measuredLoopback.sampleRate));
    }

    auto text = juce::String("Interface round-trip latency");
    if (state == State::finished)
        text = loopbackDescription(measuredLoopback);
    else if (state == State::measuring)
        text = "Measuring interface loopback...";
    else if (!hasChannels)
        text = "Select an input and output to measure loopback.";
    else if (!muted)
        text = "Mute audio input to measure loopback.";
    else if (takeActive)
        text = "Finish the recording to measure loopback.";
    else if (state == State::interrupted)
        text = "Loopback interrupted. Ready to retry.";
    const auto running = state == State::measuring;
    loopbackStatus.setText(text, juce::dontSendNotification);
    loopbackButton.setButtonText(running ? "Cancel" : "Measure loopback");
    loopbackButton.setEnabled(running || (hasChannels && muted && !takeActive && !measuringInput));
}

void AudioDeviceStatus::timerCallback()
{
    setupControls.refreshMonitoring();
    const auto hasInput = muteUnavailableInput(devices, muteInput);
    if (onInputAvailability)
        onInputAvailability(hasInput);

    auto* device = devices.getCurrentAudioDevice();
    if (device == nullptr || !device->isPlaying())
    {
        input.setText("Audio stopped. Reconnect your interface and retry.", juce::dontSendNotification);
        latency.setText({}, juce::dontSendNotification);
        dropouts.setText({}, juce::dontSendNotification);
        recoveryStatus.setText({}, juce::dontSendNotification);
        refreshPeaks(false, false);
        refreshCalibration(false);
        refreshNoise(false);
        refreshLoopback(false);
        return;
    }

    const bool hasOutput = !device->getActiveOutputChannels().isZero();
    const auto detected = inputLevel->getCurrentLevel() >= 0.001;
    juce::String signal = hasInput ? (detected ? "Input signal detected" : "Waiting for input signal")
                                  : "No input channel selected";
    if (hasInput && static_cast<bool>(muteInput.getValue()))
        signal += "  |  Input muted";
    input.setText(signal, juce::dontSendNotification);
    refreshPeaks(hasInput, hasOutput);
    refreshCalibration(hasInput);
    refreshNoise(hasInput);
    refreshLoopback(hasInput && hasOutput);

    if (!hasOutput)
        latency.setText("No output channel selected", juce::dontSendNotification);
    else
        latency.setText(hasInput ? monitoringLatency(*device, processor()) : juce::String {}, juce::dontSendNotification);

    const auto driverXRuns = device->getXRunCount();
    const auto status = driverXRuns >= 0 ? "Driver overruns and underruns " + juce::String(driverXRuns)
                                       : "Callback overruns (estimated) " + juce::String(devices.getXRunCount());
    dropouts.setText(status, juce::dontSendNotification);
}
} // namespace cyfrin
