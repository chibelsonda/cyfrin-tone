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
    protection.setClickingTogglesState(true);
    protection.setTitle("Output protection");
    protection.setTooltip("Apply a soft ceiling to the processed output");
    addAndMakeVisible(protection);
    protectionLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(owner.automation(),
        parameters[index(Param::protection)].id, protection);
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
    auto body = getLocalBounds().reduced(11, 6);
    const auto endpointWidth = std::min(228, body.getWidth() / 3);
    const auto placeEndpoint = [](StudioControl& knob, Rectangle<int> endpoint)
    {
        knob.title.setBounds(endpoint.removeFromLeft(44));
        knob.slider.setBounds(endpoint.removeFromLeft(56));
        endpoint.removeFromLeft(8);
        return endpoint.withSizeKeepingCentre(endpoint.getWidth(), 35);
    };
    inputMeter = placeEndpoint(input, body.removeFromLeft(endpointWidth));
    outputMeter = placeEndpoint(output, body.removeFromRight(endpointWidth));

    auto middle = body.withSizeKeepingCentre(std::min(body.getWidth(), 254), 30);
    protection.setBounds(middle.removeFromLeft(114));
    middle.removeFromLeft(10);
    latency = middle;
}

void MonitorView::paint(Graphics& graphics)
{
    drawChrome(graphics, getLocalBounds(), true);
    drawMeter(graphics, inputMeter, levels.inputPeak, levels.inputRms);
    drawMeter(graphics, outputMeter, levels.outputPeak, levels.outputRms);
    drawText(graphics, String(displayedLatency) + " samples DSP latency", latency,
             10, muted, juce::Justification::centred);
}
} // namespace cyfrin::ui
