#include "apps/standalone/AudioSetupControls.h"

#include "apps/plugin/Processor.h"

namespace cyfrin
{
namespace
{
constexpr int labelWidth = 146;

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
    setEnabled(processor != nullptr);
    refreshMonitoring();
}

void AudioSetupControls::refreshMonitoring()
{
    monitoring.setToggleState(processor != nullptr && processor->monitorMuted(), juce::dontSendNotification);
}

void AudioSetupControls::resized()
{
    auto area = getLocalBounds().reduced(0, 1);
    const auto rowHeight = area.getHeight() / 3;
    for (auto* control : { &inputTrim, &outputLevel })
    {
        auto row = area.removeFromTop(rowHeight);
        control->title.setBounds(row.removeFromLeft(labelWidth));
        control->slider.setBounds(row.reduced(5, 1));
    }
    monitoringLabel.setBounds(area.removeFromLeft(labelWidth));
    monitoring.setBounds(area.reduced(5, 1));
}
} // namespace cyfrin
