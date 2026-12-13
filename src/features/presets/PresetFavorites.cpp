#include "features/presets/PresetFavorites.h"

#include "features/presets/PresetFiles.h"

#include <algorithm>
#include <mutex>
#include <utility>

namespace cyfrin
{
namespace
{
constexpr auto rootTag = "PresetFavorites";
constexpr auto entryTag = "Preset";
constexpr int maximumFavorites = 256;
constexpr int maximumPathBytes = 4096;
constexpr juce::int64 maximumIndexBytes = 8 * 1024 * 1024;

bool isPresetPath(const juce::String& path)
{
    return path.getNumBytesAsUTF8() <= maximumPathBytes && juce::File::isAbsolutePath(path)
        && path.endsWithIgnoreCase(".cyfrin");
}
} // namespace

PresetFavorites::PresetFavorites() : PresetFavorites(presetConfigDirectory().getChildFile("Preset Favorites.xml")) {}

PresetFavorites::PresetFavorites(juce::File file) : indexFile(std::move(file)) {}

juce::Result PresetFavorites::read(std::vector<juce::File>& files) const
{
    if (!indexFile.exists())
    {
        files.clear();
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
    if (!xml || !xml->hasTagName(rootTag) || xml->getStringAttribute("version") != "1"
        || xml->getNumChildElements() > maximumFavorites)
        return failure;

    std::vector<juce::File> loaded;
    for (const auto* entry : xml->getChildIterator())
    {
        const auto path = entry->getStringAttribute("file");
        if (!entry->hasTagName(entryTag) || entry->getNumChildElements() != 0 || !isPresetPath(path))
            return failure;
        const juce::File preset(path);
        if (std::ranges::find(loaded, preset) != loaded.end())
            return failure;
        loaded.push_back(preset);
    }
    files.swap(loaded);
    return juce::Result::ok();
}

juce::Result PresetFavorites::setFavorite(const juce::File& file, bool favorite) const
{
    if (!isPresetPath(file.getFullPathName()))
        return juce::Result::fail("Choose a saved .cyfrin preset.");

    // Serialize read-modify-write across editors in the same host and in separate processes.
    static std::mutex edits;
    const std::scoped_lock localLock(edits);
    juce::InterProcessLock indexLock("CyfrinTone.PresetFavorites." + juce::String::toHexString(indexFile.hashCode64()));
    if (!indexLock.enter(250))
        return juce::Result::fail("Preset favorites are busy. Try again.");

    std::vector<juce::File> files;
    if (const auto readResult = read(files); readResult.failed())
        return readResult;
    const auto position = std::ranges::find(files, file);
    if ((position != files.end()) == favorite)
        return juce::Result::ok();

    if (favorite)
    {
        if (files.size() >= maximumFavorites)
            return juce::Result::fail("The favorites list is full. Remove a favorite before adding another.");
        files.insert(files.begin(), file);
    }
    else
        files.erase(position);

    juce::XmlElement xml(rootTag);
    xml.setAttribute("version", 1);
    for (const auto& preset : files)
        xml.createNewChildElement(entryTag)->setAttribute("file", preset.getFullPathName());

    return indexFile.getParentDirectory().createDirectory().wasOk() && xml.writeTo(indexFile)
        ? juce::Result::ok() : juce::Result::fail("Could not save the preset favorites file.");
}
} // namespace cyfrin
