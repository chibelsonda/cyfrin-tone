#include "ui/controls/MetronomeControls.h"

#include "apps/plugin/Processor.h"
#include "features/practice/PracticeSession.h"
#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
MetronomeControls::MetronomeControls(Processor& owner)
    : processor(owner), click(owner.standalonePractice()->metronome())
{
    enabled.setClickingTogglesState(true);
    enabled.setColour(juce::TextButton::buttonOnColourId, amberDark);
    enabled.setColour(juce::TextButton::textColourOnId, accent);
    enabled.setTooltip("Play quarter-note clicks with an accent on the first beat");
    enabled.onClick = [this] { click.setEnabled(enabled.getToggleState()); };
    tap.setTitle("Tap tempo");
    tap.setTooltip("Tap consecutive quarter notes to set the standalone tempo");
    tap.onClick = [this]
    {
        processor.tapLocalTempo(juce::Time::getMillisecondCounterHiRes());
        refresh();
    };

    tempo.setTitle("Tempo in beats per minute");
    tempo.setSliderStyle(juce::Slider::IncDecButtons);
    tempo.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 78, 27);
    tempo.setRange(minimumTempo, maximumTempo, 0.1);
    tempo.setTextValueSuffix(" BPM");
    tempo.onValueChange = [this] { processor.setLocalTempo(tempo.getValue()); };

    volumeLabel.setText("Click level", juce::dontSendNotification);
    volumeLabel.setFont(font(12.0f));
    volumeLabel.setColour(juce::Label::textColourId, secondary);
    volume.setTitle("Metronome click level");
    volume.setSliderStyle(juce::Slider::LinearHorizontal);
    volume.setTextBoxStyle(juce::Slider::TextBoxRight, false, 63, 25);
    volume.setRange(Metronome::minimumLevel, Metronome::maximumLevel, 0.1);
    volume.setValue(click.level(), juce::dontSendNotification);
    volume.setTextValueSuffix(" dB");
    volume.setColour(juce::Slider::thumbColourId, accent);
    volume.setColour(juce::Slider::trackColourId, copperEdge);
    volume.setColour(juce::Slider::backgroundColourId, inactive);
    volume.onValueChange = [this] { click.setLevel(static_cast<float>(volume.getValue())); };

    addAndMakeVisible(enabled);
    addAndMakeVisible(tempo);
    addAndMakeVisible(tap);
    addAndMakeVisible(volumeLabel);
    addAndMakeVisible(volume);
    refresh();
}

void MetronomeControls::refresh()
{
    enabled.setEnabled(click.isPrepared() || click.isEnabled());
    enabled.setToggleState(click.isEnabled(), juce::dontSendNotification);
    tempo.setValue(processor.displayTempo(), juce::dontSendNotification);
    const auto beat = click.isEnabled() ? click.activeBeat() : 0;
    if (displayedBeat != beat)
    {
        displayedBeat = beat;
        repaint(beatArea);
    }
}

/// Fit the click toggle, BPM editor, and beat display beside a compact level control.
void MetronomeControls::resized()
{
    auto row = getLocalBounds().withSizeKeepingCentre(getWidth(), 28);
    enabled.setBounds(row.removeFromLeft(34));
    row.removeFromLeft(4);
    tempo.setBounds(row.removeFromLeft(128));
    row.removeFromLeft(4);
    tap.setBounds(row.removeFromLeft(42));
    beatArea = row.removeFromLeft(52);
    volumeLabel.setBounds(row.removeFromLeft(61));
    volume.setBounds(row);
}

void MetronomeControls::paint(juce::Graphics& graphics)
{
    constexpr int spacing = 12;
    auto x = beatArea.getCentreX() - (Metronome::beatsPerBar - 1) * spacing / 2;
    for (int beat = 1; beat <= Metronome::beatsPerBar; ++beat)
    {
        const auto diameter = beat == 1 ? 7 : 5;
        graphics.setColour(beat == displayedBeat ? accent : border.brighter(0.3f));
        graphics.fillEllipse(Rectangle<int>(0, 0, diameter, diameter).withCentre({ x, beatArea.getCentreY() }).toFloat());
        x += spacing;
    }
}
} // namespace cyfrin::ui
