#include "ui/components/PresetLibrary.h"

#include "core/parameters/Preset.h"
#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
namespace
{
class PresetRow final : public juce::Button
{
public:
    explicit PresetRow(const Preset& preset) : Button(preset.name), category(preset.category)
    {
        setTitle(String(preset.name) + " preset");
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void paintButton(Graphics& graphics, bool hovered, bool down) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(0.5f);
        const auto selected = getToggleState();
        if (selected || hovered || down)
        {
            graphics.setColour(selected ? amberDark : raised);
            graphics.fillRoundedRectangle(bounds, 5.0f);
        }
        if (selected || hasKeyboardFocus(true))
        {
            graphics.setColour(hasKeyboardFocus(true) ? accent : copperEdge);
            graphics.drawRoundedRectangle(bounds, 5.0f, 1.0f);
        }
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

PresetLibrary::PresetLibrary()
{
    load.setTitle("Import a saved preset");
    load.onClick = [this] { if (onLoad) onLoad(); };
    addAndMakeVisible(load);
    save.setTitle("Export the current preset");
    save.onClick = [this] { if (onSave) onSave(); };
    addAndMakeVisible(save);

    search.setTitle("Search presets");
    search.setTextToShowWhenEmpty("Search presets", muted);
    search.setFont(font(13.0f));
    search.setIndents(9, 6);
    search.onTextChange = [this] { resized(); repaint(); };
    addAndMakeVisible(search);

    const auto presets = studioPresets();
    for (std::size_t i = 0; i < presets.size(); ++i)
    {
        auto row = std::make_unique<PresetRow>(presets[i]);
        row->onClick = [this, i]
        {
            if (onSelect)
                onSelect(static_cast<int>(i + 1));
        };
        addAndMakeVisible(*row);
        rows.push_back(std::move(row));
    }
}

void PresetLibrary::setCurrent(const String& name)
{
    for (auto& row : rows)
        row->setToggleState(row->getName() == name, juce::dontSendNotification);
}

void PresetLibrary::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    auto body = getLocalBounds().reduced(12, 8);
    drawText(graphics, "Presets", body.removeFromTop(30), 19, foreground,
             juce::Justification::centredLeft, true);
    graphics.setColour(border);
    graphics.fillRect(1, search.getY() - 7, getWidth() - 2, 1);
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
    body.removeFromTop(15);
    search.setBounds(body.removeFromTop(30));
    body.removeFromTop(34);
    const auto query = search.getText().trim();
    const auto presets = studioPresets();
    emptyResult = true;
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const auto matches = query.isEmpty() || String(presets[i].name).containsIgnoreCase(query)
                                            || String(presets[i].category).containsIgnoreCase(query);
        rows[i]->setVisible(matches);
        if (matches)
        {
            rows[i]->setBounds(body.removeFromTop(36).reduced(0, 1));
            emptyResult = false;
        }
    }
}
} // namespace cyfrin::ui
