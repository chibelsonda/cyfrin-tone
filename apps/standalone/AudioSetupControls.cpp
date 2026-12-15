#include "apps/standalone/AudioSetupControls.h"

#include "apps/plugin/Processor.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr int labelWidth = 146;

float peakDb(InputGainCalibration::Reading reading)
{
    return juce::Decibels::gainToDecibels(reading.peak, -120.0f);
}

void configureGain(ui::StudioControl& control, const Parameter& parameter, Processor* processor,
                   const juce::String& label, const juce::String& tooltip)
{
    control.title.setText(label, juce::dontSendNotification);
    control.title.setJustificationType(juce::Justification::centredRight);
    control.title.removeColour(juce::Label::textColourId);
    control.title.setFont(juce::FontOptions(14.0f));
    control.slider.setTitle(label);
    control.slider.setTooltip(tooltip);
    control.slider.setSliderStyle(juce::Slider::LinearHorizontal);
    control.slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 82, 23);
    control.slider.setTextValueSuffix(" dB");
    if (processor != nullptr)
        control.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor->automation(), parameter.id, control.slider);
}
} // namespace

AudioSetupControls::AudioSetupControls(Processor* owner)
    : processor(owner), inputTrim(parameters[index(Param::input)]), outputLevel(parameters[index(Param::output)])
{
    configureGain(inputTrim, parameters[index(Param::input)], processor, "Rig input trim",
                  "Adjust the guitar signal after capture and before the rig. Use interface gain for input clipping.");
    configureGain(outputLevel, parameters[index(Param::output)], processor, "Rig output level",
                  "Adjust the processed guitar rig output.");
    for (auto* control : { &inputTrim, &outputLevel })
    {
        addAndMakeVisible(control->title);
        addAndMakeVisible(control->slider);
    }

    monitoringLabel.setText("Monitoring", juce::dontSendNotification);
    monitoringLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(monitoringLabel);
    monitoring.setTitle("Mute app playback");
    monitoring.setTooltip("Silence app playback while using direct monitoring on your interface. "
                          "Keep audio input enabled to continue processing and recording.");
    monitoring.onClick = [this]
    {
        if (processor != nullptr)
            processor->setMonitorMuted(monitoring.getToggleState());
        refreshMonitoring();
    };
    addAndMakeVisible(monitoring);
    calibrationHelp.setText("Click Measure input, then play your loudest notes and chords for 4 seconds.",
                            juce::dontSendNotification);
    measureInput.setTooltip("Measure the first active input before mute and rig gain.");
    applyTrim.setTooltip("Set the current rig's input trim to bring the measured peak near -12 dBFS.");
    measureInput.onClick = [this] { onMeasureInput(); };
    applyTrim.onClick = [this] { onApplyTrim(); };
    addAndMakeVisible(calibrationHelp);
    addAndMakeVisible(calibrationStatus);
    addAndMakeVisible(measureInput);
    addAndMakeVisible(applyTrim);
    setEnabled(processor != nullptr);
    refreshMonitoring();
}

void AudioSetupControls::refreshMonitoring()
{
    monitoring.setToggleState(processor != nullptr && processor->monitorMuted(), juce::dontSendNotification);
}

std::optional<float> AudioSetupControls::suggestedTrim(InputGainCalibration::Reading reading) const
{
    if (processor == nullptr || reading.state != InputGainCalibration::State::complete)
        return {};

    const auto range = inputTrim.slider.getNormalisableRange();
    const auto trim = InputGainCalibration::targetPeakDb - peakDb(reading);
    if (trim < range.start || trim > range.end)
        return {};
    return static_cast<float>(range.snapToLegalValue(trim));
}

void AudioSetupControls::refreshCalibration(InputGainCalibration::Reading reading, bool canMeasure)
{
    using State = InputGainCalibration::State;
    const auto trim = suggestedTrim(reading);
    const auto applied = trim && std::abs(*trim - inputTrim.slider.getValue()) < 0.001;
    juce::String status;
    switch (reading.state)
    {
        case State::idle:        status = "Guitar input calibration"; break;
        case State::measuring:   status = "Measuring guitar input. Keep playing."; break;
        case State::interrupted: status = "Measurement interrupted. Check the input and retry."; break;
        case State::tooQuiet:    status = "Signal too quiet. Check the guitar input and retry."; break;
        case State::tooHot:      status = "Input near clipping. Lower interface gain and retry."; break;
        case State::invalid:     status = "Invalid input readings. Check the interface."; break;
        case State::complete:
            status = "Guitar peak " + juce::String(peakDb(reading), 1) + " dBFS";
            if (trim)
                status += (applied ? "  |  Trim " : "  |  Suggested trim ")
                    + juce::String(*trim > 0.0f ? "+" : "") + juce::String(*trim, 1) + " dB";
            else
                status += "  |  Raise interface gain and retry";
            break;
    }
    calibrationStatus.setText(status, juce::dontSendNotification);
    measureInput.setEnabled(canMeasure && reading.state != State::measuring);
    applyTrim.setEnabled(canMeasure && trim.has_value() && !applied);
}

void AudioSetupControls::applyCalibration(InputGainCalibration::Reading reading)
{
    if (auto trim = suggestedTrim(reading))
    {
        if (auto* parameter = processor->automation().getParameter(parameters[index(Param::input)].id))
        {
            juce::ParameterAttachment attachment(*parameter, [](float) {});
            attachment.setValueAsCompleteGesture(*trim);
        }
    }
}

void AudioSetupControls::resized()
{
    auto area = getLocalBounds().reduced(0, 1);
    constexpr int rowHeight = 28;
    for (auto* control : { &inputTrim, &outputLevel })
    {
        auto row = area.removeFromTop(rowHeight);
        control->title.setBounds(row.removeFromLeft(labelWidth));
        control->slider.setBounds(row.reduced(5, 1));
    }
    auto monitorRow = area.removeFromTop(rowHeight);
    monitoringLabel.setBounds(monitorRow.removeFromLeft(labelWidth));
    monitoring.setBounds(monitorRow.reduced(5, 1));
    area.removeFromTop(8);
    calibrationHelp.setBounds(area.removeFromTop(34));
    calibrationStatus.setBounds(area.removeFromTop(24));
    auto actions = area.removeFromTop(30);
    applyTrim.setBounds(actions.removeFromRight(78));
    actions.removeFromRight(6);
    measureInput.setBounds(actions.removeFromRight(102));
}
} // namespace cyfrin
