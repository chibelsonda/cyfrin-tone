#include "ui/components/presets/PresetFilters.h"

namespace cyfrin::ui
{
namespace
{
constexpr int all = 1;
constexpr int uncategorized = 2;
constexpr int firstCategory = 3;
constexpr int firstTag = 2;

juce::String selectedValue(const juce::ComboBox& box, const juce::StringArray& values, int firstId)
{
    const auto index = box.getSelectedId() - firstId;
    return juce::isPositiveAndBelow(index, values.size()) ? values[index] : juce::String {};
}

void addUnique(juce::StringArray& values, const juce::String& value)
{
    if (!values.contains(value, true))
        values.add(value);
}

void populate(juce::ComboBox& box, const juce::StringArray& values, int firstId)
{
    for (int index = 0; index < values.size(); ++index)
        box.addItem(values[index], firstId + index);
}
} // namespace

PresetFilters::PresetFilters()
{
    category.setTitle("Filter user presets by category");
    tag.setTitle("Filter user presets by tag");
    for (auto* box : { &category, &tag })
    {
        box->onChange = [this] { if (onChange) onChange(); };
        addAndMakeVisible(*box);
    }
    setEntries({});
}

void PresetFilters::setEntries(std::span<const UserPresets::Entry> entries)
{
    const auto previousCategory = selectedValue(category, categories, firstCategory);
    const auto previousTag = selectedValue(tag, tags, firstTag);
    const auto wantedUncategorized = category.getSelectedId() == uncategorized;

    categories.clear();
    tags.clear();
    bool hasUncategorized = false;
    for (const auto& entry : entries)
    {
        if (entry.metadata.category.isEmpty())
            hasUncategorized = true;
        else
            addUnique(categories, entry.metadata.category);
        for (const auto& value : entry.metadata.tags)
            addUnique(tags, value);
    }
    categories.sortNatural();
    tags.sortNatural();

    category.clear(juce::dontSendNotification);
    category.addItem("All categories", all);
    if (hasUncategorized)
    {
        category.addItem("Without a category", uncategorized);
        if (!categories.isEmpty())
            category.addSeparator();
    }
    populate(category, categories, firstCategory);
    const auto categoryIndex = categories.indexOf(previousCategory, true);
    const auto categoryId = categoryIndex >= 0 ? firstCategory + categoryIndex
        : wantedUncategorized && hasUncategorized ? uncategorized : all;
    category.setSelectedId(categoryId, juce::dontSendNotification);
    category.setEnabled(hasUncategorized || !categories.isEmpty());

    tag.clear(juce::dontSendNotification);
    tag.addItem("All tags", all);
    populate(tag, tags, firstTag);
    const auto tagIndex = tags.indexOf(previousTag, true);
    tag.setSelectedId(tagIndex >= 0 ? firstTag + tagIndex : all, juce::dontSendNotification);
    tag.setEnabled(!tags.isEmpty());
}

bool PresetFilters::accepts(const PresetMetadata& metadata) const
{
    const auto selectedCategory = selectedValue(category, categories, firstCategory);
    const auto selectedTag = selectedValue(tag, tags, firstTag);
    const auto matchesCategory = category.getSelectedId() == uncategorized ? metadata.category.isEmpty()
        : selectedCategory.isEmpty() || metadata.category.equalsIgnoreCase(selectedCategory);
    return matchesCategory && (selectedTag.isEmpty() || metadata.tags.contains(selectedTag, true));
}

void PresetFilters::reset()
{
    category.setSelectedId(all, juce::dontSendNotification);
    tag.setSelectedId(all, juce::dontSendNotification);
}

void PresetFilters::resized()
{
    auto area = getLocalBounds();
    category.setBounds(area.removeFromTop(22));
    area.removeFromTop(4);
    tag.setBounds(area);
}
} // namespace cyfrin::ui
