#include "ui/components/tuner/TunerView.h"

#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace cyfrin::ui
{
namespace
{
constexpr float inTuneCents = 3.0f;
constexpr std::array noteNames { "C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B" };
}

TunerView::TunerView(PitchTuner& source) : tuner(source)
{
    setTitle("Chromatic tuner");
    for (auto* label : { &note, &frequency, &reference, &cents, &status })
    {
        addAndMakeVisible(*label);
        label->setColour(juce::Label::textColourId, foreground);
        label->setJustificationType(juce::Justification::centred);
    }
    note.setTitle("Detected note");
    note.setFont(font(30.0f, true));
    frequency.setTitle("Detected frequency");
    frequency.setFont(font(13.0f));
    frequency.setColour(juce::Label::textColourId, secondary);
    reference.setTitle("Tuning reference");
    reference.setFont(font(11.0f));
    reference.setColour(juce::Label::textColourId, secondary);
    reference.setText("A4 = " + String(PitchTuner::referenceAHz, 0) + " Hz", juce::dontSendNotification);
    cents.setTitle("Pitch deviation");
    cents.setFont(font(19.0f));
    status.setTitle("Tuning status");
    status.setFont(font(13.0f));
    refresh();
}

TunerView::~TunerView()
{
    if (analysing)
        tuner.removeReader();
}

void TunerView::refresh()
{
    const auto showing = isShowing();
    if (showing != analysing)
    {
        analysing = showing;
        if (analysing)
            tuner.addReader();
        else
            tuner.removeReader();
    }
    if (!showing)
        return;

    const auto reading = tuner.note();
    if (reading)
    {
        const auto octave = reading->midiNote / 12 - 1;
        const auto pitchClass = static_cast<std::size_t>(reading->midiNote % 12);
        note.setText(String::fromUTF8(noteNames[pitchClass]) + String(octave), juce::dontSendNotification);
        frequency.setText(String(reading->hertz, 1) + " Hz", juce::dontSendNotification);
        const auto rounded = juce::roundToInt(reading->cents * 10.0f) / 10.0;
        cents.setText(String(rounded > 0.0 ? "+" : "") + String(rounded, 1) + " cents", juce::dontSendNotification);
        const auto aligned = std::abs(reading->cents) <= inTuneCents;
        status.setColour(juce::Label::textColourId, aligned ? green : accent);
        status.setText(aligned ? "In tune" : reading->cents < 0.0f ? "Flat" : "Sharp", juce::dontSendNotification);
    }
    else
    {
        note.setText(String::fromUTF8("—"), juce::dontSendNotification);
        frequency.setText({}, juce::dontSendNotification);
        cents.setText({}, juce::dontSendNotification);
        status.setColour(juce::Label::textColourId, secondary);
        status.setText(tuner.isPrepared() ? "Play one string" : "Select an audio input", juce::dontSendNotification);
    }

    const auto next = reading ? std::optional { reading->cents } : std::nullopt;
    if (deviation != next)
    {
        deviation = next;
        repaint(scale);
    }
}

void TunerView::paint(Graphics& graphics)
{
    graphics.setColour(recessed);
    graphics.fillRoundedRectangle(getLocalBounds().toFloat(), panelRadius);
    drawOutline(graphics, getLocalBounds().toFloat(), panelRadius, border);

    const auto area = scale.reduced(20, 0).toFloat();
    const auto middle = area.getCentreY() - 5.0f;
    const auto xAt = [&](float value) { return area.getCentreX() + value * area.getWidth() / 100.0f; };
    const auto middleWidth = xAt(inTuneCents) - xAt(-inTuneCents);
    graphics.setColour(green.withAlpha(0.15f));
    graphics.fillRoundedRectangle(xAt(-inTuneCents), middle - 12.0f, middleWidth, 24.0f, 2.0f);
    graphics.setColour(border);
    graphics.drawLine(area.getX(), middle, area.getRight(), middle, 1.0f);
    for (int tick = -50; tick <= 50; tick += 10)
    {
        const auto x = xAt(static_cast<float>(tick));
        const auto halfHeight = tick == 0 ? 9.0f : 4.0f;
        graphics.setColour(tick == 0 ? green : muted);
        graphics.drawLine(x, middle - halfHeight, x, middle + halfHeight, 1.0f);
    }
    for (const auto tick : { -50, 0, 50 })
    {
        const auto x = juce::roundToInt(xAt(static_cast<float>(tick)));
        const auto text = String(tick > 0 ? "+" : "") + String(tick);
        drawText(graphics, text, { x - 18, juce::roundToInt(middle) + 12, 36, 16 }, 11.0f, secondary,
                 juce::Justification::centred);
    }
    if (deviation)
    {
        const auto position = xAt(std::clamp(*deviation, -50.0f, 50.0f));
        graphics.setColour(std::abs(*deviation) <= inTuneCents ? green : accent);
        graphics.fillRoundedRectangle(position - 1.5f, middle - 16.0f, 3.0f, 27.0f, 1.5f);
    }
}

void TunerView::resized()
{
    auto body = getLocalBounds().reduced(10, 8);
    auto pitch = body.removeFromLeft(102);
    reference.setBounds(pitch.removeFromBottom(16));
    note.setBounds(pitch.removeFromTop(32));
    frequency.setBounds(pitch);
    auto summary = body.removeFromRight(150);
    cents.setBounds(summary.removeFromTop(36));
    status.setBounds(summary);
    scale = body;
}
} // namespace cyfrin::ui
