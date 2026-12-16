#include "ui/components/studio/MonitorView.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
namespace
{
const Colour clipColour(0xfff08973);

/// Draw one channel label and its peak and RMS segments within the supplied row.
void drawMeterChannel(Graphics& graphics, Rectangle<int> row, const char* label, MeterReading::Channel level)
{
    const auto peakDb = juce::Decibels::gainToDecibels(level.peak, -90.0f);
    const auto rmsDb = juce::Decibels::gainToDecibels(level.rms, -90.0f);
    const auto clipping = level.peak >= 1.0f;
    drawText(graphics, label, row.removeFromLeft(12), 10, clipping ? clipColour : secondary,
             juce::Justification::centredLeft);

    const auto segmentCount = std::clamp(row.getWidth() / 4, 1, 15);
    const auto rail = row.withSizeKeepingCentre(row.getWidth(), 7).toFloat();
    const auto step = rail.getWidth() / static_cast<float>(segmentCount);
    for (auto i = 0; i < segmentCount; ++i)
    {
        const auto floorDb = -60.0f + 60.0f * static_cast<float>(i) / static_cast<float>(segmentCount);
        const auto colour = rmsDb > floorDb ? (floorDb >= -12.0f ? accent : green) : peakDb > floorDb ? accent : inactive;
        graphics.setColour(clipping && i == segmentCount - 1 ? clipColour : colour);
        graphics.fillRoundedRectangle(rail.withX(rail.getX() + static_cast<float>(i) * step)
                                             .withWidth(std::max(0.0f, step - 1.5f)), 1.2f);
    }
}

/// Center the two LED rows on the adjacent gain knob and put the shared dBFS readout below them.
void drawMeter(Graphics& graphics, Rectangle<int> area, const MeterReading::Channels& channels)
{
    const auto peak = std::max(channels[0].peak, channels[1].peak);
    const auto peakDb = juce::Decibels::gainToDecibels(peak, -90.0f);
    const auto clipping = peak >= 1.0f;
    auto value = (peakDb > -90.0f ? String(peakDb, 1) : String::fromUTF8("−∞")) + " dBFS";
    if (clipping)
        value = area.getWidth() >= 95 ? "CLIP  " + value : "CLIP";
    constexpr int rowHeight = 11;
    auto rails = area.withSizeKeepingCentre(area.getWidth(), 2 * rowHeight);
    // Leave horizontal clearance for the editor resize grip at the bottom-right corner.
    const auto readout = area.withTop(rails.getBottom()).withTrimmedRight(8);
    drawMeterChannel(graphics, rails.removeFromTop(rowHeight), "L", channels[0]);
    drawMeterChannel(graphics, rails, "R", channels[1]);
    drawText(graphics, value, readout, 10, clipping ? clipColour : secondary, juce::Justification::centredRight);
}
} // namespace

MonitorView::MonitorView(Processor& owner)
    : input(parameters[index(Param::input)]), output(parameters[index(Param::output)])
{
    input.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        owner.automation(), parameters[index(Param::input)].id, input.slider);
    output.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        owner.automation(), parameters[index(Param::output)].id, output.slider);
    for (auto* slider : { &input.slider, &output.slider })
    {
        slider->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider->setWantsKeyboardFocus(true);
        slider->onValueChange = [slider]
        {
            slider->setTooltip(slider->getTitle() + " gain " + String(slider->getValue(), 1) + " dB. Double-click to reset.");
        };
        slider->onValueChange();
        addAndMakeVisible(*slider);
    }

    inputStatus.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    inputStatus.setColour(juce::TextButton::textColourOffId, accent);
    inputStatus.onClick = [this] { if (onAudioSettings) onAudioSettings(); };
    addChildComponent(inputStatus);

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
    spectrum.setTooltip("Spectrum analyzer");
    spectrum.onClick = [this] { if (onSpectrumToggle) onSpectrumToggle(); };
    addAndMakeVisible(spectrum);
    oscilloscope.setTitle("Open or close the oscilloscope");
    oscilloscope.setTooltip("Oscilloscope");
    oscilloscope.onClick = [this] { if (onOscilloscopeToggle) onOscilloscopeToggle(); };
    addAndMakeVisible(oscilloscope);
    if (owner.standalonePractice())
    {
        tuner.setTitle("Show or hide the chromatic tuner");
        tuner.setTooltip("Chromatic tuner");
        tuner.onClick = [this] { if (onTunerToggle) onTunerToggle(); };
        addAndMakeVisible(tuner);
    }
    toneMatch.setTitle("Open or close Tone Match");
    toneMatch.setTooltip("Analyze a reference recording and dry guitar DI");
    toneMatch.onClick = [this] { if (onToneMatchToggle) onToneMatchToggle(); };
    addAndMakeVisible(toneMatch);
    uiScale.setTitle("UI scale");
    uiScale.setTooltip("Set the size of text, buttons, and icons across Cyfrin Tone");
    uiScale.onClick = [this] { if (onUiScaleMenu) onUiScaleMenu(uiScale); };
    addAndMakeVisible(uiScale);
}

