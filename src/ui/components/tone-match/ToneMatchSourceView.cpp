#include "ui/components/tone-match/ToneMatchSourceView.h"

#include "ui/components/tone-match/ToneMatchPlots.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>

namespace cyfrin::ui
{
namespace
{
constexpr auto errorColour = 0xfff08973;

std::optional<double> parseSeconds(const String& input)
{
    const auto text = input.trim().toStdString();
    double value = 0;
    const auto* last = text.data() + text.size();
    const auto result = std::from_chars(text.data(), last, value);
    if (result.ec != std::errc {} || result.ptr != last || !std::isfinite(value) || value < 0)
        return std::nullopt;
    return value;
}
} // namespace

ToneMatchSourceView::ToneMatchSourceView(juce::ThreadPool& jobs, bool& choosing, String sourceName, String hint, Colour colour)
    : worker(jobs), chooserOpen(choosing), name(std::move(sourceName)), emptyHint(std::move(hint)), waveformColour(colour)
{
    setTitle(name);
    heading.setText(name, juce::dontSendNotification);
    heading.setFont(font(17.0f, true));
    heading.setColour(juce::Label::textColourId, foreground);
    fileName.setFont(font(13.0f));
    fileName.setColour(juce::Label::textColourId, foreground);
    fileName.setMinimumHorizontalScale(1.0f);
    for (auto* label : { &metadata, &startLabel, &endLabel, &status })
    {
        label->setFont(font(12.0f));
        label->setColour(juce::Label::textColourId, secondary);
    }
    startLabel.setText("Start (s)", juce::dontSendNotification);
    endLabel.setText("End (s)", juce::dontSendNotification);
    for (auto* field : { &start, &end })
    {
        field->setFont(font(13.0f));
        centreTextInput(*field, 4, juce::Justification::centred);
        field->setInputRestrictions(16, "0123456789.");
        field->onTextChange = [this] { selectionEdited(); };
        field->onReturnKey = [this] { analyzeSelection(); };
    }
    start.setTitle(name + " start in seconds");
    end.setTitle(name + " end in seconds");
    open.setTitle("Import " + name + " audio (WAV or MP3)");
    analyze.setTitle("Analyze " + name + " range");
    clear.setTitle("Clear " + name);
    open.setColour(juce::TextButton::buttonColourId, amberDark);
    open.onClick = [this] { chooseFile(); };
    clear.onClick = [this] { clearSource(); };
    analyze.onClick = [this] { analyzeSelection(); };
    for (auto* child : std::array<juce::Component*, 11> {
             &heading, &fileName, &metadata, &startLabel, &endLabel, &status, &open, &clear, &analyze, &start, &end })
        addAndMakeVisible(*child);
    clearSource();
}

std::optional<juce::Range<double>> ToneMatchSourceView::selection() const
{
    if (!source)
        return std::nullopt;
    const auto first = parseSeconds(start.getText());
    const auto last = parseSeconds(end.getText());
    if (!first || !last || *last > source->duration() + 0.5 / source->audio.rate)
        return std::nullopt;
    const auto limit = std::min(*last, source->duration());
    if (limit <= *first)
        return std::nullopt;
    return juce::Range<double>(*first, limit);
}

void ToneMatchSourceView::clearSource()
{
    if (activity != Activity::ready)
        return;
    file = juce::File {};
    source.reset();
    profile.reset();
    fileName.setText(emptyHint, juce::dontSendNotification);
    fileName.setTooltip({});
    metadata.setText({}, juce::dontSendNotification);
    start.clear();
    end.clear();
    setStatus({});
    updateControls();
    repaint();
}

void ToneMatchSourceView::selectionEdited()
{
    if (activity != Activity::ready || !source)
        return;
    profile.reset();
    setStatus("Analyze the selected range");
    updateControls();
    repaint();
}

std::optional<ToneMatchSourceView::AnalyzedPassage> ToneMatchSourceView::analyzedPassage() const
{
    if (!hasAnalysis())
        return std::nullopt;
    return AnalyzedPassage { std::shared_ptr<const Wave>(source, &source->audio), *profile };
}

void ToneMatchSourceView::setStatus(const String& text, bool error)
{
    status.setText(text, juce::dontSendNotification);
    status.setTooltip(text);
    status.setColour(juce::Label::textColourId, error ? Colour(errorColour) : secondary);
}

void ToneMatchSourceView::updateControls()
{
    const auto ready = activity == Activity::ready;
    const auto hasFile = source != nullptr;
    open.setEnabled(ready);
    for (auto* control : std::array<juce::Component*, 4> { &clear, &analyze, &start, &end })
        control->setEnabled(ready && hasFile);
    if (onAnalysisChanged)
        onAnalysisChanged();
}

void ToneMatchSourceView::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    const auto peaks = source ? std::span<const float>(source->peaks) : std::span<const float>();
    drawToneMatchWaveform(graphics, waveArea, waveformColour, peaks, source ? source->duration() : 0.0, selection());
    if (profile)
        drawToneMatchProfile(graphics, reportArea, *profile);
}

void ToneMatchSourceView::resized()
{
    auto area = getLocalBounds().reduced(14, 12);
    auto header = area.removeFromTop(desktopButtonHeight);
    open.setBounds(header.removeFromRight(107));
    header.removeFromRight(5);
    clear.setBounds(header.removeFromRight(55));
    heading.setBounds(header);
    area.removeFromTop(3);
    fileName.setBounds(area.removeFromTop(20));
    metadata.setBounds(area.removeFromTop(18));
    area.removeFromTop(4);
    waveArea = area.removeFromTop(std::clamp(getHeight() / 5, 66, 150));
    area.removeFromTop(10);
    auto range = area.removeFromTop(compactButtonHeight);
    analyze.setBounds(range.removeFromRight(81));
    startLabel.setBounds(range.removeFromLeft(49));
    start.setBounds(range.removeFromLeft(72));
    range.removeFromLeft(9);
    endLabel.setBounds(range.removeFromLeft(48));
    end.setBounds(range.removeFromLeft(72));
    status.setBounds(area.removeFromTop(23));
    reportArea = area;
}
} // namespace cyfrin::ui
