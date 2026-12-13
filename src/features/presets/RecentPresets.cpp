#include "features/presets/RecentPresets.h"

#include <algorithm>
#include <mutex>
#include <utility>

namespace cyfrin
{
namespace
{
constexpr auto rootTag = "RecentPresets";
constexpr juce::int64 maximumIndexBytes = 1024 * 1024;
} // namespace

RecentPresets::RecentPresets() : RecentPresets(presetConfigDirectory().getChildFile("Recent Presets.xml")) {}

RecentPresets::RecentPresets(juce::File file) : indexFile(std::move(file)) {}

juce::Result RecentPresets::read(std::vector<Entry>& entries) const
{
    if (!indexFile.exists())
    {
        entries.clear();
        return juce::Result::ok();
    }

    const auto failure = juce::Result::fail("Could not read preset history.");
    juce::FileInputStream input(indexFile);
    const auto size = input.getTotalLength();
    if (!input.openedOk() || size <= 0 || size > maximumIndexBytes)
        return failure;
    std::vector<char> text(static_cast<std::size_t>(size));
    if (input.read(text.data(), static_cast<int>(size)) != size)
        return failure;

    const auto xml = juce::parseXML(juce::String::fromUTF8(text.data(), static_cast<int>(size)));
    if (!xml || !xml->hasTagName(rootTag) || xml->getStringAttribute("version") != "1"
        || xml->getNumChildElements() > capacity)
        return failure;

    std::vector<Entry> loaded;
    for (const auto* row : xml->getChildIterator())
    {
        if (row->getNumChildElements() != 0)
            return failure;
        const auto id = row->getStringAttribute("id");
        const auto path = row->getStringAttribute("path");
        if (row->hasTagName("Factory") && isFactoryPresetId(id))
            loaded.emplace_back(id);
        else if (row->hasTagName("File") && isRigPresetPath(path))
            loaded.emplace_back(juce::File(path));
        else
            return failure;
        if (std::ranges::find(loaded.begin(), loaded.end() - 1, loaded.back()) != loaded.end() - 1)
            return failure;
    }
    entries.swap(loaded);
    return juce::Result::ok();
}

juce::Result RecentPresets::remember(const Entry& entry) const
{
    const auto* file = std::get_if<juce::File>(&entry);
    const auto valid = file != nullptr ? isRigPresetPath(file->getFullPathName()) : isFactoryPresetId(std::get<juce::String>(entry));
    if (!valid)
        return juce::Result::fail("Could not identify the recalled preset.");

    static std::mutex edits;
    const std::scoped_lock localLock(edits);
    juce::InterProcessLock writer("CyfrinTone.RecentPresets." + juce::String::toHexString(indexFile.hashCode64()));
    if (!writer.enter(50))
        return juce::Result::fail("Preset history is busy.");
    const juce::ScopeGuard unlock { [&] { writer.exit(); } };

    std::vector<Entry> entries;
    if (const auto result = read(entries); result.failed())
        return result;
    if (!entries.empty() && entries.front() == entry)
        return juce::Result::ok();
    std::erase(entries, entry);
    entries.insert(entries.begin(), entry);
    if (entries.size() > capacity)
        entries.resize(capacity);

    juce::XmlElement xml(rootTag);
    xml.setAttribute("version", 1);
    for (const auto& preset : entries)
        if (const auto* saved = std::get_if<juce::File>(&preset))
            xml.createNewChildElement("File")->setAttribute("path", saved->getFullPathName());
        else
            xml.createNewChildElement("Factory")->setAttribute("id", std::get<juce::String>(preset));

    const auto text = xml.toString();
    return indexFile.getParentDirectory().createDirectory().wasOk()
                && writePresetFile(indexFile, text.toRawUTF8(), text.getNumBytesAsUTF8())
        ? juce::Result::ok() : juce::Result::fail("Could not save preset history.");
}
} // namespace cyfrin
