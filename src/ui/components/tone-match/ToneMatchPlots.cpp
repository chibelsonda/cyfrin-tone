#include "ui/components/tone-match/ToneMatchPlots.h"

#include <algorithm>

namespace cyfrin::ui
{
void drawToneMatchWaveform(Graphics& graphics, Rectangle<int> area, Colour colour,
                            std::span<const float> peaks, double duration,
                            std::optional<juce::Range<double>> selection)
{
    graphics.setColour(recessed);
    graphics.fillRoundedRectangle(area.toFloat(), controlRadius);
    auto plot = area.reduced(8, 5);
    if (plot.isEmpty())
        return;
    const auto time = plot.removeFromBottom(15);
    if (!peaks.empty())
    {
        drawText(graphics, "0 s", time, 11, muted);
        drawText(graphics, String(duration, 2) + " s", time, 11, muted, juce::Justification::centredRight);
    }
    if (selection)
    {
        const auto x = [&](double seconds)
        {
            return static_cast<float>(plot.getX() + plot.getWidth() * (seconds / duration));
        };
        const auto left = x(selection->getStart());
        const auto right = x(selection->getEnd());
        graphics.setColour(colour.withAlpha(0.14f));
        graphics.fillRect(Rectangle<float>(left, static_cast<float>(plot.getY()), right - left, static_cast<float>(plot.getHeight())));
        graphics.setColour(colour.withAlpha(0.72f));
        graphics.drawVerticalLine(juce::roundToInt(left), static_cast<float>(plot.getY()), static_cast<float>(plot.getBottom()));
        graphics.drawVerticalLine(juce::roundToInt(right), static_cast<float>(plot.getY()), static_cast<float>(plot.getBottom()));
    }
    graphics.setColour(border);
    graphics.drawHorizontalLine(plot.getCentreY(), static_cast<float>(plot.getX()), static_cast<float>(plot.getRight()));
    if (peaks.empty())
        return;

    const auto baseline = static_cast<float>(plot.getCentreY());
    const auto height = static_cast<float>(plot.getHeight()) * 0.44f;
    const auto largest = std::max(0.001f, std::ranges::max(peaks));
    const auto pixels = static_cast<std::size_t>(plot.getWidth());
    graphics.setColour(colour);
    for (std::size_t column = 0; column < pixels; ++column)
    {
        const auto first = column * peaks.size() / pixels;
        const auto end = std::max(first + 1, (column + 1) * peaks.size() / pixels);
        const auto amplitude = std::ranges::max(peaks.subspan(first, end - first)) / largest;
        graphics.drawVerticalLine(plot.getX() + static_cast<int>(column), baseline - amplitude * height,
                                  baseline + amplitude * height);
    }
}

void drawToneMatchProfile(Graphics& graphics, Rectangle<int> area, const ToneReferenceProfile& profile)
{
    const auto text = [&](String content)
    {
        drawText(graphics, content, area.removeFromTop(18), 12, secondary);
    };
    text("Peak " + String(profile.peakDbfs, 1) + " dBFS    RMS " + String(profile.rmsDbfs, 1)
         + " dBFS    Active spread " + String(profile.dynamicSpreadDb, 1) + " dB");
    if (profile.stereo)
        text("Stereo correlation " + String(profile.stereoCorrelation, 2)
             + "    Side energy " + String(100 * profile.sideEnergyFraction, 1) + "%");
    if (const auto levels = profile.harmonics.levels())
        text("Overtones    Even " + String(levels->evenDb, 1) + " dB    Odd " + String(levels->oddDb, 1) + " dB");
    else
        text("Overtones    Too little sustained pitch");
    if (profile.fullScaleFrames > 0)
        text(String(static_cast<juce::int64>(profile.fullScaleFrames)) + " full-scale frames");
    area.removeFromTop(5);
    drawText(graphics, "Band energy", area.removeFromTop(18), 12, foreground);
    const auto rowHeight = std::clamp(area.getHeight() / static_cast<int>(profile.bandEnergyFractions.size()), 0, 19);
    for (std::size_t band = 0; band < profile.bandEnergyFractions.size(); ++band)
    {
        auto row = area.removeFromTop(rowHeight);
        const auto low = ToneReferenceProfile::bandEdgesHz[band];
        const auto high = std::min(ToneReferenceProfile::bandEdgesHz[band + 1], static_cast<int>(profile.sampleRate / 2));
        drawText(graphics, String(low) + String::fromUTF8("–") + String(high) + " Hz",
                 row.removeFromLeft(96), 11, secondary);
        const auto amount = profile.bandEnergyFractions[band];
        drawText(graphics, String(100 * amount, 1) + "%", row.removeFromRight(47), 11, secondary, juce::Justification::centredRight);
        const auto rail = row.withSizeKeepingCentre(row.getWidth(), 5).toFloat();
        graphics.setColour(raised);
        graphics.fillRoundedRectangle(rail, 2.0f);
        graphics.setColour(accent.withAlpha(0.78f));
        graphics.fillRoundedRectangle(rail.withWidth(rail.getWidth() * static_cast<float>(amount)), 2.0f);
    }
}
} // namespace cyfrin::ui
