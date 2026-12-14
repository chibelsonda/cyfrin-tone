#include "features/presets/UserPresets.h"

#include "features/presets/PresetFiles.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <mutex>
#include <utility>

namespace cyfrin
{
namespace
{
class LibraryWriteLock
{
public:
    explicit LibraryWriteLock(const juce::File& folder)
        : process("CyfrinTone.UserPresets." + juce::String::toHexString(folder.hashCode64())), acquired(process.enter(250)) {}

    bool locked() const noexcept { return acquired; }

private:
    inline static std::mutex writes;
    std::scoped_lock<std::mutex> local { writes };
    juce::InterProcessLock process;
    bool acquired;
};

juce::Result invalidName()
{
    return juce::Result::fail("Enter a preset name using a valid filename, up to 88 characters.");
}

juce::Result busy()
{
    return juce::Result::fail("The user preset folder is busy. Try again.");
}

juce::Result unreadable()
{
    return juce::Result::fail("The preset file is missing or unreadable.");
}

bool validName(const juce::String& name)
{
    if (name.isEmpty() || name.length() > 88 || name.getNumBytesAsUTF8() > 180
        || name != juce::File::createLegalFileName(name) || name.startsWithChar('.') || name.endsWithChar('.'))
        return false;
    for (const auto character : name)
        if (character < 0x20 || character == 0x7f)
            return false;
    return true;
}

std::unique_ptr<juce::XmlElement> readRig(const juce::MemoryBlock& data)
{
    auto xml = data.getSize() <= rigPresetByteLimit
        ? juce::AudioProcessor::getXmlFromBinary(data.getData(), static_cast<int>(data.getSize())) : nullptr;
    return xml && xml->hasTagName("CyfrinTone") ? std::move(xml) : nullptr;
}

std::unique_ptr<juce::XmlElement> readRig(const juce::File& file)
{
    juce::FileInputStream input(file);
    const auto size = input.getTotalLength();
    if (!input.openedOk() || size < 8 || size > rigPresetByteLimit)
        return {};
    juce::MemoryBlock data(static_cast<std::size_t>(size));
    if (input.read(data.getData(), static_cast<int>(size)) != size)
        return {};
    return readRig(data);
}

juce::Result writeRig(const juce::File& file, const juce::XmlElement& xml)
{
    juce::MemoryBlock data;
    juce::AudioProcessor::copyXmlToBinary(xml, data);
    if (data.getSize() > rigPresetByteLimit || !writePresetFile(file, data.getData(), data.getSize()))
        return juce::Result::fail("Could not write the preset file.\n" + file.getFullPathName());
    return juce::Result::ok();
}

bool hasName(const std::vector<UserPresets::Entry>& entries, const juce::String& name, const juce::File& except = {})
{
    return std::ranges::any_of(entries, [&](const auto& entry)
    {
        return entry.file != except && entry.name.equalsIgnoreCase(name);
    });
}

juce::Result saveCopy(const UserPresets& library, const juce::String& requestedName, juce::XmlElement& xml, juce::File& savedFile)
{
    std::vector<UserPresets::Entry> entries;
    if (const auto result = library.list(entries); result.failed())
        return result;

    auto name = requestedName;
    auto file = library.directory().getChildFile(name + rigPresetExtension);
    for (int suffix = 2; file.exists() || file.isSymbolicLink() || hasName(entries, name); ++suffix)
    {
        name = requestedName + " (" + juce::String(suffix) + ")";
        file = library.directory().getChildFile(name + rigPresetExtension);
    }
    xml.setAttribute("name", name);
    xml.setAttribute("presetId", juce::Uuid().toDashedString());
    if (const auto result = writeRig(file, xml); result.failed())
        return result;
    savedFile = std::move(file);
    return juce::Result::ok();
}
} // namespace

UserPresets::UserPresets() : UserPresets(presetConfigDirectory().getChildFile("Presets")) {}

UserPresets::UserPresets(juce::File directory) : folder(std::move(directory)) {}

juce::String UserPresets::displayName(const juce::File& file) const
{
    return readEntry(file).name;
}

UserPresets::Entry UserPresets::readEntry(const juce::File& file) const
{
    Entry entry { file, file.getFileNameWithoutExtension(), {} };
    if (file.getParentDirectory() == folder)
        if (const auto xml = readRig(file))
        {
            const auto name = xml->getStringAttribute("name").trim().substring(0, 100);
            if (xml->hasAttribute("presetId") && name.isNotEmpty())
                entry.name = name;
            entry.metadata = PresetMetadata::read(*xml);
        }
    return entry;
}

juce::Result UserPresets::list(std::vector<Entry>& entries) const
{
    if (folder.exists() && !folder.isDirectory())
        return juce::Result::fail("The user preset folder could not be opened.");

    std::vector<Entry> found;
    for (const auto& entry : juce::RangedDirectoryIterator(folder, false, "*", juce::File::findFiles | juce::File::ignoreHiddenFiles))
        if (hasRigPresetExtension(entry.getFile().getFileName()))
            found.push_back(readEntry(entry.getFile()));
    std::ranges::sort(found, [](const auto& a, const auto& b)
    {
        const auto order = a.name.compareNatural(b.name);
        return order < 0 || (order == 0 && a.file.getFileName().compare(b.file.getFileName()) < 0);
    });
    entries.swap(found);
    return juce::Result::ok();
}

juce::Result UserPresets::save(const juce::String& requestedName, const juce::MemoryBlock& rig, juce::File& savedFile) const
{
    const auto name = requestedName.trim();
    if (!validName(name))
        return invalidName();

    const auto xml = readRig(rig);
    if (!xml)
        return juce::Result::fail("Could not save the current rig as a preset.");
    if (const auto result = folder.createDirectory(); result.failed())
        return result;

    const LibraryWriteLock lock(folder);
    return lock.locked() ? saveCopy(*this, name, *xml, savedFile) : busy();
}

juce::Result UserPresets::rename(const juce::File& file, const juce::String& requestedName) const
{
    const auto name = requestedName.trim();
    if (!validName(name))
        return invalidName();
    const LibraryWriteLock lock(folder);
    if (!lock.locked())
        return busy();
    if (file.getParentDirectory() != folder || !hasRigPresetExtension(file.getFileName()) || file.isSymbolicLink())
        return unreadable();
    const auto xml = readRig(file);
    if (!xml)
        return unreadable();

    std::vector<Entry> entries;
    if (const auto result = list(entries); result.failed())
        return result;
    if (hasName(entries, name, file))
        return juce::Result::fail("Another user preset already has that name.");

    xml->setAttribute("name", name);
    if (juce::Uuid(xml->getStringAttribute("presetId")).isNull())
        xml->setAttribute("presetId", juce::Uuid().toDashedString());
    // Both favorites and standalone MIDI mappings reference the existing file path.
    return writeRig(file, *xml);
}

juce::Result UserPresets::duplicate(const juce::File& file, const juce::String& requestedName, juce::File& savedFile) const
{
    const auto name = requestedName.trim();
    if (!validName(name))
        return invalidName();
    const LibraryWriteLock lock(folder);
    if (!lock.locked())
        return busy();
    if (file.getParentDirectory() != folder || !hasRigPresetExtension(file.getFileName()))
        return unreadable();
    const auto xml = readRig(file);
    return xml ? saveCopy(*this, name, *xml, savedFile) : unreadable();
}

juce::Result UserPresets::classify(const juce::File& file, const juce::String& category, const juce::String& tags) const
{
    PresetMetadata metadata;
    if (const auto result = PresetMetadata::parse(category, tags, metadata); result.failed())
        return result;
    const LibraryWriteLock lock(folder);
    if (!lock.locked())
        return busy();
    if (file.getParentDirectory() != folder || !hasRigPresetExtension(file.getFileName()) || file.isSymbolicLink())
        return unreadable();
    const auto xml = readRig(file);
    if (!xml)
        return unreadable();

    metadata.write(*xml);
    return writeRig(file, *xml);
}
} // namespace cyfrin
