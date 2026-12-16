#include "ui/components/analyzer/SpectrumView.h"

#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <cmath>

namespace cyfrin::ui
{
namespace
{
const std::array traceColours { Colour(0xff91bdc7), accent };
constexpr float logRange = 3.0f;
constexpr float topDb = 6.0f;

float positionForHz(float hertz, Rectangle<float> chart)
{
    return chart.getX() + chart.getWidth() * std::log10(hertz / SpectrumAnalysis::minimumHz) / logRange;
}

float positionForDb(float db, Rectangle<float> chart)
{
    const auto shown = std::clamp(db, SpectrumAnalysis::floorDb, topDb);
    return chart.getY() + chart.getHeight() * (topDb - shown) / (topDb - SpectrumAnalysis::floorDb);
}

String formatHz(float hertz)
{
    return hertz >= 1000.0f ? String(hertz * 0.001f, 2) + " kHz" : String(hertz, hertz < 100.0f ? 1 : 0) + " Hz";
}

void drawTrace(Graphics& graphics, Rectangle<float> chart, const SpectrumAnalysis& reading, Colour colour)
{
    const auto highest = std::min(reading.highestFrequency(), SpectrumAnalysis::maximumHz);
    if (highest <= SpectrumAnalysis::minimumHz)
        return;

    const auto right = positionForHz(highest, chart);
    const auto ratio = std::pow(10.0f, logRange / chart.getWidth());
    auto hertz = SpectrumAnalysis::minimumHz;
    juce::Path trace;
    trace.startNewSubPath(chart.getX(), positionForDb(reading.bandLevel(hertz, hertz * ratio), chart));
    for (auto x = chart.getX() + 1.0f; x <= right; x += 1.0f)
    {
        const auto upper = std::min(highest, hertz * ratio);
        trace.lineTo(x, positionForDb(reading.bandLevel(hertz, upper), chart));
        hertz = upper;
    }

    auto fill = trace;
    fill.lineTo(right, chart.getBottom());
    fill.lineTo(chart.getX(), chart.getBottom());
    fill.closeSubPath();
    graphics.setGradientFill(juce::ColourGradient(colour.withAlpha(0.22f), chart.getTopLeft(),
                                                 colour.withAlpha(0.025f), chart.getBottomLeft(), false));
    graphics.fillPath(fill);
    graphics.setColour(colour);
    graphics.strokePath(trace, juce::PathStrokeType(1.25f));
}
} // namespace

SpectrumView::SpectrumView(SignalCapture& source) : SignalAnalysisView(source)
{
    setTitle("Spectrum analyzer");
    setDescription("Frequency spectrum of the incoming guitar and the monitored output, measured in dBFS.");
    for (std::size_t i = 0; i < mode.size(); ++i)
    {
        auto& button = mode[i];
        button.setClickingTogglesState(true);
        button.setRadioGroupId(381);
        button.setTitle("Show " + button.getButtonText() + " spectrum");
        button.onClick = [this, i] { displayMode = i; repaint(); };
        addAndMakeVisible(button);
    }
    mode[displayMode].setToggleState(true, juce::dontSendNotification);
}

void SpectrumView::signalChanged(Source source)
{
    auto& spectrum = spectra[static_cast<std::size_t>(source)];
    const auto& frame = signal(source);
    if (frame.size > 0)
        spectrum.analyze(frame);
    else
        spectrum.clear();
}

bool SpectrumView::shows(std::size_t source) const noexcept
{
    return displayMode == mode.size() - 1 || displayMode == source;
}

void SpectrumView::resized()
{
    auto body = getLocalBounds().reduced(17, 14);
    auto header = body.removeFromTop(37);
    for (auto i = mode.rbegin(); i != mode.rend(); ++i)
    {
        i->setBounds(header.removeFromRight(79).reduced(0, 3));
        header.removeFromRight(5);
    }
    title = header;
    body.removeFromTop(15);
    readings = body.removeFromBottom(40).withTrimmedLeft(51);
    chart = body.withTrimmedLeft(51).withTrimmedRight(20).withTrimmedBottom(22);
}

void SpectrumView::paint(Graphics& graphics)
{
    graphics.fillAll(background);
    drawPanel(graphics, getLocalBounds());
    drawText(graphics, "Spectrum Analyzer", title, 21, foreground, juce::Justification::centredLeft, true);
    drawChart(graphics);
    drawReadings(graphics);
}

void SpectrumView::drawChart(Graphics& graphics) const
{
    if (chart.isEmpty())
        return;
    const auto bounds = chart.toFloat();
    graphics.setColour(recessed);
    graphics.fillRect(bounds);
    auto highest = 0.0f;
    for (std::size_t i = 0; i < spectra.size(); ++i)
        if (shows(i))
            highest = std::max(highest, spectra[i].highestFrequency());
    if (highest > 0.0f && highest < SpectrumAnalysis::maximumHz)
    {
        graphics.setColour(background.withAlpha(0.7f));
        graphics.fillRect(bounds.withLeft(positionForHz(highest, bounds)));
    }
    drawText(graphics, "dBFS", { chart.getX() - 50, chart.getY() - 17, 42, 16 }, 11, muted,
             juce::Justification::centredRight);
    constexpr std::array ticksDb { 0, -12, -24, -36, -48, -60, -72, -84, -96 };
    for (const auto tick : ticksDb)
    {
        const auto y = positionForDb(static_cast<float>(tick), bounds);
        graphics.setColour(border.withAlpha(tick == 0 ? 0.9f : 0.58f));
        graphics.drawHorizontalLine(juce::roundToInt(y), bounds.getX(), bounds.getRight());
        drawText(graphics, String(tick), { chart.getX() - 45, juce::roundToInt(y) - 8, 37, 16 },
                 11, secondary, juce::Justification::centredRight);
    }
    constexpr std::array ticksHz { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    for (const auto tick : ticksHz)
    {
        const auto x = positionForHz(static_cast<float>(tick), bounds);
        graphics.setColour(border.withAlpha(0.58f));
        graphics.drawVerticalLine(juce::roundToInt(x), bounds.getY(), bounds.getBottom());
        const auto label = tick >= 1000 ? String(tick / 1000) + "k" : String(tick);
        drawText(graphics, label, { juce::roundToInt(x) - 20, chart.getBottom() + 4, 40, 15 },
                 11, secondary, juce::Justification::centred);
    }
    for (std::size_t i = 0; i < spectra.size(); ++i)
        if (shows(i))
            drawTrace(graphics, bounds, spectra[i], traceColours[i]);
    if (highest == 0.0f)
        drawText(graphics, "Waiting for audio", chart, 14, muted, juce::Justification::centred);
    drawOutline(graphics, bounds, 0, border);
}

void SpectrumView::drawReadings(Graphics& graphics) const
{
    auto area = readings;
    for (std::size_t i = 0; i < spectra.size(); ++i)
    {
        if (!shows(i))
            continue;
        auto legend = area.removeFromLeft(224);
        const auto chip = legend.removeFromLeft(17).withSizeKeepingCentre(12, 3);
        graphics.setColour(traceColours[i]);
        graphics.fillRoundedRectangle(chip.toFloat(), 1.5f);
        legend.removeFromLeft(5);
        const auto peak = spectra[i].peak();
        const auto reading = peak ? formatHz(peak->hertz) + String::fromUTF8(" · ") + String(peak->db, 1) + " dBFS"
                                  : String::fromUTF8("—");
        drawText(graphics, i == 0 ? "Input peak" : "Output peak", legend.removeFromLeft(73), 12, foreground);
        drawText(graphics, reading, legend, 12, secondary);
    }
}
} // namespace cyfrin::ui
