#include "features/presets/PresetFavorites.h"

#include <algorithm>
#include <mutex>
#include <utility>

namespace cyfrin
{
namespace
{
constexpr auto rootTag = "PresetFavorites";
constexpr auto fileTag = "Preset";
constexpr auto factoryTag = "Factory";
constexpr int maximumFavorites = 256;
constexpr juce::int64 maximumIndexBytes = 8 * 1024 * 1024;
} // namespace

PresetFavorites::PresetFavorites() : PresetFavorites(presetConfigDirectory().getChildFile("Preset Favorites.xml")) {}

PresetFavorites::PresetFavorites(juce::File file) : indexFile(std::move(file)) {}

juce::Result PresetFavorites::read(std::vector<PresetReference>& entries) const
{
    if (!indexFile.exists())
    {
        entries.clear();
        return juce::Result::ok();
    }

    const auto failure = juce::Result::fail("Could not read the preset favorites file.");
    juce::FileInputStream input(indexFile);
    const auto size = input.getTotalLength();
    if (!input.openedOk() || size <= 0 || size > maximumIndexBytes)
        return failure;
    std::vector<char> text(static_cast<std::size_t>(size));
    if (input.read(text.data(), static_cast<int>(size)) != size)
        return failure;
    const auto xml = juce::parseXML(juce::String::fromUTF8(text.data(), static_cast<int>(size)));
    if (!xml || !xml->hasTagName(rootTag) || xml->getNumChildElements() > maximumFavorites)
        return failure;
    const auto version = xml->getStringAttribute("version");
    if (version != "1" && version != "2")
        return failure;

    std::vector<PresetReference> loaded;
    for (const auto* entry : xml->getChildIterator())
    {
        const auto path = entry->getStringAttribute("file");
        const auto id = entry->getStringAttribute("id");
        if (entry->getNumChildElements() != 0)
            return failure;
        if (entry->hasTagName(fileTag) && isRigPresetPath(path))
            loaded.emplace_back(juce::File(path));
        else if (version == "2" && entry->hasTagName(factoryTag) && isFactoryPresetId(id))
            loaded.emplace_back(id);
        else
            return failure;
        if (std::ranges::find(loaded.begin(), loaded.end() - 1, loaded.back()) != loaded.end() - 1)
            return failure;
    }
    entries.swap(loaded);
    return juce::Result::ok();
}

juce::Result PresetFavorites::setFavorite(const PresetReference& entry, bool favorite) const
{
    const auto* file = std::get_if<juce::File>(&entry);
    const auto valid = file != nullptr ? isRigPresetPath(file->getFullPathName()) : isFactoryPresetId(std::get<juce::String>(entry));
    if (!valid)
        return juce::Result::fail("Choose a factory preset or a saved Cyfrin Tone rig.");

    // Serialize read-modify-write across editors in the same host and in separate processes.
    static std::mutex edits;
    const std::scoped_lock localLock(edits);
    juce::InterProcessLock indexLock("CyfrinTone.PresetFavorites." + juce::String::toHexString(indexFile.hashCode64()));
    if (!indexLock.enter(250))
        return juce::Result::fail("Preset favorites are busy. Try again.");
    const juce::ScopeGuard unlock { [&] { indexLock.exit(); } };

    std::vector<PresetReference> entries;
    if (const auto readResult = read(entries); readResult.failed())
        return readResult;
    const auto position = std::ranges::find(entries, entry);
    if ((position != entries.end()) == favorite)
        return juce::Result::ok();

    if (favorite)
    {
        if (entries.size() >= maximumFavorites)
            return juce::Result::fail("The favorites list is full. Remove a favorite before adding another.");
        entries.insert(entries.begin(), entry);
    }
    else
        entries.erase(position);

    juce::XmlElement xml(rootTag);
    bool hasFactory = false;
    for (const auto& preset : entries)
        if (const auto* saved = std::get_if<juce::File>(&preset))
            xml.createNewChildElement(fileTag)->setAttribute("file", saved->getFullPathName());
        else
        {
            xml.createNewChildElement(factoryTag)->setAttribute("id", std::get<juce::String>(preset));
            hasFactory = true;
        }
    xml.setAttribute("version", hasFactory ? 2 : 1);

    const auto text = xml.toString();
    return indexFile.getParentDirectory().createDirectory().wasOk()
                && writePresetFile(indexFile, text.toRawUTF8(), text.getNumBytesAsUTF8())
        ? juce::Result::ok() : juce::Result::fail("Could not save the preset favorites file.");
}
} // namespace cyfrin
