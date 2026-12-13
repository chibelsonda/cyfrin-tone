#include "features/presets/PresetMetadata.h"

#include <utility>

namespace cyfrin
{
namespace
{
constexpr auto categoryAttribute = "presetCategory";
constexpr auto tagsAttribute = "presetTags";
constexpr int maximumCategoryLength = 48;
constexpr int maximumTagLength = 40;
constexpr int maximumTags = 16;

bool validLabel(const juce::String& label, int maximumLength)
{
    if (label.length() > maximumLength)
        return false;
    for (const auto character : label)
        if (character < 0x20 || character == 0x7f)
            return false;
    return true;
}
} // namespace

juce::Result PresetMetadata::parse(const juce::String& categoryText, const juce::String& tagText, PresetMetadata& result)
{
    PresetMetadata parsed;
    parsed.category = categoryText.trim();
    if (!validLabel(parsed.category, maximumCategoryLength))
        return juce::Result::fail("Use a single-line category of up to 48 characters.");

    for (const auto& item : juce::StringArray::fromTokens(tagText, ",", ""))
    {
        const auto tag = item.trim();
        if (tag.isEmpty() || parsed.tags.contains(tag, true))
            continue;
        if (!validLabel(tag, maximumTagLength) || parsed.tags.size() >= maximumTags)
            return juce::Result::fail("Enter up to 16 comma-separated tags with up to 40 characters each.");
        parsed.tags.add(tag);
    }

    result = std::move(parsed);
    return juce::Result::ok();
}

PresetMetadata PresetMetadata::read(const juce::XmlElement& preset)
{
    PresetMetadata metadata;
    // Optional classifications cannot prevent audio recall of an otherwise valid preset.
    (void) parse(preset.getStringAttribute(categoryAttribute), preset.getStringAttribute(tagsAttribute), metadata);
    return metadata;
}

void PresetMetadata::write(juce::XmlElement& preset) const
{
    if (category.isEmpty())
        preset.removeAttribute(categoryAttribute);
    else
        preset.setAttribute(categoryAttribute, category);

    if (tags.isEmpty())
        preset.removeAttribute(tagsAttribute);
    else
        preset.setAttribute(tagsAttribute, tags.joinIntoString(", "));
}
} // namespace cyfrin
