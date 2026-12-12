#include "ui/components/PresetLibrary.h"

#include "core/parameters/Preset.h"
#include "features/midi/MidiPresetPrograms.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
namespace
{
class PresetRow final : public juce::Button
{
public:
    explicit PresetRow(const Preset& preset)
        : Button(String::fromUTF8(preset.name)), category(String::fromUTF8(preset.category))
    {
        setTitle(getName() + " preset");
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void paintButton(Graphics& graphics, bool hovered, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto selected = getToggleState();
        if (selected || hovered || down)
        {
            graphics.setColour(selected ? amberDark : raised);
            graphics.fillRoundedRectangle(bounds, controlRadius);
        }
        if (hasKeyboardFocus(true))
            drawOutline(graphics, bounds, controlRadius, accent, focusThickness);
        if (selected)
        {
            graphics.setColour(accent);
            const Rectangle<float> marker(7.0f, bounds.getCentreY() - 8.0f, 2.0f, 16.0f);
            graphics.fillRoundedRectangle(marker, 1.0f);
        }

        auto text = getLocalBounds().reduced(15, 3);
        drawText(graphics, getName(), text.removeFromTop(17), 13, foreground,
                 juce::Justification::centredLeft, true);
        drawText(graphics, category, text, 11, secondary);
    }

private:
    String category;
};
} // namespace

PresetLibrary::PresetLibrary(bool showMidiPrograms)
{
    load.setTitle("Import a saved preset");
    load.onClick = [this] { if (onLoad) onLoad(); };
    addAndMakeVisible(load);
    save.setTitle("Export the current preset");
    save.onClick = [this] { if (onSave) onSave(); };
    addAndMakeVisible(save);
    if (showMidiPrograms)
    {
        setMidiProgramError({});
        midiPrograms.onClick = [this] { if (onMidiPrograms) onMidiPrograms(midiPrograms); };
        addAndMakeVisible(midiPrograms);
    }

    search.setTitle("Search presets");
    search.setTextToShowWhenEmpty("Search presets", muted);
    search.setFont(font(13.0f));
    search.setIndents(9, 6);
    search.onTextChange = [this]
    {
        scroller.setViewPosition(0, 0);
        resized();
        repaint();
    };
    addAndMakeVisible(search);

    scroller.setViewedComponent(&list, false);
    scroller.setScrollBarsShown(true, false);
    scroller.setScrollBarThickness(6);
    addAndMakeVisible(scroller);

    const auto presets = studioPresets();
    for (std::size_t i = 0; i < presets.size(); ++i)
    {
        auto row = std::make_unique<PresetRow>(presets[i]);
        if (showMidiPrograms && i < MidiPresetPrograms::firstUserProgram)
            row->setTooltip("MIDI Program Change " + String(static_cast<int>(i)) + " (zero-based)");
        row->onClick = [this, i]
        {
            if (onSelect)
                onSelect(static_cast<int>(i + 1));
        };
        list.addAndMakeVisible(*row);
        rows.push_back(std::move(row));
    }
}

void PresetLibrary::setMidiProgramError(const String& error)
{
    const auto tooltip = error.isEmpty() ? String("Manage MIDI Program Change assignments for saved presets") : error;
    if (midiPrograms.getTooltip() == tooltip)
        return;
    midiPrograms.setButtonText(error.isEmpty() ? "MIDI presets" : "MIDI recall failed");
    midiPrograms.setTooltip(tooltip);
}

void PresetLibrary::setCurrent(const String& name)
{
    for (auto& row : rows)
        row->setToggleState(row->getName() == name, juce::dontSendNotification);
    revealCurrent();
}

void PresetLibrary::revealCurrent()
{
    for (const auto& row : rows)
    {
        if (!row->isVisible() || !row->getToggleState())
            continue;
        const auto top = scroller.getViewPositionY();
        const auto height = scroller.getViewHeight();
        if (row->getY() < top)
            scroller.setViewPosition(0, row->getY());
        else if (row->getBottom() > top + height)
            scroller.setViewPosition(0, row->getBottom() - height);
        break;
    }
}

void PresetLibrary::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    auto body = getLocalBounds().reduced(12, 8);
    drawText(graphics, "Presets", body.removeFromTop(30), 19, foreground,
             juce::Justification::centredLeft, true);
    drawDivider(graphics, 9.0f, static_cast<float>(getWidth()) - 9.0f, static_cast<float>(search.getY()) - 7.0f);
    body.setY(search.getBottom() + 12);
    const auto label = emptyResult ? "No matching presets" : "Factory presets";
    drawText(graphics, label, body.removeFromTop(18), 12.0f, secondary,
             juce::Justification::centredLeft, !emptyResult);
}

void PresetLibrary::resized()
{
    auto body = getLocalBounds().reduced(9, 8);
    body.removeFromTop(35);
    load.setBounds(body.removeFromTop(28));
    body.removeFromTop(4);
    save.setBounds(body.removeFromTop(28));
    if (midiPrograms.isVisible())
    {
        body.removeFromTop(4);
        midiPrograms.setBounds(body.removeFromTop(28));
    }
    body.removeFromTop(15);
    search.setBounds(body.removeFromTop(30));
    body.removeFromTop(34);
    const auto query = search.getText().trim();
    const auto presets = studioPresets();
    constexpr auto rowHeight = 36;
    int contentsHeight = 0;
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const auto matches = query.isEmpty() || rows[i]->getName().containsIgnoreCase(query)
                                            || String::fromUTF8(presets[i].category).containsIgnoreCase(query);
        rows[i]->setVisible(matches);
        if (matches)
        {
            rows[i]->setTopLeftPosition(0, contentsHeight + 1);
            contentsHeight += rowHeight;
        }
    }
    emptyResult = contentsHeight == 0;
    const auto width = std::max(0, body.getWidth() - (contentsHeight > body.getHeight() ? scroller.getScrollBarThickness() : 0));
    scroller.setBounds(body);
    list.setSize(width, contentsHeight);
    for (const auto& row : rows)
        row->setSize(width, rowHeight - 2);
    revealCurrent();
}
} // namespace cyfrin::ui
