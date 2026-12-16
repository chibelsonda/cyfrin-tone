#include "ui/components/analyzer/OscilloscopeView.h"

#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <cmath>

namespace cyfrin::ui
{
namespace
{
constexpr std::array durations { 5, 10, 20, 50 };
constexpr std::array ranges { 1.0f, 0.5f, 0.25f };
const std::array colours { Colour(0xff91bdc7), accent };

float yFor(float value, float range, Rectangle<float> chart)
{
    return chart.getCentreY() - 0.5f * chart.getHeight() * std::clamp(value / range, -1.0f, 1.0f);
}

String peakText(std::span<const float> samples, const ScopeWindow& window)
{
    const auto extent = scopeRange(samples, window.start, window.start + window.intervals);
    const auto peak = std::max(std::abs(extent.minimum), std::abs(extent.maximum));
    return peak > 0.00001585f ? String(20.0f * std::log10(peak), 1) + " dBFS" : String::fromUTF8("−∞ dBFS");
}

void drawTrace(Graphics& graphics, Rectangle<int> chart, std::span<const float> samples,
               const ScopeWindow& window, float range, Colour colour)
{
    if (samples.empty())
        return;
    const auto bounds = chart.toFloat();
    const auto step = window.intervals / bounds.getWidth();
    juce::Path trace, peaks;
    for (int column = 0; column <= chart.getWidth(); ++column)
    {
        const auto offset = static_cast<float>(column);
        const auto first = window.start + step * offset;
        const auto extent = scopeRange(samples, first, std::min(first + step, window.start + window.intervals));
        const auto top = yFor(extent.maximum, range, bounds), bottom = yFor(extent.minimum, range, bounds);
        const auto x = bounds.getX() + offset;
        const auto centre = (top + bottom) * 0.5f;
        if (column == 0)
            trace.startNewSubPath(x, centre);
        else
            trace.lineTo(x, centre);
        if (bottom - top > 1.75f)
        {
            peaks.startNewSubPath(x, top);
            peaks.lineTo(x, bottom);
        }
    }
    graphics.setColour(colour.withAlpha(0.60f));
    graphics.strokePath(peaks, juce::PathStrokeType(0.9f));
    graphics.setColour(colour);
    graphics.strokePath(trace, juce::PathStrokeType(1.25f));
}
} // namespace

OscilloscopeView::OscilloscopeView(SignalCapture& source) : SignalAnalysisView(source)
{
    setTitle("Oscilloscope");
    setDescription("Live input or output waveforms over time. Left and right channels are displayed separately.");
    for (auto* button : { &input, &output })
    {
        button->setClickingTogglesState(true);
        button->setRadioGroupId(382);
        button->setTitle("Show " + button->getButtonText() + " waveform");
        button->onClick = [this] { repaint(); };
        addAndMakeVisible(*button);
    }
    input.setToggleState(true, juce::dontSendNotification);

    timebase.setTitle("Time window");
    level.setTitle("Vertical range in full scale units");
    for (std::size_t i = 0; i < durations.size(); ++i)
        timebase.addItem(String(durations[i]) + " ms", static_cast<int>(i) + 1);
    for (std::size_t i = 0; i < ranges.size(); ++i)
        level.addItem(String::fromUTF8("±") + String(ranges[i]), static_cast<int>(i) + 1);
    timebase.setSelectedId(3, juce::dontSendNotification);
    level.setSelectedId(2, juce::dontSendNotification);
    for (auto* control : { &timebase, &level })
    {
        control->onChange = [this] { repaint(); };
        addAndMakeVisible(*control);
    }

    freeze.setClickingTogglesState(true);
    freeze.setTitle("Freeze or resume the displayed waveform");
    freeze.setTooltip("Hold the current waveform while audio keeps playing");
    freeze.onClick = [this]
    {
        const auto held = freeze.getToggleState();
        freeze.setButtonText(held ? "Resume" : "Freeze");
        setCapturePaused(held);
        repaint();
    };
    addAndMakeVisible(freeze);
}

void OscilloscopeView::resized()
{
    auto body = getLocalBounds().reduced(17, 14);
    auto header = body.removeFromTop(37);
    freeze.setBounds(header.removeFromRight(82).reduced(0, 3));
    header.removeFromRight(14);
    level.setBounds(header.removeFromRight(78).reduced(0, 3));
    levelLabel = header.removeFromRight(48);
    header.removeFromRight(14);
    timebase.setBounds(header.removeFromRight(78).reduced(0, 3));
    timeLabel = header.removeFromRight(42);
    header.removeFromRight(14);
    output.setBounds(header.removeFromRight(73).reduced(0, 3));
    header.removeFromRight(5);
    input.setBounds(header.removeFromRight(73).reduced(0, 3));
    header.removeFromRight(10);
    title = header;

    body.removeFromTop(15);
    readings = body.removeFromBottom(40).withTrimmedLeft(51).withTrimmedRight(20);
    chart = body.withTrimmedLeft(51).withTrimmedRight(20).withTrimmedBottom(22);
}

void OscilloscopeView::paint(Graphics& graphics)
{
    graphics.fillAll(background);
    drawPanel(graphics, getLocalBounds());
    drawText(graphics, "Oscilloscope", title, 21, foreground, juce::Justification::centredLeft, true);
    drawText(graphics, "Time", timeLabel, 12, secondary);
    drawText(graphics, "Range", levelLabel, 12, secondary);

    const auto duration = static_cast<float>(durations[static_cast<std::size_t>(std::max(0, timebase.getSelectedItemIndex()))]);
    const auto range = ranges[static_cast<std::size_t>(std::max(0, level.getSelectedItemIndex()))];
    const auto& frame = signal(input.getToggleState() ? Source::input : Source::output);
    const auto window = scopeWindow(frame.leftSamples(), frame.rightSamples(), frame.rate, duration);
    drawChart(graphics, window, range, window.milliseconds > 0.0f ? window.milliseconds : duration);
    drawReadings(graphics, window);
}

void OscilloscopeView::drawChart(Graphics& graphics, const ScopeWindow& window, float range, float duration) const
{
    if (chart.isEmpty())
        return;

    const auto bounds = chart.toFloat();
    graphics.setColour(recessed);
    graphics.fillRect(bounds);
    drawText(graphics, "FS", { chart.getX() - 50, chart.getY() - 17, 42, 16 }, 11, muted,
             juce::Justification::centredRight);
    constexpr int timeDivisions = 10;
    for (int i = 0; i <= timeDivisions; ++i)
    {
        const auto fraction = static_cast<float>(i) / timeDivisions;
        const auto x = juce::roundToInt(bounds.getX() + bounds.getWidth() * fraction);
        graphics.setColour(border.withAlpha(i % 2 == 0 ? 0.7f : 0.42f));
        graphics.drawVerticalLine(x, bounds.getY(), bounds.getBottom());
        if (i % 2 == 0)
        {
            const auto label = String(duration * fraction, duration >= 4.99f ? 0 : 1) + " ms";
            drawText(graphics, label, { x - 28, chart.getBottom() + 4, 56, 15 }, 11, secondary,
                     juce::Justification::centred);
        }
    }
    for (const auto position : { 1.0f, 0.5f, 0.0f, -0.5f, -1.0f })
    {
        const auto y = juce::roundToInt(yFor(position * range, range, bounds));
        graphics.setColour(position == 0.0f ? secondary.withAlpha(0.28f) : border.withAlpha(0.7f));
        graphics.drawHorizontalLine(y, bounds.getX(), bounds.getRight());
        drawText(graphics, String(position * range, range < 0.5f ? 3 : 2),
                 { chart.getX() - 50, y - 8, 42, 16 }, 11, secondary, juce::Justification::centredRight);
    }

    if (window.trigger != ScopeWindow::Trigger::free)
    {
        const auto x = bounds.getX() + window.triggerPosition * bounds.getWidth();
        graphics.setColour(secondary.withAlpha(0.58f));
        constexpr float dashes[] { 4.0f, 4.0f };
        graphics.drawDashedLine({ x, bounds.getY(), x, bounds.getBottom() }, dashes, 2);
    }
    {
        const Graphics::ScopedSaveState saved(graphics);
        graphics.reduceClipRegion(chart);
        for (std::size_t channel = 0; channel < window.channels.size(); ++channel)
            drawTrace(graphics, chart, window.channels[channel], window, range, colours[channel]);
    }
    if (window.channels[0].empty())
        drawText(graphics, "Waiting for audio", chart, 14, muted, juce::Justification::centred);
    drawOutline(graphics, bounds, 0, border);
}

void OscilloscopeView::drawReadings(Graphics& graphics, const ScopeWindow& window) const
{
    if (window.channels[0].empty())
        return;

    auto area = readings;
    const auto stereo = !window.channels[1].empty();
    for (std::size_t channel = 0; channel < window.channels.size(); ++channel)
    {
        if (window.channels[channel].empty())
            continue;
        auto legend = area.removeFromLeft(164);
        const auto chip = legend.removeFromLeft(17).withSizeKeepingCentre(12, 3);
        graphics.setColour(colours[channel]);
        graphics.fillRoundedRectangle(chip.toFloat(), 1.5f);
        legend.removeFromLeft(5);
        const auto name = stereo ? (channel == 0 ? "Left peak" : "Right peak") : "Mono peak";
        drawText(graphics, name, legend.removeFromLeft(68), 12, foreground);
        drawText(graphics, peakText(window.channels[channel], window), legend, 12, secondary);
    }
    const auto triggered = window.trigger != ScopeWindow::Trigger::free;
    auto state = triggered ? String("Triggered") : String("Free run");
    if (triggered && stereo)
        state += window.trigger == ScopeWindow::Trigger::left ? " on left" : " on right";
    drawText(graphics, state, area, 12, secondary, juce::Justification::centredRight);
}
} // namespace cyfrin::ui
