#include "features/presets/SetlistLibrary.h"

#include <algorithm>
#include <mutex>
#include <utility>

namespace cyfrin
{
namespace
{
constexpr auto rootTag = "LiveSetlists";
constexpr int maximumLabelLength = 64;
constexpr juce::int64 maximumIndexBytes = 4 * 1024 * 1024;

bool validLabel(const juce::String& label)
{
    if (label.length() > maximumLabelLength || label.trim() != label)
        return false;
    for (const auto character : label)
        if (character < 0x20 || character == 0x7f)
            return false;
    return true;
}

bool validName(const juce::String& name)
{
    return name.isNotEmpty() && validLabel(name);
}

bool validReference(const PresetReference& entry)
{
    if (const auto* file = std::get_if<juce::File>(&entry))
        return isRigPresetPath(file->getFullPathName());
    return isFactoryPresetId(std::get<juce::String>(entry));
}

bool nameInUse(const SetlistLibrary::State& state, const Setlist& list)
{
    return std::ranges::any_of(state.lists, [&](const auto& existing)
    {
        return existing.id != list.id && existing.name.equalsIgnoreCase(list.name);
    });
}

juce::Result changedSetlist()
{
    return juce::Result::fail("This setlist changed in another window. Review the current list and try again.");
}
} // namespace

const Setlist* SetlistLibrary::State::active() const
{
    const auto match = std::ranges::find(lists, activeId, &Setlist::id);
    return match == lists.end() ? nullptr : &*match;
}

SetlistLibrary::SetlistLibrary() : SetlistLibrary(presetConfigDirectory().getChildFile("Live Setlists.xml")) {}

SetlistLibrary::SetlistLibrary(juce::File file) : indexFile(std::move(file)) {}

juce::Result SetlistLibrary::read(State& state) const
{
    if (!indexFile.exists())
    {
        state = {};
        return juce::Result::ok();
    }

    const auto failure = juce::Result::fail("Could not read the Live setlists file.");
    juce::FileInputStream input(indexFile);
    const auto size = input.getTotalLength();
    if (!input.openedOk() || size <= 0 || size > maximumIndexBytes)
        return failure;
    std::vector<char> text(static_cast<std::size_t>(size));
    if (input.read(text.data(), static_cast<int>(size)) != size)
        return failure;

    const auto xml = juce::parseXML(juce::String::fromUTF8(text.data(), static_cast<int>(size)));
    if (!xml || !xml->hasTagName(rootTag) || xml->getStringAttribute("version") != "1"
        || xml->getNumChildElements() > maximumLists)
        return failure;
    State parsed;
    for (const auto* node : xml->getChildIterator())
    {
        Setlist list { node->getStringAttribute("id"), node->getStringAttribute("name"), {} };
        if (!node->hasTagName("Setlist") || list.id.length() != 36 || juce::Uuid(list.id).toDashedString() != list.id
            || !validName(list.name) || node->getNumChildElements() > maximumEntries
            || std::ranges::find(parsed.lists, list.id, &Setlist::id) != parsed.lists.end() || nameInUse(parsed, list))
            return failure;
        for (const auto* entry : node->getChildIterator())
        {
            const auto id = entry->getStringAttribute("id");
            const auto path = entry->getStringAttribute("path");
            SetlistEntry cue { {}, entry->getStringAttribute("song"), entry->getStringAttribute("section") };
            if (entry->getNumChildElements() != 0 || !validLabel(cue.song) || !validLabel(cue.section))
                return failure;
            if (entry->hasTagName("Factory") && isFactoryPresetId(id))
                cue.preset = id;
            else if (entry->hasTagName("File") && isRigPresetPath(path))
                cue.preset = juce::File(path);
            else
                return failure;
            list.entries.push_back(std::move(cue));
        }
        parsed.lists.push_back(std::move(list));
    }
    parsed.activeId = xml->getStringAttribute("active");
    if (parsed.activeId.isNotEmpty() && parsed.active() == nullptr)
        return failure;
    state = std::move(parsed);
    return juce::Result::ok();
}

juce::Result SetlistLibrary::create(const juce::String& name) const
{
    Setlist list { juce::Uuid().toDashedString(), name.trim(), {} };
    if (!validName(list.name))
        return juce::Result::fail("Enter a setlist name of up to 64 characters.");
    return edit([&](State& state)
    {
        if (state.lists.size() >= maximumLists)
            return juce::Result::fail("The setlist library is full.");
        if (nameInUse(state, list))
            return juce::Result::fail("A setlist already uses this name.");
        state.activeId = list.id;
        state.lists.push_back(std::move(list));
        return juce::Result::ok();
    });
}

juce::Result SetlistLibrary::update(const Setlist& previous, Setlist updated) const
{
    updated.name = updated.name.trim();
    if (!validName(updated.name))
        return juce::Result::fail("Enter a setlist name of up to 64 characters.");
    if (updated.id != previous.id || updated.entries.size() > maximumEntries)
        return juce::Result::fail("The setlist is full or contains an invalid preset reference.");
    for (auto& entry : updated.entries)
    {
        if (!validReference(entry.preset))
            return juce::Result::fail("The setlist contains an invalid preset reference.");
        entry.song = entry.song.trim();
        entry.section = entry.section.trim();
        if (!validLabel(entry.song) || !validLabel(entry.section))
            return juce::Result::fail("Use a single line of up to 64 characters for the song and section.");
    }
    return edit([&](State& state)
    {
        const auto match = std::ranges::find(state.lists, previous);
        if (match == state.lists.end())
            return changedSetlist();
        if (nameInUse(state, updated))
            return juce::Result::fail("A setlist already uses this name.");
        *match = std::move(updated);
        return juce::Result::ok();
    });
}

juce::Result SetlistLibrary::remove(const Setlist& previous) const
{
    return edit([&](State& state)
    {
        const auto match = std::ranges::find(state.lists, previous);
        if (match == state.lists.end())
            return changedSetlist();
        if (state.activeId == match->id)
            state.activeId.clear();
        state.lists.erase(match);
        return juce::Result::ok();
    });
}

juce::Result SetlistLibrary::select(const juce::String& id) const
{
    return edit([&](State& state)
    {
        if (id.isNotEmpty() && std::ranges::find(state.lists, id, &Setlist::id) == state.lists.end())
            return changedSetlist();
        state.activeId = id;
        return juce::Result::ok();
    });
}

juce::Result SetlistLibrary::edit(const std::function<juce::Result(State&)>& apply) const
{
    static std::mutex edits;
    const std::scoped_lock localLock(edits);
    juce::InterProcessLock lock("CyfrinTone.LiveSetlists." + juce::String::toHexString(indexFile.hashCode64()));
    if (!lock.enter(250))
        return juce::Result::fail("The setlist library is busy. Try again.");
    const juce::ScopeGuard unlock { [&] { lock.exit(); } };

    State state;
    if (const auto result = read(state); result.failed())
        return result;
    if (const auto result = apply(state); result.failed())
        return result;

    juce::XmlElement xml(rootTag);
    xml.setAttribute("version", 1);
    xml.setAttribute("active", state.activeId);
    for (const auto& list : state.lists)
    {
        auto* node = xml.createNewChildElement("Setlist");
        node->setAttribute("id", list.id);
        node->setAttribute("name", list.name);
        for (const auto& entry : list.entries)
        {
            const auto* saved = std::get_if<juce::File>(&entry.preset);
            auto* preset = node->createNewChildElement(saved != nullptr ? "File" : "Factory");
            if (saved != nullptr)
                preset->setAttribute("path", saved->getFullPathName());
            else
                preset->setAttribute("id", std::get<juce::String>(entry.preset));
            if (entry.song.isNotEmpty())
                preset->setAttribute("song", entry.song);
            if (entry.section.isNotEmpty())
                preset->setAttribute("section", entry.section);
        }
    }
    const auto text = xml.toString();
    const auto size = text.getNumBytesAsUTF8();
    return size <= maximumIndexBytes && indexFile.getParentDirectory().createDirectory().wasOk()
                                          && writePresetFile(indexFile, text.toRawUTF8(), size)
        ? juce::Result::ok() : juce::Result::fail("Could not save the Live setlists file.");
}
} // namespace cyfrin
