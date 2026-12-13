#include "ui/components/MonitorView.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
namespace
{
void drawMeter(Graphics& graphics, Rectangle<int> area, float peak, float rms)
{
    const auto peakDb = juce::Decibels::gainToDecibels(peak, -90.0f);
    const auto rmsDb = juce::Decibels::gainToDecibels(rms, -90.0f);
    auto value = (peakDb > -90.0f ? String(peakDb, 1) : String::fromUTF8("−∞")) + " dBFS";
    const auto clipping = peak >= 1.0f;
    if (clipping)
        value = "CLIP  " + value;
    drawText(graphics, value, area.removeFromBottom(16), 10, clipping ? Colour(0xfff08973) : secondary,
             juce::Justification::centredRight);

    constexpr int segmentCount = 15;
    const auto rail = area.withSizeKeepingCentre(area.getWidth(), 9).toFloat();
    const auto step = rail.getWidth() / static_cast<float>(segmentCount);
    for (auto i = 0; i < segmentCount; ++i)
    {
        const auto floorDb = -60.0f + 60.0f * static_cast<float>(i) / static_cast<float>(segmentCount);
        const auto level = rmsDb > floorDb ? (floorDb >= -12.0f ? accent : green) : peakDb > floorDb ? accent : inactive;
        graphics.setColour(clipping && i == segmentCount - 1 ? Colour(0xfff08973) : level);
        graphics.fillRoundedRectangle(rail.withX(rail.getX() + static_cast<float>(i) * step)
                                             .withWidth(std::max(0.0f, step - 2)), 1.4f);
    }
}
} // namespace

MonitorView::MonitorView(Processor& owner)
    : input(parameters[index(Param::input)]), output(parameters[index(Param::output)])
{
    for (auto* knob : { &input, &output })
    {
        addAndMakeVisible(knob->title);
        addAndMakeVisible(knob->slider);
    }
    input.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        owner.automation(), parameters[index(Param::input)].id, input.slider);
    output.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        owner.automation(), parameters[index(Param::output)].id, output.slider);

    cleanBlend.setTitle("Clean blend, percent processed rig");
    cleanBlend.setTooltip("Blend the dry guitar with the processed rig. 0% rig is fully clean. Double-click to reset.");
    cleanBlend.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 20);
    cleanBlend.setColour(juce::Slider::trackColourId, accent.withAlpha(0.6f));
    cleanBlend.setColour(juce::Slider::thumbColourId, accent);
    cleanBlend.setColour(juce::Slider::backgroundColourId, border);
    blendLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        owner.automation(), parameters[index(Param::mix)].id, cleanBlend);
    cleanBlend.setTextValueSuffix("% rig");
    addAndMakeVisible(cleanBlend);

    protection.setClickingTogglesState(true);
    protection.setTitle("Output protection");
    protection.setTooltip("Apply a soft ceiling to the processed output");
    addAndMakeVisible(protection);
    protectionLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(owner.automation(),
        parameters[index(Param::protection)].id, protection);
    spectrum.setTitle("Open or close the spectrum analyzer");
    spectrum.setTooltip("Compare the input and output frequency spectra");
    spectrum.onClick = [this] { if (onSpectrumToggle) onSpectrumToggle(); };
    addAndMakeVisible(spectrum);
    oscilloscope.setTitle("Open or close the oscilloscope");
    oscilloscope.setTooltip("View the input or output waveform over time");
    oscilloscope.onClick = [this] { if (onOscilloscopeToggle) onOscilloscopeToggle(); };
    addAndMakeVisible(oscilloscope);
    uiScale.setTitle("UI scale");
    uiScale.setTooltip("Set the size of text, buttons, and icons across Cyfrin Tone");
    uiScale.onClick = [this] { if (onUiScaleMenu) onUiScaleMenu(uiScale); };
    addAndMakeVisible(uiScale);
}

void MonitorView::setAnalysisVisible(bool spectrumVisible, bool oscilloscopeVisible)
{
    spectrum.setToggleState(spectrumVisible, juce::dontSendNotification);
    oscilloscope.setToggleState(oscilloscopeVisible, juce::dontSendNotification);
}

void MonitorView::setUiScale(int percentage)
{
    uiScale.setButtonText("UI " + String(percentage) + "%");
}

void MonitorView::refresh(MeterReading measured, int latencySamples)
{
    levels.inputPeak = std::max(measured.inputPeak, levels.inputPeak * 0.82f);
    levels.outputPeak = std::max(measured.outputPeak, levels.outputPeak * 0.82f);
    levels.inputRms = std::max(measured.inputRms, levels.inputRms * 0.82f);
    levels.outputRms = std::max(measured.outputRms, levels.outputRms * 0.82f);
    protection.setButtonText(protection.getToggleState() ? "Protection on" : "Protection off");
    repaint(inputMeter);
    repaint(outputMeter);
    if (displayedLatency != latencySamples)
    {
        displayedLatency = latencySamples;
        repaint(latency);
    }
}

void MonitorView::resized()
{
    constexpr int scaleButtonWidth = 70;
    constexpr int middleWidth = 444 + 8 + scaleButtonWidth;
    auto body = getLocalBounds().reduced(11, 6);
    const auto endpointWidth = std::clamp((body.getWidth() - middleWidth) / 2, 0, 228);
    const auto placeEndpoint = [](StudioControl& knob, Rectangle<int> endpoint)
    {
        const auto compact = endpoint.getWidth() < 150;
        knob.title.setBounds(endpoint.removeFromLeft(compact ? 36 : 44));
        knob.slider.setBounds(endpoint.removeFromLeft(compact ? 48 : 56));
        endpoint.removeFromLeft(8);
        return endpoint.withSizeKeepingCentre(endpoint.getWidth(), 35);
    };
    inputMeter = placeEndpoint(input, body.removeFromLeft(endpointWidth));
    outputMeter = placeEndpoint(output, body.removeFromRight(endpointWidth));

    auto middle = body.withSizeKeepingCentre(std::min(body.getWidth(), middleWidth), 44);
    const auto buttonSize = [](Rectangle<int> area) { return area.withSizeKeepingCentre(area.getWidth(), compactButtonHeight); };
    spectrum.setBounds(buttonSize(middle.removeFromLeft(78)));
    middle.removeFromLeft(8);
    oscilloscope.setBounds(buttonSize(middle.removeFromLeft(60)));
    middle.removeFromLeft(8);
    uiScale.setBounds(buttonSize(middle.removeFromLeft(scaleButtonWidth)));
    middle.removeFromLeft(12);
    auto blendArea = middle.removeFromLeft(160);
    blendTitle = blendArea.removeFromTop(17);
    cleanBlend.setBounds(blendArea);
    middle.removeFromLeft(12);
    protection.setBounds(middle.removeFromTop(compactButtonHeight));
    latency = middle;
}

void MonitorView::paint(Graphics& graphics)
{
    drawChrome(graphics, getLocalBounds(), true);
    drawMeter(graphics, inputMeter, levels.inputPeak, levels.inputRms);
    drawMeter(graphics, outputMeter, levels.outputPeak, levels.outputRms);
    drawText(graphics, "Clean blend", blendTitle, 12, secondary, juce::Justification::centred);
    drawText(graphics, String(displayedLatency) + " samples DSP latency", latency,
             10, muted, juce::Justification::centred);
}
} // namespace cyfrin::ui