void MonitorView::setAnalysisVisible(bool spectrumVisible, bool oscilloscopeVisible, bool toneMatchVisible)
{
    spectrum.setToggleState(spectrumVisible, juce::dontSendNotification);
    oscilloscope.setToggleState(oscilloscopeVisible, juce::dontSendNotification);
    toneMatch.setToggleState(toneMatchVisible, juce::dontSendNotification);
}

void MonitorView::setTunerVisible(bool visible)
{
    tuner.setToggleState(visible, juce::dontSendNotification);
}

void MonitorView::setUiScale(int percentage)
{
    uiScale.setButtonText("UI " + String(percentage) + "%");
}

void MonitorView::setInputStatus(bool available, bool muted)
{
    inputStatus.setVisible(!available || muted);
    if (!inputStatus.isVisible())
        return;

    const auto label = available ? "Muted" : "No input";
    if (inputStatus.getButtonText() == label)
        return;
    const auto reason = available ? "Audio input is muted to prevent feedback."
                                  : "No active input device or channel. Audio input is muted.";
    inputStatus.setButtonText(label);
    inputStatus.setTitle(juce::String(reason) + " Open Audio/MIDI Settings.");
    inputStatus.setTooltip(inputStatus.getTitle());
}

void MonitorView::refresh(MeterReading measured, int latencySamples)
{
    const auto update = [](MeterReading::Channels& current, const MeterReading::Channels& next)
    {
        for (std::size_t channel = 0; channel < current.size(); ++channel)
        {
            current[channel].peak = std::max(next[channel].peak, current[channel].peak * 0.82f);
            current[channel].rms = std::max(next[channel].rms, current[channel].rms * 0.82f);
        }
    };
    update(levels.input, measured.input);
    update(levels.output, measured.output);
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
    constexpr int toneMatchButtonWidth = 88;
    constexpr int buttonGap = 8, controlGap = 12, protectionWidth = 114;
    constexpr int endpointMaxWidth = 168;
    const auto blendWidth = getWidth() < 1040 ? 128 : 160;
    const auto iconCount = tuner.isVisible() ? 3 : 2;
    const auto middleWidth = iconCount * (iconButtonWidth + buttonGap) + toneMatchButtonWidth + buttonGap
        + scaleButtonWidth + 2 * controlGap + blendWidth + protectionWidth;
    auto body = getLocalBounds().reduced(11, 2);
    const auto endpointWidth = std::clamp((body.getWidth() - middleWidth) / 2, 0, endpointMaxWidth);
    const auto placeEndpoint = [this](StudioControl& knob, Rectangle<int> endpoint)
    {
        const auto knobArea = endpoint.removeFromLeft(40);
        knob.slider.setBounds(knobArea.withSizeKeepingCentre(knobArea.getWidth(), 36));
        endpoint.removeFromLeft(8);
        return endpoint.withY(0).withHeight(getHeight());
    };
    inputMeter = placeEndpoint(input, body.removeFromLeft(endpointWidth));
    inputStatus.setBounds(inputMeter.withSizeKeepingCentre(inputMeter.getWidth(), 22));
    outputMeter = placeEndpoint(output, body.removeFromRight(endpointWidth));

    auto middle = body.withSizeKeepingCentre(std::min(body.getWidth(), middleWidth), body.getHeight());
    const auto buttonSize = [](Rectangle<int> area) { return area.withSizeKeepingCentre(area.getWidth(), compactButtonHeight); };
    const auto placeIcon = [&](IconButton& button)
    {
        button.setBounds(buttonSize(middle.removeFromLeft(iconButtonWidth)));
        middle.removeFromLeft(buttonGap);
    };
    placeIcon(spectrum);
    placeIcon(oscilloscope);
    if (tuner.isVisible())
        placeIcon(tuner);
    toneMatch.setBounds(buttonSize(middle.removeFromLeft(toneMatchButtonWidth)));
    middle.removeFromLeft(buttonGap);
    uiScale.setBounds(buttonSize(middle.removeFromLeft(scaleButtonWidth)));
    middle.removeFromLeft(controlGap);
    auto blendArea = middle.removeFromLeft(blendWidth);
    blendTitle = blendArea.removeFromTop(14);
    cleanBlend.setBounds(blendArea);
    middle.removeFromLeft(controlGap);
    protection.setBounds(middle.removeFromTop(26));
    latency = middle;
}

void MonitorView::paint(Graphics& graphics)
{
    drawChrome(graphics, getLocalBounds(), true);
    if (!inputStatus.isVisible())
        drawMeter(graphics, inputMeter, levels.input);
    drawMeter(graphics, outputMeter, levels.output);
    drawText(graphics, "Clean blend", blendTitle, 12, secondary, juce::Justification::centred);
    drawText(graphics, String(displayedLatency) + " samples DSP latency", latency,
             10, muted, juce::Justification::centred);
}
} // namespace cyfrin::ui
